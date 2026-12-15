# Development

Use Python 3.12, Git, OpenSSL and g++. Install `requirements.txt` in a virtual environment and run `bash tests/check.sh`. This checks the catalogs and generated files, exercises the controller, renders dashboards against each firmware language, tests both automation blueprints and builds the firmware from a temporary Git repository.

## Firmware API documentation

The [documentation workflow](../.github/workflows/docs.yml) checks relevant pull requests and publishes the [firmware API](https://businessdirt.github.io/esphome-vitodens/) after changes to C/C++ sources, the Doxygen setup, the API entry page or `VERSION` reach `main`. To republish manually, select **Actions → Firmware API documentation → Run workflow → main**. Other branches only run the build. Publishing documentation does not create a firmware release.

Install Doxygen (tested with 1.18.0). Run `./scripts/doxygen.sh` and open
`build/doxygen/html/index.html` in a browser. The [entry page](api.md)
links to the controller, ESPHome adapter, schedules and measurements.
The offline build omits generated translation constants, source listings,
graphs, search and LaTeX. Git ignores the output.

| Command | Result |
| --- | --- |
| `./scripts/doxygen.sh -q` | Generate HTML and print only warnings and errors. |
| `./scripts/doxygen.sh --check -q` | Check private members and generated declarations too. Discard temporary output. |
| `./scripts/doxygen.sh -v` | Print build progress for troubleshooting. |
| `./scripts/doxygen.sh -h` | List script options. |

For a direct invocation from the repository root, use `mkdir -p build && doxygen -q Doxyfile`.
Doxygen's `-q` suppresses progress. The [Doxyfile](../Doxyfile) already sets
`QUIET = YES` and treats warnings as errors. Doxygen's `-s` only omits
comments when generating or updating a configuration file.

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
