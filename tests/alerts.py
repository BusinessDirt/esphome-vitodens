"""Evaluate the actual branch conditions without sending notifications."""
from pathlib import Path
import yaml
from jinja2 import StrictUndefined
from jinja2.nativetypes import NativeEnvironment


class Loader(yaml.SafeLoader):
    pass


Loader.add_constructor("!input", lambda loader, node: node.value)
bp = yaml.load(Path("src/home-assistant/alerts.yaml").read_text(), Loader=Loader)
env = NativeEnvironment(undefined=StrictUndefined)
assert bp["triggers"][0]["for"] == "00:03:00"
assert bp["blueprint"]["input"]["extra"]["default"] == []
repeat = bp["actions"][1]["repeat"]
context = {k: "binary_sensor." + k for k in ("link", "fault", "cycling")}
context.update(language="de", state_attr=lambda *_: None)


def evaluate(template):
    return env.from_string(template).render(**context)


def simulate(trigger, link, fault, cycling):
    states = dict(link=link, fault=fault, cycling=cycling)
    context.update(trigger=dict(id=trigger, entity_id=context["fault"]),
                   is_state=lambda eid, state: states[eid.split('.')[1]] == state)
    result = []
    for source in evaluate(repeat["for_each"]):
        context["repeat"] = dict(item=source)
        for key, expression in repeat["sequence"][0]["variables"].items():
            context[key] = evaluate(expression)
        assert context["notice"].startswith("vitodens_link_")
        for choice in repeat["sequence"][1]["choose"]:
            if evaluate(choice["conditions"]):
                result.append(choice["sequence"][0]["action"].split(".")[1])
                break
        else:
            result.append(None)
    return result


assert simulate("lost", "unavailable", "unknown", "on") == ["create", None, None]
assert simulate("changed", "on", "on", "off") == ["create"]
assert "Brennerstörung" in context["message"]
assert simulate("changed", "on", "off", "off") == ["dismiss"]
context["language"] = "en"
assert simulate("startup", "on", "unknown", "on") == ["dismiss", None, "create"]
assert "Frequent cycling" in context["message"]
assert simulate("online", "on", "off", "off") == ["dismiss"] * 3
print("Alert decisions OK")
