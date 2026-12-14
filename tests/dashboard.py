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
        if 'name' in item:
            domain = 'sensor' if group == 'text_sensor' else group
            names[f'{domain}.custom_{len(names)}'] = 'Test ' + item['name']
assert len(names) == 37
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
        device_id=lambda eid: 'test' if eid in names else None,
        device_entities=lambda device: list(names),
        state_attr=lambda eid, attr: names.get(eid)).strip()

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
