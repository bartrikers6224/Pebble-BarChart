---
alwaysApply: true
---

## Project Overview

BarChart is a Pebble Round 2 (gabbro) watchface: three vertical bars for hours, minutes, and seconds (left to right) spanning the full face height. Optional digital mode puts the date at the top and draws each time unit on its own bar in a contrasting lighter/darker tone. The Clay primary color fills the minutes bar; hours use a darker tone and seconds a lighter tone of that color. Hours fill over 12h or 24h to match the watch time style. Seconds update on an AppTimer at 1s, 10s, 30s, or Balanced (1s while the backlight is on or for 10s after a flick, otherwise 10s). Optional idle sleep stops updates while charging or after ~5 minutes still.

## Supported Platforms

- gabbro (Pebble Round 2, 260x260 round color)

## Commands

```
pebble build
pebble install --emulator gabbro
pebble screenshot --scale 6 --no-open screenshot_gabbro.png
```

Headless environments need `--vnc` on every emulator command:

```
pebble install --emulator gabbro --vnc
pebble screenshot --vnc --emulator gabbro --scale 6 --no-open screenshot_gabbro.png
```

Clay settings: `pebble emu-app-config --emulator gabbro`

## Project Structure

```
src/c/main.c          Watchface drawing, AppTimer seconds, idle sleep, Clay persistence
src/pkjs/index.js     Clay bootstrap
src/pkjs/config.js    Color pickers, digital time toggle, seconds interval (including Balanced), sleep-when-idle toggle
screenshots/gabbro_*.png  260x260 appstore shots: Midnight, Dusk, Paper
screenshots/time_*.png    Scale-6 shots at different times of day
```
