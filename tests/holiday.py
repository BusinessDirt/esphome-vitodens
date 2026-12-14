"""Parse the automation blueprint and simulate decisions without any HA writes."""
from datetime import datetime, timezone
from pathlib import Path
import yaml
from jinja2.nativetypes import NativeEnvironment
from jinja2 import StrictUndefined


class Loader(yaml.SafeLoader):
    pass


Loader.add_constructor("!input", lambda loader, node: node.value)
blueprint = yaml.load(Path("home-assistant/holiday.yaml").read_text(), Loader=Loader)
env = NativeEnvironment(undefined=StrictUndefined)


def check_syntax(node):
    if isinstance(node, dict):
        for value in node.values():
            check_syntax(value)
    elif isinstance(node, list):
        for value in node:
            check_syntax(value)
    elif isinstance(node, str) and "{{" in node:
        env.from_string(node)


def transition(when, memory, target):
    data = {"departure": 100, "arrival": 200, "snapshot": memory}
    args = dict(
        now=lambda: datetime.fromtimestamp(when, timezone.utc),
        as_timestamp=lambda d, default=None: d.timestamp() if isinstance(d, datetime) else d,
        states=data.get,
        state_attr=lambda eid, key: target,
        has_value=lambda eid: True,
        device_id=lambda eid: "test",
        config_entry_id=lambda eid: "test",
        is_state=lambda eid, state: True,
    )
    for key, value in blueprint["variables"].items():
        args[key] = 15 if key == "away_target" else env.from_string(value).render(**args)
    assert env.from_string(blueprint["conditions"][0]["value_template"]).render(**args)
    choices = blueprint["actions"][0]["choose"]
    for index, choice in enumerate(choices):
        if env.from_string(choice["conditions"]).render(**args):
            if index and env.from_string(choice["sequence"][0]["if"]).render(**args):
                return "manual"
            return env.from_string(blueprint["actions"][1]["variables"]["target_temp"]).render(**args)
    return None


check_syntax(blueprint)
assert transition(90, "", 19) is None
assert transition(100, "", 19) == 15
assert transition(120, "pending|trip-100|19|15", 19) is None
assert transition(120, "active|trip-100|19|15", 15) is None
assert transition(210, "active|trip-100|19|15", 15) == 19
assert transition(210, "active|trip-100|19|15", 17) == "manual"
assert transition(210, "done-trip-100", 19) is None
print("Holiday template decisions OK")
