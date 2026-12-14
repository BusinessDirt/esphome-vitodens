# Dashboard performance

Use the default native profile for a new installation. Try compact mode on a phone or wall display. The enhanced profile is useful when stacked bars or consistent chart colors matter. Installing a frontend resource can affect initial loading even when a particular dashboard does not use it.

## What the generator requests

- A full overview has one chart. Four temperature series at five-minute resolution correspond to 288 intervals each in 24 hours. Compact mode skips this chart. No card requests a full day of raw sensor history.
- ApexCharts requests averages for temperature, heat output and modulation every five minutes. Each energy chart requests changes every 15 minutes for the selected range. The 12 month preset uses monthly buckets. Shorter presets use daily buckets. Markers, data labels and chart animations are disabled. Native cards control their own refresh cadence.
- The automation list filters three states. Diagnostics scopes unavailable matches to the 64 resolved IDs. Neither list appears on the overview.
- The monthly and daily charts rely on Home Assistant statistics. Missing data can leave gaps. Neither the ESP polling rate nor Recorder retention changes.

## Local smoke test for v4.0.0

Test fixture with Home Assistant Core 2026.2.3, frontend 20260128.6, Chromium at 390 CSS pixels, 64 simulated entities and synthetic statistics. We checked light and dark layouts and switched a simulated fault on and off. ApexCharts 3.0.0 and Auto-Entities 1.16.1 were installed. The same browser session loaded the old and new dashboards with all three resources registered. All requests went to a local test instance. The optional analytics integration could not start in this isolated environment.

| Overview | Warm samples in ms | Median in ms |
| --- | --- | --- |
| v3.1 | 298, 364, 412 | 364 |
| v4 native | 537, 402, 506 | 506 |
| v4 enhanced | 428, 483, 398 | 428 |
| v4 compact, native | 316, 304, 437 | 316 |

These are rough smoke-test timings. After an initial pass, three rotations measured navigation to the first attached chart element (legacy SVG, native canvas or ApexCharts SVG), or the first tile in compact mode. The elements represent different stages of rendering. These figures cannot establish a speedup or predict iOS performance. The old view had no comparable full raw history in this fixture. Shared browser heap varied with garbage collection, so no memory ranking is inferred.

## Recheck on a real installation

1. Keep the existing dashboard and generate native, compact and enhanced profiles with the same IDs and bindings. Compare both themes with your usual network connection.
2. Open each view once, then rotate the order for at least five runs. Measure time to visible values and a complete chart separately. Inspect network transfer including WebSocket traffic. For a cold test, clear the frontend cache between runs.
3. Scroll the energy view, switch tabs, background the companion app and return. Check for duplicate graphs, stale status and layout overflow. Watch browser memory over several minutes and repeated navigation.
4. Check missing data using a test entity or fixture. Do not disconnect a working boiler or create an actual burner fault for this test.
