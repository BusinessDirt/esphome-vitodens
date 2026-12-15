# Vitodens firmware API

The ESPHome polling loop and the hot water entity share one
@ref vitodens::Reader through @ref vitodens::controller().
Each call to @ref vitodens::Reader::tick() advances the P300 session.
The callback delivers readings synchronously. Copy auxiliary payloads before
returning from the callback.

## Where to start

| Task | API |
| --- | --- |
| Follow polling and layout detection | @ref vitodens::Schedule and @ref vitodens::Detection |
| Look up a register or validate a setpoint | @ref vitodens::points and @ref vitodens::encode() |
| Understand hot water requests | @ref esphome::vito_dhw::Tank |
| Parse and verify weekly schedules | @ref vitodens::DayPlan and @ref vitodens::Extra |
| Follow daily meter resets | @ref vitodens::GasDay and @ref vitodens::ElectricityDay |
| Inspect heat, efficiency and burner statistics | @ref vitodens::HeatEstimate, @ref vitodens::Efficiency and @ref vitodens::BurnerWindow |

## Command results

A successful @ref vitodens::Reader::request() queues a change. The reader
compares the current value and verifies any write by reading it back.
Use @ref vitodens::Reader::notification() to consume the latest status.
After a timeout, check the device state before retrying.
