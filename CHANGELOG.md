# Changelog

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
