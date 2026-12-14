# Changelog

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
