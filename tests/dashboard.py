"""Render with synthetic HA states built from the actual ESPHome package."""
from types import SimpleNamespace
import re
import yaml
from jinja2 import StrictUndefined
from jinja2.sandbox import ImmutableSandboxedEnvironment

env = ImmutableSandboxedEnvironment(undefined=StrictUndefined)
env.tests['search'] = lambda value, pattern: bool(re.search(pattern, value))
source = open('home-assistant/dashboard.jinja').read()
package = yaml.safe_load(open('packages/vitodens.yaml'))
names = {}
for group, items in package.items():
    if not isinstance(items, list):
        continue
    for item in items:
        if 'name' in item and group != 'button':
            domain = 'sensor' if group == 'text_sensor' else group
            names[f'{domain}.custom_{len(names)}'] = 'Test ' + item['name']
assert len(names) == 44
devices = {item['id'] for item in package['esphome']['devices'] if item['relation'] == 'child'}
assert len(devices) == 5
groups = {item['name']: item.get('device_id') for items in package.values()
          if isinstance(items, list) for item in items if 'name' in item}
assert set(groups.values()) == devices | {None}
assert all(groups[n] == 'vito_hk1' for n in groups if n.startswith('HK1'))
assert groups['Optolink Verbindung'] is None
assert groups['Warmwasserspeicher Steuerung'] == 'vito_dhw_device'
assert groups['Wärmeleistung geschätzt'] == 'vito_boiler'
assert groups['Brennerstarts'] == 'vito_burner'
link = next(k for k, v in names.items() if v.endswith('Optolink Verbindung'))
outside = next(k for k, v in names.items() if v.endswith('Außentemperatur'))

def render(anchor='', overrides=None, duplicate=False):
    states = [SimpleNamespace(name=names[link], entity_id=link)]
    if duplicate:
        states.append(SimpleNamespace(name='Other Optolink Verbindung', entity_id='binary_sensor.other'))
    template = source.replace("anchor = ''", f'anchor = {anchor!r}').replace(
        'overrides = {}', f'overrides = {overrides or {}!r}')
    return env.from_string(template).render(
        states=SimpleNamespace(binary_sensor=states),
        config_entry_id=lambda eid: 'test' if eid in names else 'other',
        integration_entities=lambda domain: list(names) + ["sensor.other"],
        state_attr=lambda eid, attr: names.get(eid, 'Other Außentemperatur')).strip()

result = render()
views = yaml.safe_load(result)['views']
assert len(views) == 3
assert set(re.findall(r'\w+\.custom_\d+', result)) == set(names)
assert 'Bitte oben' in render(duplicate=True)
assert render(link, duplicate=True) == result
names[outside] = 'Custom'
assert 'outside (' in render()
assert render(overrides={'outside': outside}) == result
assert 'views:' not in render(overrides={'outside': 'sensor.other'})
assert 'views:' not in render(overrides={'outside': link})
print('Dashboard OK')
