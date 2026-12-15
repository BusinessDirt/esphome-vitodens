"""Render with synthetic HA states built from the actual ESPHome package."""
from datetime import datetime
from types import SimpleNamespace
import re
import sys
import json

import yaml
from jinja2 import StrictUndefined
from jinja2.sandbox import ImmutableSandboxedEnvironment

locale = sys.argv[1]
firmware = sys.argv[2] if len(sys.argv)>2 else locale
labels = json.load(open(f"src/translations/{firmware}.json"))
ui = json.load(open(f"src/translations/{locale}.json"))

env = ImmutableSandboxedEnvironment(undefined=StrictUndefined)
env.tests['search'] = lambda value, pattern: bool(re.search(pattern, value))
source = open(f'src/home-assistant/generated/{locale}/dashboard.jinja').read()
package = yaml.safe_load(open("src/packages/core.yaml"))
subs = yaml.safe_load(open(f"src/packages/generated/{firmware}.yaml"))["substitutions"]
for items in package.values():
    if isinstance(items,list):
        for item in items:
            if "name" in item:
                item["name"] = subs[item["name"][2:-1]]
names = {}
for group, items in package.items():
    if not isinstance(items, list):
        continue
    for item in items:
        if 'name' in item:
            domain = 'sensor' if group == 'text_sensor' else group
            names[f'{domain}.custom_{len(names)}'] = 'Test ' + item['name']
assert len(names) == 64
devices = {item['id'] for item in package['esphome']['devices'] if item['relation'] == 'child'}
assert len(devices) == 5
groups = {item['name']: item.get('device_id') for items in package.values()
          if isinstance(items, list) for item in items if 'name' in item}
assert set(groups.values()) == devices | {None}
circuit = [name for name, device in groups.items() if device == 'vito_hk1']
assert len(circuit) == 14 and all(not n.startswith(labels["circuit.hc1"] + " ") for n in circuit)
assert groups[labels["entity.room_target"]] == 'vito_hk1'
assert groups[labels["entity.select_operating_mode"]] == 'vito_hk1'
energy = {item['id']: item for item in package['sensor']}
assert 'vito_electric_yesterday' not in energy
# Keep the original day-independent energy labels on upgraded installations.
assert not any(re.search(r'\b(heute|gestern|vortag|today|yesterday)\b', n, re.I)
               for n in names.values())
for key in ('vito_electric_today', 'vito_gas_total', 'vito_gas_heating', 'vito_gas_water'):
    assert energy[key]['unit_of_measurement'] == 'kWh'
    assert energy[key]['device_class'] == 'energy'
    assert energy[key]['state_class'] == 'total_increasing'
assert energy['vito_electric_today']['device_id'] == 'vito_boiler'
assert groups[labels["entity.optolink_connection"]] is None
assert groups[labels["entity.hot_water_control"]] == 'vito_dhw_device'
assert groups[labels["entity.estimated_heat_output"]] == 'vito_boiler'
assert groups[labels["entity.burner_starts"]] == 'vito_burner'
link = next(k for k, v in names.items() if v.endswith(labels["entity.optolink_connection"]))
outside = next(k for k, v in names.items() if v.endswith(labels["entity.outside_temperature"]))

def render(anchor='', overrides=None, duplicate=False):
    states = [SimpleNamespace(name=names[link], entity_id=link)]
    if duplicate:
        states.append(SimpleNamespace(name='Other ' + labels["entity.optolink_connection"], entity_id='binary_sensor.other'))
    template = source.replace("anchor = ''", f'anchor = {anchor!r}').replace(
        'overrides = {}', f'overrides = {overrides or {}!r}')
    return env.from_string(template).render(
        states=SimpleNamespace(binary_sensor=states),
        config_entry_id=lambda eid: 'test' if eid in names else 'other',
        integration_entities=lambda domain: list(names) + ["sensor.other"],
        state_attr=lambda eid, attr: names.get(eid, 'Other ' + labels["entity.outside_temperature"])).strip()

result = render()
views = yaml.safe_load(result)['views']
assert len(views) == 5
assert views[0]["title"] == ui["dashboard.overview"]
assert set(re.findall(r'\w+\.custom_\d+', result)) == set(names)
assert 'views:' not in render(duplicate=True)
assert render(link, duplicate=True) == result
names['sensor.legacy'] = 'Test ' + labels["circuit.hc1"] + ' ' + labels["entity.room_target"]
assert render() == result
del names['sensor.legacy']
names[outside] = 'Custom'
assert 'outside (' in render()
assert render(overrides={'outside': outside}) == result
assert 'views:' not in render(overrides={'outside': 'sensor.other'})
assert 'views:' not in render(overrides={'outside': link})
print(f"Dashboard {locale}, firmware {firmware}: entity discovery OK")
if firmware != locale:
    # Layout permutations depend only on the UI catalog after entity discovery.
    sys.exit(0)
names[outside] = 'Test ' + labels["entity.outside_temperature"]
assert 'custom:' not in result
assert result.count('blueprint_import') == 2
assert all(v['type'] == 'sections' for v in views)
assert [v['path'] for v in views] == [
    'uebersicht','statistik','betrieb','steuerung','diagnose']
assert outside in [b['entity'] for b in views[0]['badges']]
fault_id = next(k for k, v in names.items() if v.endswith(labels["entity.burner_fault"]))


def cards(view):
    return [c for section in view['sections'] for c in section['cards']]


def check_charts(layout, apex):
    for view in layout:
        for c in cards(view):
            if c['type'] == 'custom:apexcharts-card':
                assert apex and not c['apex_config']['chart']['animations']['enabled']
                for line in c['series']:
                    assert line['color'].startswith('var(--')
                    cfg = line['statistics']
                    assert cfg['type'] == ('mean' if cfg['period'] == '5minute' else 'change')
                    assert c['update_interval'] == {'5minute':'5min','day':'15min','month':'1h'}[cfg['period']]
            elif c['type'] == 'statistics-graph':
                assert not apex and c['stat_types'] == (['mean'] if c['period']=='5minute' else ['change'])


original = source
for apex in (True, False):
    for auto in (True, False):
        for compact in (True, False):
            source = original
            for key, enabled in [('apexcharts',apex),('auto_entities',auto),('compact_mode',compact)]:
                if enabled:
                    source = source.replace(f"'{key}': false", f"'{key}': true")
            output = render()
            assert 'vitodens-overview' not in output and '[[[' not in output
            assert 'history-graph' not in output and 'EVAL:' not in output
            assert ('custom:apexcharts-card' in output) == apex
            assert output.count('custom:auto-entities') == (2 if auto else 0)
            layout = yaml.safe_load(output)['views']
            check_charts(layout, apex)
            heating = layout[2]['sections']
            graph = 'custom:apexcharts-card' if apex else 'statistics-graph'
            for section in heating[:3]:
                assert [c['type'] for c in section['cards'][:2]] == ['heading', graph]
            analysis = heating[2]['cards']
            assert analysis[-1]['type'] == 'entities'
            if apex:
                assert len(analysis) == 3
                burner = analysis[1]
                assert burner['graph_span'] == '7d' and burner['span']['end'] == 'day'
                assert [axis['id'] for axis in burner['yaxis']] == ['starts', 'hours']
                assert [axis.get('opposite', False) for axis in burner['yaxis']] == [False, True]
                assert [line['yaxis_id'] for line in burner['series']] == ['starts', 'hours']
                assert burner['series'][1]['unit'] == 'h'
                assert all(line['statistics'] == {'period':'day', 'type':'change'}
                           for line in burner['series'])
            else:
                assert len(analysis) == (3 if compact else 4)
            assert '<ha-alert' not in output
            for view in layout:
                for section in view['sections']:
                    for card in section['cards'][1:]:
                        if card['type'] == 'heading':
                            assert card['grid_options']['rows'] == 1
            warnings = [c for c in cards(layout[0]) if 'visibility' in c]
            assert len(warnings) == 3 and all(c['type']=='tile' for c in warnings)
            ranges = [c['range_selector'] for c in cards(layout[1]) if 'range_selector' in c]
            assert len(ranges) == (3 if apex else 0)
            for selector in ranges:
                assert selector['type'] == 'buttons' and selector['default'] == 'd14'
                assert [(p['config']['graph_span'], p['config']['all_series_config']['statistics']['period'])
                        for p in selector['presets']] == [('7d','day'),('14d','day'),('30d','day'),('12mo','month')]
            def check_names(node):
                if isinstance(node, dict):
                    if 'entities' in node:
                        assert all(row['name'] for row in node['entities'])
                    if 'filter' in node:
                        assert all(row['options']['name'] for row in node['filter']['include'])
                    for child in node.values():
                        check_names(child)
                elif isinstance(node, list):
                    for child in node:
                        check_names(child)
            check_names(layout)
            assert sum(c['type'] in ('statistics-graph','custom:apexcharts-card')
                       for c in cards(layout[0])) == (0 if compact else 1)
            if apex:
                assert any(c.get('stacked') for c in cards(layout[1]))
            if auto:
                diagnostic = cards(layout[-1])[-1]['filter']['include']
                assert {row['entity_id'] for row in diagnostic} == set(names)
source = original.replace("': true", "': false")
assert [v['path'] for v in yaml.safe_load(render())['views']] == ['uebersicht','betrieb','steuerung']
source = original
gates = [c for section in views[3]['sections'] for c in section['cards'] if c['type']=='conditional']
assert len(gates) == 2
assert all(len(c['conditions']) == 2 and c['conditions'][0]['entity'] == link for c in gates)
assert gates[0]['card']['tap_action']['confirmation']['text']
source = source.replace('bindings = {}',
    "bindings = {'alerts':'automation.a', 'holiday':'automation.b', 'arrival':'input_datetime.back'}")
native = render()
assert 'custom:' not in native and 'blueprint_import' not in native
assert 'automation.a' in native and 'automation.b' in native and 'input_datetime.back' in native
assert set(re.findall(r'\w+\.custom_\d+', native)) == set(names)
assert yaml.safe_load(native)['views'][0]['type'] == 'sections'

# HA renders the markdown a second time, after the dashboard has been saved.
source = source.replace("'arrival':'input_datetime.back'", """'arrival':'input_datetime.back',
    'departure':'input_datetime.start', 'snapshot':'input_text.trip',
    'away_helper':'input_number.temp', 'return_button':'input_button.back'""")
dash = yaml.safe_load(render())
trip, lock, schedule, controls, alerts = dash['views'][-2]['sections']
assert trip['column_span'] == alerts['column_span'] == 3
def stacked(section):
    return [card for stack in section['cards'] for card in stack.get('cards', [])]
status = next(c['content'] for c in stacked(trip) if c.get('type')=='markdown' and 'title' in c)
alert = next(c['content'] for c in stacked(alerts) if c.get('type')=='markdown' and 'title' in c)
env.filters['timestamp_custom'] = lambda ts, fmt: datetime.fromtimestamp(ts).strftime(fmt)
data = {'input_datetime.start':1000, 'input_datetime.back':2000, 'input_text.trip':'',
        'input_number.temp': '16', 'input_button.back':0, 'automation.b':'on'}
def live(tpl):
    return env.from_string(tpl).render(states=lambda k: data.get(k,'off'), now=lambda:400,
        as_timestamp=lambda v,d=None:v,is_state=lambda k,v:data.get(k)==v)
assert ui["dashboard.departure_in"] in live(status) and '10 min' in live(status)
data['input_text.trip']='active|trip-100|19|16|2200|110'
assert ui["dashboard.return_in"] in live(status) and '30 min' in live(status)
data['input_button.back']=390
assert ui["dashboard.return_requested_awaiting_confirmation"] in live(status)
data['input_text.trip']='pending|trip-100|19|16'
assert ui["dashboard.change_unconfirmed"] in live(status)
assert 'mdi:alert-outline' in live(alert)
data[link]='on'
assert 'mdi:check-circle-outline' in live(alert)
data[fault_id]='on'
assert 'mdi:alert-circle-outline' in live(alert) and 'mdi:check-circle-outline' not in live(alert)
action = next(c['tap_action'] for c in stacked(trip) if c['type']=='button')
assert action['perform_action']=='input_button.press' and action['confirmation']['text']
assert action['target']['entity_id']=='input_button.back'

# Live calculations must tolerate unavailable states and incompatible units.
def calculation(view):
    return next(c['content'] for c in cards(view) if c['type']=='markdown')


def evaluate(template, values, units):
    return env.from_string(template).render(
        states=lambda k: values.get(k,'unavailable'),
        state_attr=lambda k,attr: units.get(k),
        is_number=lambda v: v != 'unavailable').strip()


gas = calculation(views[1])
spread = calculation(views[2])
for tpl, measures, units, expected in [
    (gas, (27, 5), ('kWh','kWh'), '15.6 %'),
    (gas, (0, 0), ('kWh','kWh'), '—'),
    (gas, (20, 200), ('kWh','Wh'), '—'),
    (spread, (42, 34), ('°C','°C'), '8.0 K'),
    (spread, (86, 68), ('°F','°F'), '10.0 K'),
    (spread, (42, 34), ('°C','°F'), '—')]:
    keys = re.findall(r"states\('([^']+)'\)", tpl)
    assert len(keys) == 2
    assert evaluate(tpl,dict(zip(keys,measures)),dict(zip(keys,units))).endswith(expected)
    assert evaluate(tpl,{},{}).endswith('—')

# Match the enhanced layout, including the live templates evaluated by HA.
for option in ('mushroom', 'apexcharts', 'auto_entities'):
    source = source.replace(f"'{option}': false", f"'{option}': true")
enhanced = yaml.safe_load(render())['views']
trip, lock, _, _, alerts = enhanced[3]['sections']
mushroom = 'custom:mushroom-template-card'
holiday = next(c for c in stacked(trip) if c['type'] == mushroom)
assert holiday['multiline_secondary']
for section in (trip, alerts):
    assert stacked(section)[0]['content'].startswith('> ')
assert lock['cards'][-1]['content'].startswith('> ')
empty = next(c for c in stacked(alerts) if c['type'] == 'custom:auto-entities')['else']
assert empty['type'] == 'tile' and empty['hide_state']
assert names[empty['entity']].endswith(labels['entity.burner_controller_error'])
assert enhanced[-1]['sections'][-1]['cards'][-1]['else']['content'].startswith('> ')

def field(key):
    return live(holiday[key]).strip()

assert field('primary') == ui['dashboard.change_unconfirmed']
assert field('color') == 'amber' and field('icon') == 'mdi:alert-outline'
data['input_text.trip'] = 'active|trip-100|19|16|2200|110'
assert ui['dashboard.return_requested_awaiting_confirmation'] in field('secondary')
assert field('color') == 'teal' and field('icon') == 'mdi:airplane-takeoff'
data['input_button.back'] = 0
assert '30 min' in field('secondary') and '16 °C → 19 °C' in field('primary')
data['input_text.trip'] = ''
assert '10 min' in field('secondary') and field('icon') == 'mdi:calendar-clock'
data['automation.b'] = 'off'
assert ui['dashboard.automation_inactive_automatic_return_unavailable'] in field('secondary')
assert field('color') == 'amber'

for view, values, unit, expected in [(1, (27, 5), 'kWh', '15.6 %'), (2, (42, 34), '°C', '8.0 K')]:
    card = next(c for c in cards(enhanced[view]) if c['type'] == mushroom)
    tpl = card['secondary']
    keys = re.findall(r"states\('([^']+)'\)", tpl)
    assert evaluate(tpl, dict(zip(keys, values)), dict.fromkeys(keys, unit)) == expected
    assert evaluate(tpl, {}, {}) == '—'
