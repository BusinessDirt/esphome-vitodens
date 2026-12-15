"""Catalog validation and stable firmware option ordering."""

from pathlib import Path
import re
import sys
import unittest

import yaml

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import translate as tr


class TranslationTests(unittest.TestCase):
    def test_bad_catalogs(self):
        ref = {"mode.a": "Start", "mode.b": "Stop", "status.value": "Value {value}"}
        for change in (
            {"mode.a": ""},
            {"mode.a": None},
            {"mode.a": "Stop"},
            {"mode.a": "{{ unsafe }}"},
            {"unknown.key": "Extra"},
            {"status.value": "Wert {other}"},
        ):
            with self.subTest(change=change), self.assertRaises(ValueError):
                tr.validate("fr", ref | change, ref)
        with self.assertRaises(ValueError):
            tr.validate("fr", {}, ref)
        with self.assertRaises(ValueError):
            tr.unique_pairs([("a", "1"), ("a", "2")])

    def test_package(self):
        core = yaml.safe_load((tr.SRC / "packages/core.yaml").read_text())
        options = {s["id"]: s["options"] for s in core["select"]}
        for key, prefix, order in (
            ("vito_program", "mode", ["standby", "dhw", "heating_dhw"]),
            ("vito_weekday", "weekday", "mon tue wed thu fri sat sun".split()),
            ("vito_group", "circuit", ["hc1", "dhw", "circulation"]),
        ):
            self.assertEqual(
                options[key], ["${vito_" + prefix + "_" + name + "}" for name in order]
            )
        for locale, data in tr.catalogs().items():
            substitutions = yaml.safe_load(tr.package(locale, data))["substitutions"]
            self.assertEqual(substitutions["vito_locale"], locale)
            source = (tr.SRC / "packages/core.yaml").read_text()
            required = set(re.findall(r"\$\{(vito_\w+)\}", source))
            self.assertEqual(
                required, substitutions.keys() | core["substitutions"].keys()
            )
            for item in core["select"]:
                for value in item["options"]:
                    if value.startswith("${"):
                        self.assertTrue(substitutions[value[2:-1]])

    def test_third_language(self):
        catalogs = tr.catalogs()
        data = catalogs["en"] | {
            "meta.name": "Français",
            "dashboard.overview": 'Vue: "été" #1',
            "mode.standby": "À l’arrêt",
            "entity.boiler_temperature": "Température d'eau",
        }
        tr.validate("fr", data, catalogs["en"])
        outputs = dict(tr.artifacts(catalogs | {"fr": data}))
        self.assertIn("VITO_LANG_FR", outputs[tr.HEADER])
        self.assertIn("À l’arrêt", outputs[tr.HEADER])
        self.assertIn(
            "Température d'eau", outputs[tr.HA / "generated/fr/dashboard.jinja"]
        )


if __name__ == "__main__":
    unittest.main()
