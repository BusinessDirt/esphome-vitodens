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
labels = json.load(open("tools/en.json")) if suffix else {}

def label(name):
    return labels.get(name, name)


env = ImmutableSandboxedEnvironment(undefined=StrictUndefined)
env.tests['search'] = lambda value, pattern: bool(re.search(pattern, value))
source = open(f'home-assistant/dashboard{suffix}.jinja').read()
package = yaml.safe_load(open(f'packages/vitodens{suffix}.yaml'))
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
assert len(views) == 6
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
card = views[0]['cards'][0]
assert card['type'] == 'custom:vitodens-overview'
assert card['language'] == ('en' if suffix else 'de')
assert card['entities']['outside'] == outside
assert result.count('blueprint_import') == 2
assert all(v['type'] == 'sections' for v in views[1:])
gates = [c for section in views[3]['sections'] for c in section['cards'] if c['type']=='conditional']
assert len(gates) == 2
assert all(len(c['conditions']) == 2 and c['conditions'][0]['entity'] == link for c in gates)
assert gates[0]['card']['tap_action']['confirmation']['text']
source = source.replace('use_card = true','use_card = false').replace('bindings = {}',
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
alerts, trip = dash['views'][-1]['sections']
status = next(c['content'] for c in trip['cards'] if c.get('type')=='markdown' and 'title' in c)
alert = next(c['content'] for c in alerts['cards'] if c.get('type')=='markdown' and 'title' in c)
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
assert 'warning' in live(alert)
data[link]='on'
assert 'success' in live(alert)
data[card['entities']['fault']]='on'
assert 'alert-type="error"' in live(alert) and 'success' not in live(alert)
action = next(c['tap_action'] for c in trip['cards'] if c['type']=='button')
assert action['perform_action']=='input_button.press' and action['confirmation']['text']
assert action['target']['entity_id']=='input_button.back'
