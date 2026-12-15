"""Render with synthetic HA states built from the actual ESPHome package."""
from datetime import datetime
from types import SimpleNamespace
import re
import sys
import json

import yaml
from jinja2 import StrictUndefined
from jinja2.sandbox import ImmutableSandboxedEnvironment

suffix = "-en" if "en" in sys.argv else ""
labels = json.load(open("scripts/en.json")) if suffix else {}

def label(name):
    return labels.get(name, name)


env = ImmutableSandboxedEnvironment(undefined=StrictUndefined)
env.tests['search'] = lambda value, pattern: bool(re.search(pattern, value))
source = open(f'src/home-assistant/dashboard{suffix}.jinja').read()
package = yaml.safe_load(open(f'src/packages/vitodens{suffix}.yaml'))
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
assert len(circuit) == 14 and all(not n.startswith(('HK1 ', 'HC1 ')) for n in circuit)
assert groups[label('Raum-Solltemperatur')] == 'vito_hk1'
assert groups[label('Betriebsart wählen')] == 'vito_hk1'
energy = {item['id']: item for item in package['sensor']}
assert 'vito_electric_yesterday' not in energy
assert not any(re.search(r'\b(heute|gestern|vortag|today|yesterday)\b', n, re.I) for n in names.values())
for key in ('vito_electric_today', 'vito_gas_total', 'vito_gas_heating', 'vito_gas_water'):
    assert energy[key]['unit_of_measurement'] == 'kWh'
    assert energy[key]['device_class'] == 'energy'
    assert energy[key]['state_class'] == 'total_increasing'
assert energy['vito_electric_today']['device_id'] == 'vito_boiler'
assert groups[label('Optolink Verbindung')] is None
assert groups[label('Warmwasserspeicher Steuerung')] == 'vito_dhw_device'
assert groups[label('Wärmeleistung geschätzt')] == 'vito_boiler'
assert groups[label('Brennerstarts')] == 'vito_burner'
link = next(k for k, v in names.items() if v.endswith(label('Optolink Verbindung')))
outside = next(k for k, v in names.items() if v.endswith(label('Außentemperatur')))

def render(anchor='', overrides=None, duplicate=False):
    states = [SimpleNamespace(name=names[link], entity_id=link)]
    if duplicate:
        states.append(SimpleNamespace(name='Other ' + label('Optolink Verbindung'), entity_id='binary_sensor.other'))
    template = source.replace("anchor = ''", f'anchor = {anchor!r}').replace(
        'overrides = {}', f'overrides = {overrides or {}!r}')
    return env.from_string(template).render(
        states=SimpleNamespace(binary_sensor=states),
        config_entry_id=lambda eid: 'test' if eid in names else 'other',
        integration_entities=lambda domain: list(names) + ["sensor.other"],
        state_attr=lambda eid, attr: names.get(eid, 'Other ' + label('Außentemperatur'))).strip()

result = render()
views = yaml.safe_load(result)['views']
assert len(views) == 5
assert set(re.findall(r'\w+\.custom_\d+', result)) == set(names)
assert 'views:' not in render(duplicate=True)
assert render(link, duplicate=True) == result
names['sensor.legacy'] = 'Test ' + label('HK1') + ' ' + label('Raum-Solltemperatur')
assert render() == result
del names['sensor.legacy']
names[outside] = 'Custom'
assert 'outside (' in render()
assert render(overrides={'outside': outside}) == result
assert 'views:' not in render(overrides={'outside': 'sensor.other'})
assert 'views:' not in render(overrides={'outside': link})
print('Dashboard OK')
names[outside] = 'Test ' + label('Außentemperatur')
assert 'custom:' not in result
assert result.count('blueprint_import') == 2
assert all(v['type'] == 'sections' for v in views)
assert [v['path'] for v in views] == [
    'uebersicht','statistik','betrieb','steuerung','diagnose']
assert outside in [b['entity'] for b in views[0]['badges']]
fault_id = next(k for k, v in names.items() if v.endswith(label('Brennerstörung')))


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
assert label('Abreise in') in live(status) and '10 min' in live(status)
data['input_text.trip']='active|trip-100|19|16|2200|110'
assert label('Rückkehr in') in live(status) and '30 min' in live(status)
data['input_button.back']=390
assert label('Rückkehr angefordert · Bestätigung ausstehend') in live(status)
data['input_text.trip']='pending|trip-100|19|16'
assert label('Änderung unbestätigt') in live(status)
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
