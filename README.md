# BarChart

A watchface for Pebble Round 2. Three vertical bars show hours, minutes, and seconds. Digital time is drawn above the bars unless you turn it off.

<img src="screenshots/screenshot_gabbro.png" width="260" alt="BarChart on Pebble Round 2">

Bars span the full face height and fill from the bottom as each unit advances. When digital time is on, the date sits at the top and the hour, minute, and second digits each sit on their own bar in a contrasting lighter or darker tone.

- **Hours** (left) — darker tone of the primary color; full at the end of a 12-hour cycle (or 24-hour if the watch uses 24h time)
- **Minutes** (center) — the primary color; full at 60 minutes
- **Seconds** (right) — lighter tone of the primary color; full at 60 seconds

Tap the gear next to BarChart in the Pebble app to change colors, hide digital time, how often the seconds bar updates, and whether the face sleeps when idle.

## Install

Download [barchart.pbw](barchart.pbw), send it to your phone, and open it with the Pebble app while the watch is connected.

- **iPhone:** Files, Mail, or AirDrop → tap the file → open in **Pebble**. If it saves as a `.zip`, rename it to `.pbw` first.
- **Android:** Downloads → tap the file → open with **Pebble**. If Pebble is not listed, install [Sideload Helper](https://help.rebble.io/sideloading/) first.

Then start BarChart from **Apps → Watchfaces**.

## Settings

**Show digital time** — on by default. Off hides the digital clock and date so only the three bars remain.

<img src="screenshots/time_4-30_no_digital.png" width="260" alt="BarChart with digital time hidden">

**Update every** — 1 second, 10 seconds, 30 seconds, or Balanced. Balanced uses a 1-second update when the backlight is on, and for a few seconds after you flick your wrist to look, then updates every 10 seconds to save battery.

**Sleep when idle** — blacks the screen while charging, or after about five minutes with no motion, so a frozen time is not mistaken for the current time. Unplugging wakes it. Shake or tap to wake after idle sleep.

## Looks

| Midnight | Dusk | Paper |
| --- | --- | --- |
| ![Midnight](screenshots/scheme_midnight.png) | ![Dusk](screenshots/scheme_dusk.png) | ![Paper](screenshots/scheme_paper.png) |

## Times

| 12:00 | 12:15 | 3:00 | 6:15 |
| --- | --- | --- | --- |
| ![12:00](screenshots/time_12-00.png) | ![12:15](screenshots/time_12-15.png) | ![3:00](screenshots/time_3-00-15.png) | ![6:15](screenshots/time_6-00-15.png) |

| 6:45 | 4:30 | 9:00 | 11:45 |
| --- | --- | --- | --- |
| ![6:45](screenshots/time_6-00-45.png) | ![4:30](screenshots/time_4-30.png) | ![9:00](screenshots/time_9-00.png) | ![11:45](screenshots/time_11-45.png) |
