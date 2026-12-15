"""Generate English packages from the German sources. Keep identifiers stable."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
labels = json.loads((root / "scripts/en.json").read_text())
pattern = re.compile("|".join(map(re.escape, sorted(labels, key=len, reverse=True))))

for folder, stem, suffix in [
    ("packages", "vitodens", "yaml"),
    ("home-assistant", "dashboard", "jinja"),
]:
    source = (root / "src" / folder / f"{stem}.{suffix}").read_text()
    if suffix == "yaml":
        missing = set(re.findall('name: "([^"]+)"', source)) - labels.keys()
        if missing:
            raise ValueError(f"Missing labels: {missing}")
    translated = pattern.sub(lambda match: labels[match[0]], source)
    translated = translated.replace("vitodens::english = false", "vitodens::english = true")
    (root / "src" / folder / f"{stem}-en.{suffix}").write_text(translated)
