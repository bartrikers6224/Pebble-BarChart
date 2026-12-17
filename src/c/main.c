#include <pebble.h>

#define SETTINGS_KEY 1
#define STILL_MINUTES_TO_SLEEP 5
#define STILL_DELTA_MG 180
#define SECONDS_INTERVAL_BALANCED 0
#define FLICK_LIVE_SECONDS 10
#define FACE_REF_PX 260
#define DATE_TOP_PAD_PX 18
#define DATE_TOP_PAD_MIN 12
#define DATE_DIGIT_GAP 4

typedef struct ClaySettings {
  GColor BackgroundColor;
  GColor TimeColor;
  GColor HoursColor;
  GColor MinutesColor;
  GColor SecondsColor;
  bool BatterySave;
  uint8_t SecondsInterval;
  bool ShowDigitalTime;
} ClaySettings;

static ClaySettings s_settings;
static Window *s_window;
static Layer *s_canvas;
static AppTimer *s_seconds_timer;
static bool s_sleeping;
static bool s_ticking;
static bool s_tap_subscribed;
static bool s_battery_subscribed;
static bool s_backlight_subscribed;
static bool s_backlight_on;
static time_t s_flick_until;
static uint8_t s_still_minutes;
static uint8_t s_second_shown;
static AccelData s_last_accel;
static bool s_have_accel;

static void prv_schedule_seconds_timer(void);
static void prv_enter_sleep(void);
static void prv_exit_sleep(void);
static void prv_apply_power_mode(void);
static void tick_handler(struct tm *tick_time, TimeUnits units_changed);
static int prv_tuple_int(const Tuple *tuple);

static bool prv_is_balanced(void) {
  return s_settings.SecondsInterval == SECONDS_INTERVAL_BALANCED;
}

static bool prv_balanced_live(void) {
  if (s_backlight_on) {
    return true;
  }
  return time(NULL) < s_flick_until;
}

static uint8_t prv_sanitize_interval(int value) {
  if (value == SECONDS_INTERVAL_BALANCED || value == 1 || value == 10 || value == 30) {
    return (uint8_t)value;
  }
  return 10;
}

static uint8_t prv_parse_interval_tuple(const Tuple *tuple) {
  if (!tuple) {
    return 10;
  }

  if (tuple->type == TUPLE_CSTRING) {
    if (tuple->length == 0) {
      return 10;
    }
    const uint8_t first = tuple->value->uint8;
    if (first == 'a' || first == 'A' || first == 'b' || first == 'B') {
      return SECONDS_INTERVAL_BALANCED;
    }
    if (first < '0' || first > '9') {
      return 10;
    }
  }

  return prv_sanitize_interval(prv_tuple_int(tuple));
}

static GColor prv_tuple_color(const Tuple *tuple) {
  return GColorFromHEX(prv_tuple_int(tuple) & 0xFFFFFF);
}

static int32_t prv_progress(int elapsed, int period) {
  if (elapsed <= 0 || period <= 0) {
    return 0;
  }
  if (elapsed >= period) {
    return period;
  }
  return elapsed;
}

static GColor prv_from_rgb2(int r, int g, int b) {
  if (r < 0) {
    r = 0;
  } else if (r > 3) {
    r = 3;
  }
  if (g < 0) {
    g = 0;
  } else if (g > 3) {
    g = 3;
  }
  if (b < 0) {
    b = 0;
  } else if (b > 3) {
    b = 3;
  }
  return GColorFromRGB(r * 85, g * 85, b * 85);
}

static GColor prv_shift(GColor c, int delta) {
  return prv_from_rgb2((int)c.r + delta, (int)c.g + delta, (int)c.b + delta);
}

static int prv_luma(GColor c) {
  return (int)c.r + (int)c.g + (int)c.b;
}

// Pick a readable text color on top of `behind` (lighter or darker tone).
static GColor prv_contrast_on(GColor behind) {
  if (prv_luma(behind) <= 4) {
    const GColor light = prv_shift(behind, 2);
    return prv_luma(light) <= 4 ? GColorWhite : light;
  }
  const GColor dark = prv_shift(behind, -2);
  return prv_luma(dark) >= 5 ? GColorBlack : dark;
}

static int prv_fill_height(int track_h, int elapsed, int period) {
  if (track_h <= 0 || period <= 0) {
    return 0;
  }
  const int32_t progress = prv_progress(elapsed, period);
  int fill_h = (int)((int64_t)track_h * progress / period);
  if (progress > 0 && fill_h < 1) {
    fill_h = 1;
  }
  if (fill_h > track_h) {
    fill_h = track_h;
  }
  return fill_h;
}

static int prv_isqrt(int n) {
  if (n <= 0) {
    return 0;
  }
  int x = n;
  int y = (x + 1) / 2;
  while (y < x) {
    x = y;
    y = (x + n / x) / 2;
  }
  return x;
}

// Vertical half-chord of the round face at horizontal position x.
static int prv_circle_half_chord(int cx, int radius, int x) {
  int dx = x - cx;
  if (dx < 0) {
    dx = -dx;
  }
  if (dx >= radius) {
    return 0;
  }
  return prv_isqrt(radius * radius - dx * dx);
}

static uint8_t prv_seconds_step(void) {
  if (prv_is_balanced()) {
    return prv_balanced_live() ? 1 : 10;
  }
  const uint8_t step = s_settings.SecondsInterval;
  if (step == 1 || step == 10 || step == 30) {
    return step;
  }
  return 10;
}

// Quantize seconds for the current update interval. When leaving 1s (Balanced
// live) for a coarser step, keep the last shown second instead of snapping
// backward (e.g. 32 stays 32 until the next 10s boundary at 40).
static int prv_display_second(int sec) {
  const int step = prv_seconds_step();
  if (step <= 1) {
    s_second_shown = (uint8_t)sec;
    return sec;
  }

  const int floored = (sec / step) * step;
  if (s_second_shown > floored && s_second_shown <= sec) {
    return s_second_shown;
  }

  s_second_shown = (uint8_t)floored;
  return floored;
}

static void prv_default_settings(void) {
  s_settings.BackgroundColor = GColorBlack;
  s_settings.TimeColor = GColorWhite;
  s_settings.HoursColor = GColorPictonBlue;
  s_settings.MinutesColor = GColorPictonBlue;
  s_settings.SecondsColor = prv_shift(GColorPictonBlue, 1);
  s_settings.BatterySave = false;
  s_settings.SecondsInterval = 10;
  s_settings.ShowDigitalTime = true;
}

static void prv_save_settings(void) {
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
}

static void prv_load_settings(void) {
  prv_default_settings();
  const int n = persist_read_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  if (n >= 0 && n < (int)sizeof(s_settings)) {
    s_settings.ShowDigitalTime = true;
  }
  // HoursColor from Clay is the primary color. Minutes use it as-is;
  // hours are darker and seconds are lighter.
  s_settings.MinutesColor = s_settings.HoursColor;
  s_settings.SecondsColor = prv_shift(s_settings.HoursColor, 1);
  s_settings.SecondsInterval = prv_sanitize_interval(s_settings.SecondsInterval);
}

static int prv_tuple_int(const Tuple *tuple) {
  if (!tuple) {
    return 0;
  }
  if (tuple->type == TUPLE_CSTRING) {
    int value = 0;
    for (const char *p = tuple->value->cstring; *p >= '0' && *p <= '9'; p++) {
      value = value * 10 + (*p - '0');
    }
    return value;
  }
  switch (tuple->length) {
    case 1:
      return (int)tuple->value->int8;
    case 2:
      return (int)tuple->value->int16;
    default:
      return (int)tuple->value->int32;
  }
}

static void prv_format_hour(struct tm *tick_time, char *buffer, size_t length) {
  if (clock_is_24h_style()) {
    strftime(buffer, length, "%H", tick_time);
    return;
  }

  strftime(buffer, length, "%I", tick_time);
  if (buffer[0] == '0') {
    memmove(buffer, buffer + 1, strlen(buffer));
  }
}

static void prv_format_two_digits(int value, char *buffer, size_t length) {
  if (length < 3) {
    if (length > 0) {
      buffer[0] = '\0';
    }
    return;
  }
  if (value < 0) {
    value = 0;
  }
  if (value > 99) {
    value = 99;
  }
  buffer[0] = (char)('0' + (value / 10));
  buffer[1] = (char)('0' + (value % 10));
  buffer[2] = '\0';
}

static void prv_format_date(struct tm *tick_time, char *buffer, size_t length) {
  strftime(buffer, length, "%a %d", tick_time);
  for (char *p = buffer; *p; p++) {
    if (*p >= 'a' && *p <= 'z') {
      *p = (char)(*p - ('a' - 'A'));
    }
  }
}

static void prv_fill_bar(GContext *ctx, GRect track, int elapsed, int period, GColor color,
                         int face_bottom) {
  if (track.size.w <= 0 || track.size.h <= 0 || period <= 0) {
    return;
  }

  // Progress grows up from the track bottom (same scale as before). Always
  // continue the fill down to the face edge so even 0 stays visible as a base.
  const int fill_h = prv_fill_height(track.size.h, elapsed, period);
  const int track_bottom = track.origin.y + track.size.h;
  const int fill_top = track_bottom - fill_h;
  const int drawn_h = face_bottom - fill_top;
  if (drawn_h <= 0) {
    return;
  }

  const GRect fill = GRect(track.origin.x, fill_top, track.size.w, drawn_h);
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, fill, 0, GCornerNone);
}

static GColor prv_digit_color(GRect track, int fill_h, GColor bar_color, GColor background,
                              GRect text_rect) {
  const int fill_top = track.origin.y + track.size.h - fill_h;
  // If the digit box sits mostly on the filled bar, contrast against the bar;
  // otherwise contrast against the background so short bars stay readable.
  if (fill_h > 0 && text_rect.origin.y + text_rect.size.h / 2 >= fill_top) {
    return prv_contrast_on(bar_color);
  }
  return prv_contrast_on(background);
}

static GRect prv_digit_rect(GRect track, int fill_h, int digit_h, int min_y) {
  int y;
  if (fill_h >= digit_h + 6) {
    // Sit just inside the top of the filled bar.
    y = track.origin.y + track.size.h - fill_h + 4;
  } else {
    // Empty/short bar: park under the date so the digit stays readable.
    y = min_y;
  }
  if (y < min_y) {
    y = min_y;
  }
  if (y + digit_h > track.origin.y + track.size.h) {
    y = track.origin.y + track.size.h - digit_h;
  }
  return GRect(track.origin.x, y, track.size.w, digit_h);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  const GRect full = layer_get_bounds(layer);
  const GRect bounds = layer_get_unobstructed_bounds(layer);

  if (s_sleeping) {
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, full, 0, GCornerNone);
    return;
  }

  graphics_context_set_fill_color(ctx, s_settings.BackgroundColor);
  graphics_fill_rect(ctx, full, 0, GCornerNone);
  graphics_context_set_antialiased(ctx, true);

  const int side = bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h;

  time_t now = time(NULL);
  struct tm *tick_time = localtime(&now);

  const int minute = tick_time->tm_min;
  const int second_q = prv_display_second(tick_time->tm_sec);
  // 24h face: full bar at midnight. 12h face: full bar at noon/midnight (12-hour cycle).
  const int hour_period = clock_is_24h_style() ? 24 * 60 : 12 * 60;
  const int hour_in_period = clock_is_24h_style() ? tick_time->tm_hour : (tick_time->tm_hour % 12);
  const int hour_elapsed = hour_in_period * 60 + minute;
  const int minute_elapsed = minute * 60 + second_q;
  const int second_elapsed = second_q;

  const GColor primary = s_settings.HoursColor;
  const GColor hour_color = prv_shift(primary, -1);
  const GColor minute_color = primary;
  const GColor second_color = prv_shift(primary, 1);

  // Full-width bars with no gaps between columns.
  const int bars_left = bounds.origin.x;
  const int bars_width = bounds.size.w;
  if (bounds.size.h <= 0 || bars_width <= 0) {
    return;
  }

  const int bar_w = bars_width / 3;
  if (bar_w <= 0) {
    return;
  }

  int date_pad = side * DATE_TOP_PAD_PX / FACE_REF_PX;
  if (date_pad < DATE_TOP_PAD_MIN) {
    date_pad = DATE_TOP_PAD_MIN;
  }

  static char hour_buffer[4];
  static char minute_buffer[4];
  static char second_buffer[4];
  static char date_buffer[16];
  const GFont digit_font = fonts_get_system_font(FONT_KEY_LECO_36_BOLD_NUMBERS);
  const GFont date_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  int date_bottom = bounds.origin.y;
  int date_h = 0;
  if (s_settings.ShowDigitalTime) {
    prv_format_date(tick_time, date_buffer, sizeof(date_buffer));
    const GRect date_measure = GRect(0, 0, bars_width, bounds.size.h);
    const GSize date_size = graphics_text_layout_get_content_size(
        date_buffer, date_font, date_measure, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
    date_h = date_size.h;
    date_bottom = bounds.origin.y + date_pad + date_h + DATE_DIGIT_GAP;
  }

  // Give any leftover pixels from width/3 to the seconds column so the trio is flush.
  const int second_w = bars_width - bar_w * 2;

  // Progress track stays inside the round face (side columns have a shorter
  // chord than the square bounds). Fills still paint through to the face
  // bottom so 0 stays visible as a base under the old zero line.
  const GPoint center = grect_center_point(&bounds);
  const int radius = side / 2;
  const int left_x = bars_left + bar_w / 2;
  const int right_x = bars_left + bar_w * 2 + second_w / 2;
  int half = prv_circle_half_chord(center.x, radius, left_x);
  const int right_half = prv_circle_half_chord(center.x, radius, right_x);
  if (right_half < half) {
    half = right_half;
  }
  if (half > 2) {
    half -= 1;  // keep a 1px margin inside the round clip at the top
  }
  const int bars_top = center.y - half;
  const int bars_height = half * 2;
  const int face_bottom = bounds.origin.y + bounds.size.h;
  if (bars_height <= 0) {
    return;
  }

  const GRect hour_track = GRect(bars_left, bars_top, bar_w, bars_height);
  const GRect minute_track = GRect(bars_left + bar_w, bars_top, bar_w, bars_height);
  const GRect second_track = GRect(bars_left + bar_w * 2, bars_top, second_w, bars_height);

  prv_fill_bar(ctx, hour_track, hour_elapsed, hour_period, hour_color, face_bottom);
  prv_fill_bar(ctx, minute_track, minute_elapsed, 60 * 60, minute_color, face_bottom);
  prv_fill_bar(ctx, second_track, second_elapsed, 60, second_color, face_bottom);

  if (!s_settings.ShowDigitalTime) {
    return;
  }

  prv_format_hour(tick_time, hour_buffer, sizeof(hour_buffer));
  prv_format_two_digits(minute, minute_buffer, sizeof(minute_buffer));
  prv_format_two_digits(second_q, second_buffer, sizeof(second_buffer));

  const GRect date_rect = GRect(bars_left, bounds.origin.y + date_pad, bars_width, date_h);
  graphics_context_set_text_color(ctx, prv_contrast_on(s_settings.BackgroundColor));
  graphics_draw_text(ctx, date_buffer, date_font, date_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  const GSize digit_size = graphics_text_layout_get_content_size(
      "00", digit_font, hour_track, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
  const int digit_h = digit_size.h > 0 ? digit_size.h : 36;

  const int hour_fill = prv_fill_height(hour_track.size.h, hour_elapsed, hour_period);
  const int minute_fill = prv_fill_height(minute_track.size.h, minute_elapsed, 60 * 60);
  const int second_fill = prv_fill_height(second_track.size.h, second_elapsed, 60);

  // Place each digit on its bar: just inside the top of the fill when tall enough,
  // otherwise park it under the date so short/empty bars stay readable.
  const GRect hour_digit = prv_digit_rect(hour_track, hour_fill, digit_h, date_bottom);
  const GRect minute_digit = prv_digit_rect(minute_track, minute_fill, digit_h, date_bottom);
  const GRect second_digit = prv_digit_rect(second_track, second_fill, digit_h, date_bottom);

  graphics_context_set_text_color(
      ctx, prv_digit_color(hour_track, hour_fill, hour_color, s_settings.BackgroundColor, hour_digit));
  graphics_draw_text(ctx, hour_buffer, digit_font, hour_digit,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_context_set_text_color(
      ctx, prv_digit_color(minute_track, minute_fill, minute_color, s_settings.BackgroundColor, minute_digit));
  graphics_draw_text(ctx, minute_buffer, digit_font, minute_digit,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_context_set_text_color(
      ctx, prv_digit_color(second_track, second_fill, second_color, s_settings.BackgroundColor, second_digit));
  graphics_draw_text(ctx, second_buffer, digit_font, second_digit,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void prv_mark_dirty(void) {
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void prv_cancel_seconds_timer(void) {
  if (s_seconds_timer) {
    app_timer_cancel(s_seconds_timer);
    s_seconds_timer = NULL;
  }
}

static void prv_set_ticking(bool on) {
  if (on && !s_ticking) {
    tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
    s_ticking = true;
  } else if (!on && s_ticking) {
    tick_timer_service_unsubscribe();
    s_ticking = false;
  }
}

static bool prv_is_plugged(void) {
  return battery_state_service_peek().is_plugged;
}

static int prv_abs_i(int value) {
  return value < 0 ? -value : value;
}

static bool prv_accel_still(const AccelData *now, const AccelData *prev) {
  return prv_abs_i(now->x - prev->x) < STILL_DELTA_MG &&
         prv_abs_i(now->y - prev->y) < STILL_DELTA_MG &&
         prv_abs_i(now->z - prev->z) < STILL_DELTA_MG;
}

static void prv_enter_sleep(void) {
  if (s_sleeping) {
    return;
  }
  s_sleeping = true;
  prv_cancel_seconds_timer();
  prv_set_ticking(false);
  if (s_window) {
    window_set_background_color(s_window, GColorBlack);
  }
  prv_mark_dirty();
}

static void prv_exit_sleep(void) {
  s_sleeping = false;
  s_still_minutes = 0;
  s_have_accel = false;
  if (s_window) {
    window_set_background_color(s_window, s_settings.BackgroundColor);
  }
  prv_set_ticking(true);
  prv_schedule_seconds_timer();
  prv_mark_dirty();
}

static void prv_check_idle(void) {
  if (!s_settings.BatterySave || s_sleeping) {
    return;
  }

  if (prv_is_plugged()) {
    prv_enter_sleep();
    return;
  }

  AccelData data;
  if (accel_service_peek(&data) != 0 || data.did_vibrate) {
    return;
  }

  if (s_have_accel && prv_accel_still(&data, &s_last_accel)) {
    if (s_still_minutes < 255) {
      s_still_minutes++;
    }
    if (s_still_minutes >= STILL_MINUTES_TO_SLEEP) {
      prv_enter_sleep();
      return;
    }
  } else {
    s_still_minutes = 0;
  }

  s_last_accel = data;
  s_have_accel = true;
}

static void prv_seconds_timer_callback(void *context);

static void prv_schedule_seconds_timer(void) {
  prv_cancel_seconds_timer();
  if (s_sleeping) {
    return;
  }

  const int step = prv_seconds_step();
  time_t now = 0;
  uint16_t ms = 0;
  time_ms(&now, &ms);
  struct tm *tick_time = localtime(&now);
  int remainder = tick_time->tm_sec % step;
  int wait_sec = step - remainder;
  if (wait_sec <= 0) {
    wait_sec = step;
  }

  uint32_t wait_ms = (uint32_t)wait_sec * 1000;
  if (wait_ms > ms) {
    wait_ms -= ms;
  }
  if (wait_ms == 0) {
    wait_ms = 1;
  }

  s_seconds_timer = app_timer_register(wait_ms, prv_seconds_timer_callback, NULL);
}

static void prv_seconds_timer_callback(void *context) {
  (void)context;
  s_seconds_timer = NULL;
  if (s_sleeping) {
    return;
  }
  prv_mark_dirty();
  prv_schedule_seconds_timer();
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  (void)tick_time;
  (void)units_changed;
  prv_mark_dirty();
  prv_check_idle();
  if (!s_sleeping) {
    prv_schedule_seconds_timer();
  }
}

static void prv_note_flick(void) {
  s_flick_until = time(NULL) + FLICK_LIVE_SECONDS;
}

static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
  (void)axis;
  (void)direction;
  s_still_minutes = 0;
  s_have_accel = false;

  if (prv_is_balanced()) {
    prv_note_flick();
  }

  if (s_settings.BatterySave && s_sleeping && !prv_is_plugged()) {
    prv_exit_sleep();
    return;
  }

  if (prv_is_balanced() && !s_sleeping) {
    prv_schedule_seconds_timer();
    prv_mark_dirty();
  }
}

static void prv_backlight_handler(bool on) {
  s_backlight_on = on;
  if (!prv_is_balanced() || s_sleeping) {
    return;
  }
  prv_schedule_seconds_timer();
  prv_mark_dirty();
}

static void prv_battery_handler(BatteryChargeState charge) {
  if (!s_settings.BatterySave) {
    return;
  }
  if (charge.is_plugged) {
    prv_enter_sleep();
  } else if (s_sleeping) {
    prv_exit_sleep();
  }
}

static void prv_sync_event_services(void) {
  const bool need_tap = s_settings.BatterySave || prv_is_balanced();
  const bool need_battery = s_settings.BatterySave;
  const bool need_backlight = prv_is_balanced();

  if (need_tap && !s_tap_subscribed) {
    accel_tap_service_subscribe(prv_tap_handler);
    s_tap_subscribed = true;
  } else if (!need_tap && s_tap_subscribed) {
    accel_tap_service_unsubscribe();
    s_tap_subscribed = false;
  }

  if (need_battery && !s_battery_subscribed) {
    battery_state_service_subscribe(prv_battery_handler);
    s_battery_subscribed = true;
  } else if (!need_battery && s_battery_subscribed) {
    battery_state_service_unsubscribe();
    s_battery_subscribed = false;
  }

  if (need_backlight && !s_backlight_subscribed) {
    backlight_service_subscribe(prv_backlight_handler);
    s_backlight_subscribed = true;
    s_backlight_on = light_is_on();
  } else if (!need_backlight && s_backlight_subscribed) {
    backlight_service_unsubscribe();
    s_backlight_subscribed = false;
    s_backlight_on = false;
    s_flick_until = 0;
  }
}

static void prv_apply_power_mode(void) {
  prv_sync_event_services();

  if (!s_settings.BatterySave) {
    s_still_minutes = 0;
    s_have_accel = false;
  }

  if (s_settings.BatterySave) {
    if (prv_is_plugged()) {
      prv_enter_sleep();
      return;
    }
    if (s_sleeping) {
      return;
    }
  } else if (s_sleeping) {
    prv_exit_sleep();
    return;
  }

  prv_set_ticking(true);
  prv_schedule_seconds_timer();
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  (void)context;
  bool changed = false;

  Tuple *bg = dict_find(iter, MESSAGE_KEY_BackgroundColor);
  if (bg) {
    s_settings.BackgroundColor = prv_tuple_color(bg);
    changed = true;
  }
  Tuple *time_color = dict_find(iter, MESSAGE_KEY_TimeColor);
  if (time_color) {
    s_settings.TimeColor = prv_tuple_color(time_color);
    changed = true;
  }
  Tuple *hours = dict_find(iter, MESSAGE_KEY_HoursColor);
  if (hours) {
    s_settings.HoursColor = prv_tuple_color(hours);
    s_settings.MinutesColor = s_settings.HoursColor;
    s_settings.SecondsColor = prv_shift(s_settings.HoursColor, 1);
    changed = true;
  }
  Tuple *interval = dict_find(iter, MESSAGE_KEY_SecondsInterval);
  if (interval) {
    s_settings.SecondsInterval = prv_parse_interval_tuple(interval);
    changed = true;
  }
  Tuple *battery_save = dict_find(iter, MESSAGE_KEY_BatterySave);
  if (battery_save) {
    s_settings.BatterySave = prv_tuple_int(battery_save) != 0;
    changed = true;
  }
  Tuple *show_digital = dict_find(iter, MESSAGE_KEY_ShowDigitalTime);
  if (show_digital) {
    s_settings.ShowDigitalTime = prv_tuple_int(show_digital) != 0;
    changed = true;
  }

  if (changed) {
    prv_save_settings();
    if (s_window) {
      window_set_background_color(s_window, s_settings.BackgroundColor);
    }
    prv_apply_power_mode();
    prv_mark_dirty();
  }
}

static void prv_unobstructed_change(AnimationProgress progress, void *context) {
  (void)progress;
  (void)context;
  prv_mark_dirty();
}

static void prv_unobstructed_did_change(void *context) {
  (void)context;
  prv_mark_dirty();
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  window_set_background_color(window, s_settings.BackgroundColor);

  s_canvas = layer_create(bounds);
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);

  UnobstructedAreaHandlers handlers = {
    .change = prv_unobstructed_change,
    .did_change = prv_unobstructed_did_change
  };
  unobstructed_area_service_subscribe(handlers, NULL);
}

static void window_unload(Window *window) {
  (void)window;
  unobstructed_area_service_unsubscribe();
  layer_destroy(s_canvas);
  s_canvas = NULL;
}

static void init(void) {
  prv_load_settings();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload
  });
  window_stack_push(s_window, true);

  app_message_register_inbox_received(prv_inbox_received);
  app_message_open(256, 256);

  prv_apply_power_mode();
}

static void deinit(void) {
  prv_cancel_seconds_timer();
  prv_set_ticking(false);
  if (s_tap_subscribed) {
    accel_tap_service_unsubscribe();
    s_tap_subscribed = false;
  }
  if (s_battery_subscribed) {
    battery_state_service_unsubscribe();
    s_battery_subscribed = false;
  }
  if (s_backlight_subscribed) {
    backlight_service_unsubscribe();
    s_backlight_subscribed = false;
  }
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
