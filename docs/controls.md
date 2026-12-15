# Controls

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
