# Automations

Open **Controls** on the dashboard to import the blueprints in your dashboard language. Review each blueprint and create one automation per function and boiler. The [German](../src/home-assistant/generated/de) and [English](../src/home-assistant/generated/en) folders also contain the YAML files for manual import.

## Alerts

Select the Optolink connection, burner fault and frequent cycling sensors from the same boiler. Choose the notification language.

Alerts create local persistent notifications after three minutes of lost communication or when a connected boiler reports a fault or frequent cycling. Recovery dismisses the relevant notice. Startup and reconnect reconcile local notices. Optional actions run on new alert events and can use `{{ message }}`. Leave them empty for local notifications only. These automations depend on Home Assistant being online.

## Dashboard bindings

Replace the empty `bindings` block in the [dashboard generator](../README.md#home-assistant-dashboard) with your actual IDs. Omit unused keys and regenerate the dashboard. Bindings display the configured automations and helpers. Configure their behavior in the blueprints.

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

## Holiday setback

The holiday automation temporarily lowers the normal HC1 room target. It leaves the native holiday register, hot water, reduced target and weekly schedules unchanged. **Home Assistant must stay online to restore the previous target.**

1. Create two date and time helpers for departure and return. Set them to the same value until ready. Create a dedicated text helper with at least 64 characters, no initial value and an empty state.
2. For an adjustable target and early return, install the [German](../src/home-assistant/generated/de/holiday-helpers.yaml) or [English](../src/home-assistant/generated/en/holiday-helpers.yaml) helper package. With `homeassistant.packages: !include_dir_named packages`, save it under `/config/packages/vitodens_holiday.yaml`. Check the configuration and restart Home Assistant. Set the desired whole-degree target before connecting the helper. It may start at 12 °C.
3. Select the dates, text helper, climate entity, write switch and fixed target in the holiday blueprint. Add the optional target and dedicated return button if installed. The target helper overrides the fixed value. An unavailable or invalid helper blocks new departures.
4. Add the same IDs to the [dashboard bindings](#dashboard-bindings).

### Operating the planner

- Set a new future departure first, choose a lower temperature and set the return last. Check the countdown in the Controls view. A valid time range is the schedule. There is no separate activation step when the automation is enabled.
- Every minute the automation checks for a transition. It requires heating mode and a closed write switch. It opens shared write access briefly at each transition. It only lowers the normal target. Confirm the change at the controller.
- New trips store the previous target, actual setback target and planned return at departure. Leave the schedule alone during the trip. Use **Return now** and confirm to request an early return on the next eligible minute. A press before departure does not cancel a future trip. Change the departure for each new trip.
- A manual target change is preserved on return. Leave Home Assistant and the automation running for the whole trip. If the helper starts with `pending|`, check the physical target and lock. An interrupted or unconfirmed operation requires manual review. Restore the desired target and clear the helper after the trip.
- Test a short trip while home. Check the countdown, lower target, early return, original target and closed write switch. Then repeat with a different departure and allow the scheduled return. Do not rely on this automation for frost protection.
