# Development

Use Python 3.12, Git, OpenSSL and g++. Install `requirements.txt` in a virtual environment and run `bash tests/check.sh`. This checks the catalogs and generated files, exercises the controller, renders dashboards against each firmware language, tests both automation blueprints and builds the firmware from a temporary Git repository.

## Adding a language

All translations live in [JSON catalogs](../src/translations). To add French, run the following from the repository root.

```sh
python scripts/translate.py init fr
# Translate the values in src/translations/fr.json, including meta.name.
python scripts/translate.py validate
python scripts/translate.py generate
python scripts/translate.py check
```

Use a code such as `fr` or `pt-BR`. Keep the keys from `en.json`, placeholder names and the literal `{{ message }}` in the alerts description. Entity and select labels must be unique within their groups. Use single-line text. Run `generate --language fr` for one locale and shared resources. Commit the catalog and generated changes together. CI discovers catalogs automatically and runs one job per language. Use `bash tests/check.sh fr` to run a single job locally.

The generator writes [ESPHome substitutions](../src/packages/generated), a [compile-time header](../src/components/vitodens/i18n.h), and [Home Assistant files](../src/home-assistant/generated). Only the selected firmware language is compiled. Edit the [templates](../src/home-assistant/templates) for shared dashboard or automation changes. Use `[[ quote('dashboard.overview') ]]` for YAML and Jinja string literals and `[[ text('dashboard.overview') ]]` for plain Markdown. Home Assistant evaluates the remaining Jinja expressions.

Dashboard import links use the tag from `VERSION`. Run the generator after changing the version and pin the same ref in the device example.

## Publishing a release

After merging the version change, sync your local `main` with GitHub and run `./scripts/release.sh` from a clean checkout. Authenticate with `gh auth login` first. The script checks `VERSION`, the remote commit and the release tag before dispatching [CI](https://github.com/BusinessDirt/esphome-vitodens/actions/workflows/ci.yml). GitHub Actions creates the tag and release once all language jobs pass.
