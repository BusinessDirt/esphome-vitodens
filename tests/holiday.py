"""Parse the automation blueprint and simulate decisions without any HA writes."""
from datetime import datetime, timezone
from pathlib import Path
import sys
import yaml
from jinja2.nativetypes import NativeEnvironment
from jinja2 import StrictUndefined


class Loader(yaml.SafeLoader):
    pass


Loader.add_constructor("!input", lambda loader, node: node.value)
blueprint = yaml.load(Path(f"src/home-assistant/generated/{sys.argv[1]}/holiday.yaml").read_text(), Loader=Loader)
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


def transition(when, memory, target, *, number=None, pressed=None, start=100, end=200):
    data = {"departure": start, "arrival": end, "snapshot": memory,
            "input_number.target": number, "input_button.back": pressed}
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
        if key == "fixed_target":
            args[key] = 15
        elif key == "away_id":
            args[key] = "input_number.target" if number is not None else ""
        elif key == "button_id":
            args[key] = "input_button.back" if pressed is not None else ""
        else:
            args[key] = env.from_string(value).render(**args)
    if not env.from_string(blueprint["conditions"][0]["value_template"]).render(**args):
        return None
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
# Only read the optional target at departure. Returning uses the stored pair.
assert transition(100, "", 19, number="16.0") == 16
for bad in ("unavailable", "unknown", 11, 23, 16.5, 19, 20):
    assert transition(100, "", 19, number=bad) is None
trip = "active|trip-100|19|16|200|101"
assert transition(130, trip, 16, pressed=99) is None
assert transition(130, trip, 16, pressed=131) is None
assert transition(130, trip, 16, pressed=115) == 19
assert transition(130, trip, 17, pressed=115) == "manual"
assert transition(130, "done-trip-100", 19, pressed=115) is None
assert transition(130, "pending|trip-100|19|16", 16, pressed=115) is None
assert transition(210, trip, 16, number="unknown", start=500, end=600) == 19
assert transition(210, trip, 16, start=0, end=0) == 19
assert transition(210, "active|trip-100|37.5|16|200|101", 16) is None
assert transition(210, "active|trip-100|19|16", 16, start=150) is None
print("Holiday template decisions OK")
