# ESPHome Vitodens

Monitor and control a Viessmann Vitodens boiler locally in Home Assistant. An ESP32-S3 communicates with the boiler over USB Optolink using P300. The boiler keeps running its own control program. No Viessmann account or cloud service is required.

**Supported system** — Vitodens 300-W B3HB with Vitotronic 200 HO2B, controller ID `0x20CB`, layout `00:2`, one unmixed heating circuit and a hot water cylinder. Check the layout as well as the controller ID.

[Installation](#installation) · [Dashboard](#home-assistant-dashboard) · [Controls](docs/controls.md) · [Automations](docs/automations.md) · [Energy](docs/energy.md) · [Firmware API](https://businessdirt.github.io/esphome-vitodens/) · [Changelog](CHANGELOG.md)

![Dashboard overview with ApexCharts](docs/preview.png)

[Native cards](docs/native.png) · [Mobile layout](docs/mobile.png)

## Installation

- Home Assistant with the ESPHome integration and ESPHome Device Builder. The build target is ESPHome 2026.11.3.
- ESP32-S3 with native USB host support. The example uses 16 MB flash, 8 MB octal PSRAM and a separate USB-to-UART port.
- A Viessmann USB Optolink cable with a CP2102 bridge (`10C4:EA60`), a suitable OTG adapter and a regulated board supply.
- A 2.4 GHz Wi-Fi network accessible from Home Assistant.

Check the board schematic for USB host power. Power routing varies between boards. Avoid connecting two power supplies to linked VBUS rails. Connect the Optolink cable to the native USB host port and seat the optical head on the boiler's external interface. Use the USB-to-UART port for first installation and logging. The package configures 4800 baud, 8 data bits, even parity and 2 stop bits.

1. Create an ESP32-S3 device in ESPHome Device Builder. Copy the [complete configuration](docs/examples/esp32-s3.yaml) and choose a unique node name and friendly name.
2. Add `wifi_ssid`, `wifi_password` and `vitodens_api_key` to ESPHome secrets. Generate the key with `openssl rand -base64 32`. Keep secrets and device logs private.
3. Set `vitodens_language` to `"de"` or `"en"`. Validate and install over USB. Check the logs for the CP2102, a P300 handshake, controller ID `20CB` and layout `00:2`.
4. In Home Assistant, open **Settings → Devices & services → Add integration → ESPHome**. Enter the node IP and API key. Verify temperatures and operating mode against the boiler.

For an existing ESP32-S3 node with USB, networking and board settings configured, merge these sections into the device YAML. Keep both Git sources on the same release.

```yaml
substitutions:
  vitodens_ref: v5.1.0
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

## Home Assistant dashboard

Choose the dashboard language independently of the firmware. Select options and controller messages follow the firmware language. Changing the firmware language can affect entity IDs and statistics.

| Language | Firmware code | Dashboard generator | Blueprints and helpers |
| --- | --- | --- | --- |
| Deutsch | `de` | [Dashboard](src/home-assistant/generated/de/dashboard.jinja) | [Automationen](src/home-assistant/generated/de) |
| English | `en` | [Dashboard](src/home-assistant/generated/en/dashboard.jinja) | [Automations](src/home-assistant/generated/en) |

1. Paste the raw generator into **Developer tools → Template**. Set `anchor` to the Optolink connection entity ID if you have several boilers. Use `overrides` for renamed entities.
2. Adjust `dashboard_options` and optional [automation bindings](docs/automations.md#dashboard-bindings). The defaults use native cards.
3. Copy the output starting with `title: Vitodens`. Create an empty dashboard under **Settings → Dashboards**. Paste the output into **Edit dashboard → ⋮ → Raw configuration editor** and save.
4. Enable Recorder and statistics for the displayed sensors. Regenerate the dashboard after changing entity IDs or bindings.

| Option | Default | Effect |
| --- | --- | --- |
| `apexcharts` | `false` | Enhanced charts and selectable date ranges. Requires [ApexCharts Card](https://github.com/RomRider/apexcharts-card) v3.0.0. |
| `mushroom` | `false` | Use [Mushroom](https://github.com/piitaya/lovelace-mushroom) template cards for hot water share, temperature spread and holiday status. |
| `auto_entities` | `false` | Dynamic alerts and unavailable entities. Requires [Auto-Entities](https://github.com/thomasloven/lovelace-auto-entities) v1.16.1. |
| `compact_mode` | `false` | Hide overview gauges and chart, shorten detail views. |
| `show_energy` | `true` | Show daily and monthly consumption trends. |
| `show_automations` | `true` | Show the holiday planner and alerts. Hiding them leaves automations running. |
| `show_diagnostics` | `true` | Show fault history, communication statistics and meter checks. |

Enable `mushroom`, `apexcharts` and `auto_entities` together for the enhanced layout. Install the selected cards through HACS first. For hot water share, set `show_energy` to `true` and `compact_mode` to `false`. For holiday status, bind departure, arrival and snapshot in the generator.

## Operating the boiler

**Writes are locked by default.** Unlocking grants all connected clients write access for up to five minutes. Restrict access, make one change at a time, verify the readback on the boiler and lock again. If a request times out, check the physical setting before retrying.

- [Controls and weekly schedules](docs/controls.md) covers accepted values and experimental schedule editing.
- [Automations](docs/automations.md) explains local alerts, holiday helpers and early return.
- [Energy and statistics](docs/energy.md) explains gas diagnostics, electricity monitoring and Home Assistant Energy setup.

Hardware evidence covers basic readings, the normal room target, daily gas totals, a Monday HC1 schedule response and two electricity readings consistent with the rounded boiler display. Schedule writes, fault records, automatic electricity polling and the holiday automation still require on-site verification. No CI test operates a real boiler.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| No CP2102 detected | Native USB host port, adapter, power and USB ID |
| USB connected but no P300 handshake | Optical head seating, controller compatibility and UART settings |
| Controls remain locked | Check the model, two matching schema reads, Wi-Fi access and pending requests |
| Unknown analytics | Wait for the observation period. Enable gas acquisition for efficiency |
| Optional query interrupts polling | Stop using that query and allow the P300 connection to recover |

## Development

See the [development guide](docs/development.md) for tests and adding languages, and [performance checks](docs/performance.md) for dashboard measurements.

[OpenV register map](https://github.com/openv/vcontrold/blob/master/xml/300/vito.xml) · [ESPHome packages](https://esphome.io/components/packages/) · [Home Assistant gas tracking](https://www.home-assistant.io/docs/energy/gas/)

MIT license. This independent project is unaffiliated with Viessmann.
