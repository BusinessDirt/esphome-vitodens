# ESPHome Vitodens

Connect a Viessmann Vitodens boiler to Home Assistant over local Wi-Fi. An ESP32-S3 reads the Vitotronic controller through a USB Optolink cable using P300. The boiler runs its own control program. GitHub is used when building the firmware. No Viessmann account or cloud service is required for operation.

**Supported installation** — Vitodens 300-W B3HB, Vitotronic 200 HO2B, controller ID `0x20CB`, system layout `00:2` with one unmixed heating circuit and a hot water cylinder. A matching controller ID alone does not establish compatibility. The firmware checks the model and waits for two matching layout readings before enabling HC1 controls.

[Install](#installation) · [Upgrade](#updating-and-rolling-back) · [Dashboard](#home-assistant-dashboard) · [Schedules](#weekly-schedules) · [Holiday](#holiday-setback) · [Energy](#energy-and-operating-statistics)

## Requirements

- Home Assistant with the ESPHome integration and ESPHome Device Builder. The build target is ESPHome 2026.11.3.
- ESP32-S3 with native USB host support. The example uses 16 MB flash, 8 MB octal PSRAM and a separate USB-to-UART port.
- A Viessmann USB Optolink cable with a CP2102 bridge (`10C4:EA60`), a suitable OTG adapter and a regulated board supply.
- A 2.4 GHz Wi-Fi network accessible from Home Assistant.

Check the board schematic for USB host power. Power routing varies between boards. Avoid connecting two power supplies to linked VBUS rails. Connect the Optolink cable to the native USB host port and seat the optical head on the boiler's external interface. Use the USB-to-UART port for first installation and logging. The package configures 4800 baud, 8 data bits, even parity and 2 stop bits.

## Installation

For the published **v4.1.1** release, use its [original configuration](https://github.com/BusinessDirt/esphome-vitodens/blob/v4.1.1/examples/esp32-s3.yaml). The examples below target the new source layout on `main` after merge. Pin `vitodens_ref` to a commit or release containing this layout for reproducible builds. The project version is unchanged.

1. In Device Builder, create an ESP32-S3 device. Start from the [complete configuration](docs/examples/esp32-s3.yaml) and choose a unique node name and friendly name.
2. In the local ESPHome secrets file, define `wifi_ssid`, `wifi_password` and `vitodens_api_key`. Use a random 32-byte base64 key, for example generated with `openssl rand -base64 32`. The example also uses it for OTA encryption. Keep secrets and device logs private.
3. Set `vitodens_language` to a [catalog code](src/translations). Load the generated substitutions and the shared core together. Keep the two Git references identical.
4. Validate and install over USB. Open the logs and look for the CP2102, a successful P300 handshake, controller ID `20CB` and layout `00:2`.
5. In Home Assistant, open **Settings → Devices & services → Add integration → ESPHome**. If discovery is unavailable, enter the device IP, port 6053 and the API key. Verify temperatures and operating mode against the boiler before using controls.

| Language | Firmware code | Dashboard generator |
| --- | --- | --- |
| German (default) | `de` | [German](src/home-assistant/generated/de/dashboard.jinja) |
| English | `en` | [English](src/home-assistant/generated/en/dashboard.jinja) |

For a node already configured with Wi-Fi, API, OTA, USB and board settings, merge these Git sections into the existing YAML. The snippet selects English. Use `de` to retain the German entity names on an existing installation.

```yaml
substitutions:
  vitodens_ref: main  # Pin to a commit containing the new layout before deployment.
  vitodens_language: "en"
  vito_cycle_threshold: "6"

packages:
  vitodens:
    url: https://github.com/BusinessDirt/esphome-vitodens
    ref: ${vitodens_ref}
    files:
      - "src/packages/generated/${vitodens_language}.yaml"
      - src/packages/core.yaml

external_components:
  - source:
      type: git
      url: https://github.com/BusinessDirt/esphome-vitodens
      ref: ${vitodens_ref}
      path: src/components
    components: [vitodens, vito_dhw]
```

## Updating and rolling back

**Migrating to the catalog layout?** Replace the old single package reference and component path with the two Git sections above. Replace `vitodens_root` and `vitodens_version` with `vitodens_ref` and `vitodens_language`. The two legacy package files have been removed. Keep your existing firmware language to preserve entity names. Copy dashboard options, bindings, anchor and overrides to the new generator. Review existing automations before replacing a blueprint at its original path.

**Upgrading from v4.0.0?** Save a copy of the current dashboard. Transfer `dashboard_options`, `bindings`, `anchor` and `overrides` to the new generator, then replace the dashboard YAML with the rendered result. Update bookmarks from `automationen` to `steuerung`. No firmware flash or blueprint reimport is needed.

**Upgrading from v3.1.0?** Keep the ESP firmware, blueprints, helpers, IDs and Energy settings. Copy the existing `bindings`, `anchor` and `overrides` values into the new generator. Save a copy of the old dashboard first. Test the new dashboard alongside it before removing the old resource. Older v2.8 and v3.0 installations can also use this dashboard. Follow the [holiday instructions](#holiday-setback) if you want the optional v3.1 planner.

Back up the node YAML and Home Assistant. When upgrading from v2.7.0, update both Git sections as described above, validate and select **Install → Wirelessly**. Before updating, record the entity IDs of the electricity and three gas counters. The new firmware omits the day suffix and removes previous-day readings. ESPHome may expose the renamed sensors as new entities. Verify the four energy mappings and any automations after reconnecting. Keep old statistics and avoid configuring old and new sources for the same consumption. Regenerate the dashboard using the matching template.

To roll back, restore the previous package path, component source path and [release tag](https://github.com/BusinessDirt/esphome-vitodens/releases). A firmware rollback does not reverse settings already written to the boiler.

Switching firmware languages can change entity IDs and statistics associations. Check scripts, automations and dashboards after changing language. On older local installations remove the local driver include before adding the Git sections. Keep the working API key, networking and OTA configuration.

## Home Assistant dashboard

Overview examples from v4.0.0

![Dark overview using ApexCharts](docs/preview.png)

[Native light theme](docs/native.png) · [Mobile layout](docs/mobile.png) · [Performance checks](docs/performance.md)

The five Sections views cover live operation, energy, heating trends, controls and diagnostics. Controls opens with holiday planning, followed by heating settings and alerts. Short labels apply only to dashboard cards. The generator produces ordinary dashboard YAML. The default profile uses only built-in Home Assistant cards. It inherits the selected theme. The optional HACS cards load their own frontend code. No project JavaScript file, custom CSS or JavaScript expressions are required.

### Install the dashboard

1. Open the raw [German](src/home-assistant/generated/de/dashboard.jinja) or [English](src/home-assistant/generated/en/dashboard.jinja) generator in the desired display language. It recognizes firmware entity names from all catalogs. Firmware states and select options remain in the firmware language. Paste it into **Developer tools → Template**. Set your existing [bindings](#connect-automations) and the desired options at the top.
2. Keep the defaults for native cards. To enable either optional integration, first install its dashboard resource via HACS and refresh all clients. Use [ApexCharts Card](https://github.com/RomRider/apexcharts-card) v3.0.0 for the enhanced charts and [Auto-Entities](https://github.com/thomasloven/lovelace-auto-entities) v1.16.1 for dynamic lists. Each option works independently.
3. Copy the rendered result starting with `title: Vitodens`. Create an empty dashboard under **Settings → Dashboards**. Open **Edit dashboard → ⋮ → Raw configuration editor**, paste the result and save. Check the link, sensor names, heating limits, alerts and helper bindings before using any controls.
4. After retiring all v3 dashboards that use `custom:vitodens-overview`, remove the old `/local/esphome-vitodens.js` entry from **Dashboards → Resources**. Keep it if you still need a rollback. A v3 dashboard remains available in the [v3.1.0 release](https://github.com/BusinessDirt/esphome-vitodens/tree/v3.1.0).

| Generator option | Default | Effect |
| --- | --- | --- |
| `apexcharts` | `false` | Replace native statistics graphs with ApexCharts, including stacked gas bars. Each energy chart has 7, 14 and 30 day buttons plus a 12 month option. Each opens on 14 days. The native profile retains a separate annual gas chart in full mode. |
| `auto_entities` | `false` | Populate the alert list and list unavailable boiler entities in Diagnostics. The native alert summary works without HACS. |
| `compact_mode` | `false` | Remove the overview chart and gauges, shorten the detail pages and keep temperature history in Heating. |
| `show_energy` | `true` | Include 14-day energy trends, daily and monthly changes. The full view also compares two 168-hour windows of gas use and mean outdoor temperature. |
| `show_automations` | `true` | Include the trip planner and alerts in Controls. Hiding these sections leaves automations running. |
| `show_diagnostics` | `true` | Include diagnostics, fault history and manual meter checks. |

In Heating, the ApexCharts burner chart shows daily starts on the left axis and daily runtime in hours on the right. Both series use daily changes in the cumulative counters. Compare values using the corresponding axis.

Enable Recorder and statistics for the displayed sensors. The overview chart reads five-minute averages, while tiles display current readings. Day and month changes can differ from the live boiler counters during the first day or a recording gap. Temperature spread is reported in kelvin for matching °C or °F inputs. Native graph colors follow the frontend palette. Always check color contrast in third-party themes.

### Connect automations

In the Controls view use the import buttons, review the blueprint and create one automation per desired function. The [holiday setup](#holiday-setback) needs helpers and intentionally changes a target. For alerts select the Optolink connection, burner fault and frequent cycling binary sensors of the same installation. Choose the notification language. [Import alerts directly](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fgithub.com%2FBusinessDirt%2Fesphome-vitodens%2Fblob%2Fmain%2Fsrc%2Fhome-assistant%2Fgenerated%2Fen%2Falerts.yaml) or use the [YAML](src/home-assistant/generated/en/alerts.yaml).

Alerts create local persistent notifications after three minutes of lost communication or when a connected boiler reports a fault or frequent cycling. Recovery dismisses the relevant notice. Startup and reconnect reconcile local notices. Optional actions run on new alert events and can use `{{ message }}`. Leave them empty for local notifications only. These automations depend on Home Assistant being online.

To show configured automation states in place of import buttons, replace the empty `bindings` line at the top of the generator, then regenerate the dashboard. Use your actual IDs and omit unused keys. The complete holiday binding shows an editable trip planner with a live countdown. The alerts view shows current sensor states immediately, including when alerts are disabled. The three-minute delay applies to connection notifications only.

```jinja
{% set bindings = {
  'alerts': 'automation.vitodens_alerts',
  'holiday': 'automation.vitodens_holiday',
  'departure': 'input_datetime.vitodens_departure',
  'arrival': 'input_datetime.vitodens_return',
  'snapshot': 'input_text.vitodens_snapshot',
  'away_helper': 'input_number.vitodens_away_target',
  'return_button': 'input_button.vitodens_return'
} -%}
```

If multiple boilers are found, set `anchor` to the Optolink connection entity ID. Use `overrides` for renamed entities. The generator restricts matches to the same ESPHome config entry and domain. Regenerate after adding sensors or changing IDs. Back up any custom dashboard changes first.

The parent exposes the link, diagnostics, write lock and schedule editor. Five children group the heating circuit, hot water, boiler hydraulics, burner and gas usage. Target individual entities in automations. Whole-device actions can include children.

## Controls

**Allow writes for 5 minutes** starts off. It unlocks the controller for all connected clients. Restrict network and Home Assistant access. Use one operation at a time, wait for **Write status** and verify the actual setting on the boiler. Lock again afterwards. A timeout after transmission can leave the result unknown. Check the boiler before retrying.

| Setting | Accepted input | Register |
| --- | --- | --- |
| Normal room target | 3–37 °C | 2306 |
| Reduced room target | 3–37 °C | 2307 |
| Hot water target | 50–60 °C | 6300 |
| Curve slope | 0.2–3.5 | 27D3 |
| Curve offset | −13 to +40 K | 27D4 |
| Operating mode | Standby, hot water only, heating and hot water | 2323 |
| Economy and party modes | Off or on | 2331, 2330 |

These are software input limits. Follow the manufacturer's frost, hygiene and scald protection guidance. Turning climate heating off from heating mode selects hot water only. The room target affects the whole circuit. The ESP does not time out economy or party settings.

## Weekly schedules

**Experimental on HO2B.** First compare the readback with the physical display. Record the original time windows. Leave the schedule unchanged if the entries differ or the controller uses an automatic linked program.

1. Select **Schedule circuit** (HC1, hot water or circulation) and **Schedule weekday**. Press **Read schedule** and verify the displayed circuit, day and times.
2. Enter all desired windows for that day in **Schedule draft**. For example, `06:00-09:00,16:30-22:00`. Use one to four ordered, non-overlapping intervals, ten-minute steps, commas and no spaces. Only an end time may be 24:00. Empty drafts are rejected.
3. Within five minutes of reading, unlock and press **Apply schedule** once. This replaces the entire day. The driver checks the original eight bytes again, skips identical settings, writes at most once and verifies the returned schedule. A changed original cancels the write. Check **Write status** and the boiler display, then lock again.

The only schedule addresses are the seven daily slots at eight-byte intervals beginning at 0x2000, 0x2100 and 0x2200. Reading a draft or changing a selector never writes to the controller.

## Holiday setback

The [optional Home Assistant blueprint](src/home-assistant/generated/en/holiday.yaml) temporarily lowers the normal HC1 room target. It leaves the native holiday register, hot water, reduced target and weekly schedules unchanged. Home Assistant must be available to restore the previous setting.

### Installation and v3.0 migration

1. Upgrade between trips. Keep your existing departure and return helpers (both date and time) and a dedicated text helper (at least 64 characters, no initial value). For a new installation create them, leave the text empty and set both dates equal until ready. Check that the schedule cannot start while you configure it.
2. For the new controls add the [optional helper package](src/home-assistant/generated/en/holiday-helpers.yaml). If using `homeassistant.packages: !include_dir_named packages`, save it under `/config/packages/vitodens_holiday.yaml`. Alternatively add the two helper definitions under their respective top-level keys in configuration.yaml. Avoid duplicate keys. Check configuration and restart Home Assistant. Set the number helper to the desired whole °C **before connecting it**. A new helper may start at its minimum of 12 °C. The button must be dedicated to this boiler.
3. [Import the blueprint](https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url=https%3A%2F%2Fgithub.com%2FBusinessDirt%2Fesphome-vitodens%2Fblob%2Fmain%2Fsrc%2Fhome-assistant%2Fgenerated%2Fen%2Fholiday.yaml) or update the existing holiday blueprint **at the same path**. Back up the original first. Keep only one automation per boiler. Choose the three original helpers, the climate entity, the write switch and the fixed target. The optional helper overrides the fixed value. If configured but unavailable or invalid, it blocks new departures. Existing trips can still return.
4. In an existing YAML automation keep the ID, path and original inputs. Add the two lines below under `use_blueprint.input`. Reload automations after updating both the file and inputs. For UI automations select the corresponding helpers in the blueprint editor.

```yaml
        away_helper: input_number.vitodens_away_target
        return_button: input_button.vitodens_return
```

5. Add those same two IDs to the dashboard [bindings](#connect-automations), keeping your actual automation and helper IDs. Regenerate the dashboard. Without these optional inputs the existing fixed temperature and scheduled return still work. Dashboard bindings alone do not configure the automation.

### Operating the planner

- Set a new future departure first, choose a lower temperature and set the return last. Check the countdown in the Controls view. A valid time range is the schedule. There is no separate activation step when the automation is enabled.
- Every minute the automation checks for a transition. It requires heating mode and a closed write switch. It opens shared write access briefly at each transition. It only lowers the normal target. Confirm the change at the controller.
- New trips store the previous target, actual setback target and planned return at departure. Leave the schedule alone during the trip. Use **Return now** and confirm to request an early return on the next eligible minute. A press before departure does not cancel a future trip. Change the departure for each new trip.
- A manual target change is preserved on return. Leave Home Assistant and the automation running for the whole trip. If the helper starts with `pending|`, check the physical target and lock. An interrupted or unconfirmed operation requires manual review. Restore the desired target and clear the helper after the trip.
- Test a short trip while home. Check the countdown, lower target, early return, original target and closed write switch. Then repeat with a different departure and allow the scheduled return. Do not rely on this automation for frost protection.

## Energy and operating statistics

- **Gas** — With writes locked, press **Run gas diagnostic**. It reads the current day's heating and hot water consumption (0x9000, 0x9134). Compare today's sum with the boiler. Enable **Record gas consumption** only after verification. Two matching readings are needed initially and after a drop. Polling is once per minute while locked.
- **Energy dashboard** — Use **Total gas** as the single gas source in kWh. Heating and hot water may be added as individual gas devices. Avoid counting the same gas twice if a whole-home meter is already configured. These are boiler estimates. Home Assistant measures changes from the first observed value, so the first day may be partial.
- **Heat** — The estimate uses 0.001163 × L/h × positive boiler-to-return temperature difference in K. The return is calculated. Heat integration skips gaps over 35 seconds and starts at zero on boot.
- **Efficiency** — This is the estimated water-side heat divided by boiler-reported gas energy since the first observed gas increment. It requires another 5 kWh of gas and continuous data. Daily resets and gaps restart the observation. Coarse gas increments and temperature estimates can yield values above 100%. Use this as a trend only.
- **Cycling** — Rolling one-hour and 24-hour windows use the boiler counters. Wait a full window after boot or a counter gap over 150 seconds. Runtime per start divides operating minutes by starts over 24 hours. Zero starts gives no average. The default alert threshold is six starts per rolling hour. Adjust `vito_cycle_threshold` to the installation. It is not a manufacturer fault threshold.
- **Communication** — The error counter covers protocol failures since boot. The success percentage compares accepted replies with accepted replies plus protocol failures. It does not measure Wi-Fi signal strength.
- **Fault history** — Select a slot from 1 to 10 and press **Read fault history**. The result contains the raw fault code and a provisional BCD timestamp. No history is cleared.
- **Electricity** — Under **Vitodens Boiler and hydraulics**, use **Electricity** (German **Stromverbrauch**) for the boiler under individual electrical devices in Home Assistant Energy. Leave instantaneous power blank. Do not add a second grid source. View previous days in Home Assistant. The counters still reset daily and the recorder must include the sensors. Unrecorded periods are not backfilled. The first day may show only the increase since setup.
- **Electricity polling** — The current day register (0x9268) is queried every minute. The driver converts integer Wh to kWh and confirms a drop before publishing a new daily cycle. It skips automatic reads while unlocked or busy. A communication failure during an electricity query pauses automatic reads of that register until a successful manual read or reboot. The manual read button still exposes raw Wh. Values above 24,000 Wh per day are filtered as implausible for this residential boiler.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No CP2102 detected | Native USB host port, adapter, power and USB ID |
| USB connected but no P300 handshake | Optical head seating, controller compatibility and UART settings |
| Controls remain locked | Check the model, two matching schema reads, Wi-Fi access and pending requests |
| Unknown analytics | Wait for the observation period. Enable gas acquisition for efficiency |
| Optional query interrupts polling | Stop using that query and allow the P300 connection to recover |

## Development

Use Python 3.12, Git, OpenSSL and g++. Install `requirements.txt` in a virtual environment and run `bash tests/check.sh`. This checks the catalogs and generated files, exercises the controller, renders dashboards against each firmware language, tests both automation blueprints and builds the firmware from a temporary Git repository.

### Adding a language

All translations live in [JSON catalogs](src/translations). To add French, run the following from the repository root.

```sh
python scripts/translate.py init fr
# Translate the values in src/translations/fr.json, including meta.name.
python scripts/translate.py validate
python scripts/translate.py generate
python scripts/translate.py check
```

Use a code such as `fr` or `pt-BR`. Keep the keys from `en.json`, placeholder names and the literal `{{ message }}` in the alerts description. Entity and select labels must be unique within their groups. Use single-line text. Run `generate --language fr` for one locale and shared resources. Commit the catalog and generated changes together. CI discovers catalogs automatically and runs one job per language. Use `bash tests/check.sh fr` to run a single job locally.

The generator writes [ESPHome substitutions](src/packages/generated), a [compile-time header](src/components/vitodens/i18n.h), and [Home Assistant files](src/home-assistant/generated). Only the selected firmware language is compiled. Edit the [templates](src/home-assistant/templates) for shared dashboard or automation changes. Use `[[ quote('dashboard.overview') ]]` for YAML and Jinja string literals and `[[ text('dashboard.overview') ]]` for plain Markdown. Home Assistant evaluates the remaining Jinja expressions. Dashboard import buttons use the corresponding language on `main`. For a pinned installation, import the blueprint from the same commit manually.

Hardware evidence covers basic readings, the normal room target, daily gas totals, a Monday HC1 schedule response and two electricity readings consistent with the rounded boiler display. Schedule writes, fault records, automatic electricity polling and the holiday automation still require on-site verification. No CI test operates a real boiler.

[OpenV register map](https://github.com/openv/vcontrold/blob/master/xml/300/vito.xml) · [ESPHome packages](https://esphome.io/components/packages/) · [Home Assistant gas tracking](https://www.home-assistant.io/docs/energy/gas/)

MIT license. This independent project is unaffiliated with Viessmann.
