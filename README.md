# ESPHome Vitodens

Local Home Assistant monitoring and control of a Viessmann Vitodens 300-W B3HB with Vitotronic 200 HO2B. An ESP32-S3 communicates with an Optolink USB cable over P300. The running device uses the ESPHome API and needs no vendor cloud.

This independent project targets controller ID `0x20CB` and system scheme `00:2` (one unmixed circuit and domestic hot water). The ID alone does not establish compatibility. The package keeps German entity names for existing installations.

## Hardware and software

- ESP32-S3 with native USB host, 16 MB flash and 8 MB octal PSRAM for the included example.
- CP2102 Optolink cable, USB ID `10C4:EA60`, at 4800 baud, 8E2. Plug it into the native USB host. Use UART0 for logging.
- Verify host power against the exact board schematic. Avoid connecting two power sources to linked VBUS rails.
- Tested build target: ESPHome 2026.11.3. The 2.0 predecessor was used for live readings and one normal room target change. Other writes have simulation coverage only. Check local readings before allowing changes.

## Install or migrate from 2.0

Back up the working device YAML and any local components. Keep the existing device name, API key, OTA settings and Wi-Fi configuration. Replace the old local Vitodens include with the following blocks. Merge any existing keys of the same name. Remove duplicate Vitodens sources. No local header or component folder is required for the Git version.

```yaml
substitutions:
  vitodens_version: v2.4.0

packages:
  vitodens:
    url: https://github.com/BusinessDirt/esphome-vitodens
    ref: ${vitodens_version}
    files: [packages/vitodens.yaml]

external_components:
  - source:
      type: git
      url: https://github.com/BusinessDirt/esphome-vitodens
      ref: ${vitodens_version}
    components: [vitodens, vito_dhw]

```

For a new device see [the complete example](examples/esp32-s3.yaml). Keep `wifi_ssid`, `wifi_password` and `vitodens_api_key` in your own ESPHome secrets file. Use a random 32-byte base64 key for the encrypted API. The example uses that key for OTA. Never commit device secrets, compiled firmware or real logs.

Validate the configuration and install it from ESPHome Device Builder. For an existing node choose **Install → Wirelessly**. Check **Optolink Verbindung**, **Anlagenschema** and **Heizkreise**. The reader checks the controller ID and waits for two matching schema responses before polling HK1. Keep the local backup until the update has been verified.

## Upgrade to v2.4.0

Back up Home Assistant and the working YAML first. Change only `vitodens_version` to `v2.4.0` in the existing Git setup, validate and install wirelessly. Check the ESPHome integration after reconnecting. The parent keeps the link, system diagnostics, outdoor temperature, gas test and write lock. Five logical children group the other entities.

| Child | Contents |
| --- | --- |
| Vitodens Heizkreis 1 | HK1 settings, operating mode, climate and controls |
| Vitodens Warmwasser | Tank, target, pumps and water heater |
| Vitodens Kessel und Hydraulik | Boiler, calculated return, pump, flow and heat estimates |
| Vitodens Gasverbrauch | Daily gas estimates and opt-in polling |
| Vitodens Brenner | Burner state, modulation, flue temperature, counters and faults |

Moving an entity can change its ID or statistics history. Check automations, scripts and dashboards before using controls. Avoid targeting the entire parent in actions because Home Assistant may include children. Target individual entities. Keep old statistics until you verify continuity.

## Heat and gas

Water-side output in kW is estimated as 0.001163 × L/h × positive temperature difference in K. Boiler temperature approximates supply temperature and return temperature is calculated. This includes heat transferred during tank charging where measured by the same circuit. The kWh estimate integrates consecutive readings by the trapezoidal rule. Missing samples, disconnects and intervals over 35 seconds break integration. The counter restarts at zero on boot. Home Assistant tracks increases with `total_increasing`. Neither value measures gas or electrical consumption.

### Enable daily gas statistics

1. After HK1 is confirmed, keep write access locked. Press **Gasdiagnose Vortag** once on the parent. It reads yesterday's heating and DHW (0x9004, 0x9138) followed by today's (0x9000, 0x9134). Each is a four-byte little-endian value interpreted as whole kWh. ESPHome logs show all four. An unsupported request can briefly interrupt polling.
2. On **Vitodens Gasverbrauch**, compare **Gasdiagnose heute** with today's total on the boiler. Yesterday's register sum matched the displayed daily total on one B3HB. Verify today's addresses on your controller before enabling statistics. If the total differs, leave polling off.
3. Turn on **Gasverbrauch erfassen**. The switch is local, defaults off and remembers its setting. It polls only today's pair every minute while write access is locked. Two matching pairs are required initially and after a decrease. Missing readings expire after eight minutes. A failed gas read or implausible value turns off polling. Inspect the logs before re-enabling.
4. In Home Assistant Energy settings, select **Gasverbrauch Gesamt heute** as the single gas source in kWh. Optionally add **Gasverbrauch Heizung heute** and **Gasverbrauch Warmwasser heute** as individual gas devices. Adding all three as sources doubles the total. If a separate whole-home meter is already the source, keep it and avoid adding the boiler as a second source for the same gas.

These are boiler estimates, not billing measurements. Daily energy sensors use `total_increasing`. Home Assistant records increases from the first observed value and detects the daily drop. The first day will be partial. Yesterday is diagnostic only. Missed rollovers, especially during outages, may cause discrepancies. No historical data is imported.

## Home Assistant dashboard

The optional [dashboard template](home-assistant/dashboard.jinja) uses built-in cards. Use the template matching the installed firmware. For v2.3.0 see [its template](https://github.com/BusinessDirt/esphome-vitodens/blob/v2.3.0/home-assistant/dashboard.jinja). For v2.1.0 or v2.2.0 use the [older template](https://github.com/BusinessDirt/esphome-vitodens/blob/v2.2.0/home-assistant/dashboard.jinja). It generates a static dashboard using the entity IDs on your installation.

1. With the ESPHome device connected, paste the entire template into **Developer tools → Template** in Home Assistant. Copy the rendered result starting with `title: Vitodens`.
2. If detection fails, set `anchor` to the entity ID of **Optolink Verbindung**. For renamed entities use the reported keys in `overrides`. The template checks each ID against the ESPHome config entry and domain. Enable any missing entities first.
3. Create a new empty dashboard under **Settings → Dashboards**. Open it, choose **Edit dashboard → ⋮ → Raw configuration editor** and replace the empty configuration with the rendered YAML. Save. Repeat generation if entity IDs change. Keep a backup of any local edits.
4. Check the readings under **Übersicht**. **Statistik** uses Recorder statistics for the two cumulative counters. The first day may be partial, and updates can lag. **Steuerung** shows the settings only while connected and unlocked. Visibility is no access control. The dashboard does not enable writes automatically.

## Controls and limits

**Schreibfreigabe 5 Minuten** starts off. Enable it only when intentionally changing a setting. Any client with control access can operate this switch. Restrict network and Home Assistant access accordingly.

| Entity | Function | Register |
|---|---|---|
| Heizung Haus | Normal room target, 3–37 °C | 2306 |
| Warmwasserspeicher Steuerung | Storage target, 50–60 °C | 6300 |
| HK1 Reduzierte Raumtemperatur einstellen | Reduced target, 3–37 °C | 2307 |
| HK1 Neigung einstellen | Curve slope, 0.2–3.5 | 27D3 |
| HK1 Niveau einstellen | Curve offset, −13 to +40 K | 27D4 |
| HK1 Betriebsart wählen | Standby, hot water only, heating and hot water | 2323 |
| HK1 Sparbetrieb schalten | Economy setting | 2331 |
| HK1 Partybetrieb schalten | Party setting | 2330 |

Turning climate heating off from heating mode selects hot water only. Use the program selector for standby. The heating target applies to the whole circuit. The temperature ranges are input limits. Follow the system's hygiene, frost and scald protection requirements. The ESP does not time out economy or party settings.

Send one change at a time. The controller reads the old value, skips identical values, sends at most one write and checks the reply and a fresh read. Wait for **Schreibstatus** to report **Rücklesung bestätigt** and verify on the boiler. If confirmation fails, check the actual setting before any further changes. The five-minute lock, disconnects, a reboot or reverting the firmware do not undo a change already sent.

## Updates and rollback

Select a [published release](https://github.com/BusinessDirt/esphome-vitodens/releases), change only `vitodens_version`, validate and install. Use the same procedure with the previous tag to roll back. For the original local 2.0 setup, restore its local folder and include. GitHub is used during builds. Publishing a release never flashes devices.

## Development

Use Linux with Python 3.12, Git, OpenSSL and g++. Run in an isolated Python environment.

```sh
python -m pip install -r requirements.txt
bash tests/check.sh
```

The check renders the dashboard with simulated device data, runs the host tests, creates a temporary local Git fixture, validates both Git imports and compiles the ESP32-S3 firmware with temporary credentials. ESP-IDF downloads may be required. No compiled images or secrets are published.

For a new release update VERSION, the version in the example and README, and CHANGELOG.md together. The release job runs after successful checks on main and skips existing releases. Review write changes against actual hardware before deploying.

## References

- [OpenV register definitions](https://github.com/openv/vcontrold/blob/master/xml/300/vito.xml)
- [B3HB register and control reference](https://github.com/alex1255/vitodens-b3hb-home-assistant-local)
- [P300 protocol examples](https://gist.github.com/artekw/1edd5efd02afb8b061a9c4089d9d2bc3)
- [ESPHome packages](https://esphome.io/components/packages/) and [external components](https://esphome.io/components/external_components/)

MIT license. This project is unaffiliated with Viessmann.
