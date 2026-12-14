# Changelog

## v2.1.0

First Git distribution of the local 2.0 package.

- Load the P300 controller and the storage water heater from the same Git revision as the entity definitions.
- Preserve the German entity names and the controller's default write lock.
- Add a reproducible ESP32-S3 build check and synthetic read and write tests.
- For migration, replace the local package include with the Git blocks in the README. Keep device credentials, networking and OTA settings unchanged.
