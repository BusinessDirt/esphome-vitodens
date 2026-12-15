# Changelog

## v5.1.0

- Enable `mushroom` in the dashboard generator for hot water share, estimated temperature spread and holiday status with a countdown and dynamic icon. Native cards remain the default.
- Display the empty alert list as a tile with Auto-Entities. Use blockquotes for dashboard notices and empty diagnostics.
- Regenerate the dashboard to apply these changes. No firmware update is required.

## v5.0.0

- **Breaking change:** The two standalone ESPHome packages have been removed. Load `src/packages/generated/<language>.yaml` and `src/packages/core.yaml` together, with external components from `src/components`.
- Choose the dashboard language independently of the firmware. German and English firmware retain their existing entity names. Select options and controller messages use the firmware language.
- Find localized dashboard generators, automation blueprints and holiday helpers in `src/home-assistant/generated/<language>/`.
- Add languages through validated JSON catalogs. CI discovers the catalogs and tests each language separately.

## v4.1.1

- Place the three Heating charts above their readings. The ApexCharts profile combines seven days of burner starts (left axis) and runtime in hours (right axis) as side-by-side columns. Native charts keep separate scales in separate cards.
- This update only affects the dashboard. Existing firmware and automations remain compatible.

## v4.1.0

- Show warnings as individual theme-aware tiles. Reserve one grid row for headings within sections and use concise local names in both languages.
- Switch gas, electricity and heat independently between 7, 14 or 30 days and 12 months with ApexCharts Card 3. Keep the native fallback.
- Move the trip planner above the heating controls and alerts below them. Update links from `automationen` to `steuerung`.
- Regenerate the dashboard with your existing options and bindings. Firmware, entity IDs and blueprints are unchanged.

## v4.0.0

- Replace the project-specific frontend module with native Sections, entity badges, tiles, gauges, a gated thermostat and recorder statistics. Keep the existing view paths and preserve holiday and write-lock behavior.
- Add independent ApexCharts and Auto-Entities options, a compact layout and optional views in both languages. Limit dynamic lists to the selected boiler.
- Show a gas breakdown, a rolling comparison with outdoor temperature, temperature spread and burner trends.
- **Migration** — Generate new YAML with the [dashboard instructions](README.md#home-assistant-dashboard). Replace the old `use_card` setting with `dashboard_options`. The legacy resource is only needed by older dashboards. No firmware, blueprint or Energy migration is needed from v3.1.0.

## v3.1.0

- Plan a trip from the German or English dashboard, see a live countdown and review active alerts. The existing JavaScript resource and ESPHome firmware are unchanged.
- Add an optional whole-degree target helper and a dedicated early return button. Freeze the original return time and targets for new trips. Preserve manual overrides and ignore earlier button presses.
- Existing fixed-target automations and four-field snapshots remain supported. Follow the [migration instructions](README.md#holiday-setback) between trips. Update the holiday blueprint before adding the optional inputs. Check the initial number helper value.

## v3.0.0

- Add a responsive local Vitodens overview with daily gas and electricity, live temperatures, connection state and a 24-hour history. A built-in alternative is available with `use_card = false`.
- Generate six views in German and English. Include weekly changes, monthly statistics, diagnostics and protected controls.
- Add a read-only alert blueprint with optional notification actions and link both blueprints from the dashboard. Existing holiday automations can be linked without re-importing.
- Follow the [dashboard instructions](README.md#home-assistant-dashboard). The firmware is unchanged from v2.8.0. No OTA update or Energy source migration is required for v2.8.0 users.

## v2.8.0

- Remove previous-day electricity and gas requests, the previous-day electricity sensor and its button.
- Shorten German and English daily counter names. The four energy counters retain kWh units and daily reset handling. Gas diagnostics now read the current pair only.
- Update both dashboard templates. Record existing entity IDs before upgrading and check Energy settings after installation. No historical statistics are deleted by this release.

## v2.7.0

- Add automatic electricity readings in kWh for today and yesterday. Use only today in Home Assistant Energy. Raw diagnostics remain available.
- Remove redundant HK1 and HC1 prefixes from 13 heating circuit labels. The schedule selector retains its circuit identifier. Check existing entity IDs, dashboards and automations when upgrading.
- Update both dashboard generators for the new labels and electricity readings. Test legacy names, a daily reset, invalid data and recovery after a failed query.

## v2.6.0

This release combines the planned 2.5 analytics and 2.6 controller features. Upgrade directly from v2.4.0. Keep the existing package path for German.

- Add rolling one-hour and 24-hour burner statistics, a configurable cycling threshold, heat-to-gas estimate and Optolink protocol counters.
- Add experimental daily schedule reads and guarded edits for HC1, hot water and circulation. Require a recent snapshot, compare before sending and verify afterwards.
- Add manual fault history and raw electricity queries. Energy units for electricity remain unconfirmed.
- Add the optional Home Assistant holiday setback blueprint. It changes the normal room target only and requires explicit installation.
- Add an English firmware package and dashboard, a new installation guide, C++ formatting rules and simulation coverage. Both languages compile in CI.

## v2.4.0

- Add the Vitodens Gasverbrauch child with opt-in polling and three daily kWh sensors.
- Extend the existing diagnostic button to read both yesterday and today. Check today's total against the boiler before enabling Gasverbrauch erfassen.
- Add gas readings to the optional dashboard. Test partial reads, register order, daily decreases and invalid values. No new boiler writes.

## v2.3.0

- Organize the existing entities under four ESPHome child devices. Check entity IDs and parent-wide actions after updating.
- Add estimated water-side power and energy since boot. Regenerate the dashboard for the new device layout.
- Add an optional one-shot read of yesterday’s candidate HO2B gas registers. Raw values go only to logs pending comparison with the boiler.
- Keep the existing write allowlist unchanged. See README for the upgrade and diagnostic procedure.

## v2.2.0

- Add a native Home Assistant dashboard with device-specific entity resolution, status alerts, 24-hour histories, daily burner statistics and controls.
- Add template rendering tests for custom IDs, ambiguous devices and invalid overrides.
- Firmware is unchanged from v2.1.0. Follow the dashboard instructions in the README once. No OTA update is required.

## v2.1.0

First Git distribution of the local 2.0 package.

- Load the P300 controller and the storage water heater from the same Git revision as the entity definitions.
- Preserve the German entity names and the controller's default write lock.
- Add a reproducible ESP32-S3 build check and synthetic read and write tests.
- For migration, replace the local package include with the Git blocks in the README. Keep device credentials, networking and OTA settings unchanged.
