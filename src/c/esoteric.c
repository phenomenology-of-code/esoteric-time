#include <pebble.h>

#define FORMAT_SINCE_MIDNIGHT 0
#define FORMAT_TO_MIDNIGHT  1
#define FORMAT_DECIMAL      2
#define FORMAT_SI           3
#define FORMAT_COUNT        4

#define KEY_FORMAT 0

// Refresh interval: random 30-60 s to save battery.
#define REFRESH_MIN_MS 30000
#define REFRESH_MAX_MS 60000

#define BAR_MARGIN_X 20
#define BAR_HEIGHT   6
#define BAR_Y        196

static Window *s_window;
static TextLayer *s_label_layer;
static TextLayer *s_value_layer;
static TextLayer *s_unit_layer;
static Layer *s_bar_layer;
static AppTimer *s_refresh_timer;

static int s_format = FORMAT_SINCE_MIDNIGHT;
static int s_sec_day = 0;
// TextLayer keeps the pointer it is given, so the buffer must outlive this call.
static char s_value_buffer[16];

static GColor prv_format_color(int format) {
  switch (format) {
    case FORMAT_SINCE_MIDNIGHT: return GColorCyan;
    case FORMAT_TO_MIDNIGHT:    return GColorOrange;
    case FORMAT_DECIMAL:        return GColorGreen;
    case FORMAT_SI:             return GColorPurple;
    default:                    return GColorWhite;
  }
}

static const char *prv_format_label(int format) {
  switch (format) {
    case FORMAT_SINCE_MIDNIGHT: return "SINCE MIDNIGHT";
    case FORMAT_TO_MIDNIGHT:    return "TO MIDNIGHT";
    case FORMAT_DECIMAL:        return "DECIMAL TIME";
    case FORMAT_SI:             return "SI TIME";
    default:                    return "";
  }
}

static uint32_t prv_refresh_delay(void) {
  return REFRESH_MIN_MS + (rand() % (REFRESH_MAX_MS - REFRESH_MIN_MS + 1));
}

static void prv_bar_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  GColor accent = prv_format_color(s_format);

  graphics_context_set_fill_color(ctx, GColorDarkGray);
  graphics_fill_rect(ctx, bounds, 3, GCornersAll);

  int fill_w = (bounds.size.w * s_sec_day) / 86400;
  if (fill_w > 0) {
    graphics_context_set_fill_color(ctx, accent);
    graphics_fill_rect(ctx, GRect(0, 0, fill_w, bounds.size.h), 3, GCornersAll);
  }
}

static void prv_update_display(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  if (!t) return;

  s_sec_day = t->tm_hour * 3600 + t->tm_min * 60 + t->tm_sec;
  if (s_sec_day < 0) s_sec_day = 0;
  if (s_sec_day > 86399) s_sec_day = 86399;

  char *value = s_value_buffer;
  const char *unit = "";

  switch (s_format) {
    case FORMAT_SINCE_MIDNIGHT:
      snprintf(value, sizeof(s_value_buffer), "%d", s_sec_day);
      unit = "s";
      break;

    case FORMAT_TO_MIDNIGHT:
      snprintf(value, sizeof(s_value_buffer), "%d", 86400 - s_sec_day);
      unit = "s";
      break;

    case FORMAT_DECIMAL: {
      // French decimal time: 10 decimal hours x 100 minutes x 100 seconds per day.
      int p = (s_sec_day * 100000) / 86400;
      int h = p / 10000;
      int m = (p / 100) % 100;
      int s = p % 100;
      snprintf(value, sizeof(s_value_buffer), "%d:%02d:%02d", h, m, s);
      unit = "";
      break;
    }

    case FORMAT_SI: {
      // Seconds elapsed since local midnight on Jan 1, auto-scaled.
      long e = (long)t->tm_yday * 86400L + s_sec_day;
      if (e < 1000L) {
        snprintf(value, sizeof(s_value_buffer), "%ld", e);
        unit = "s";
      } else if (e < 1000000L) {
        snprintf(value, sizeof(s_value_buffer), "%ld.%03ld", e / 1000L, e % 1000L);
        unit = "ks";
      } else {
        snprintf(value, sizeof(s_value_buffer), "%ld.%03ld", e / 1000000L, (e % 1000000L) / 1000L);
        unit = "Ms";
      }
      break;
    }

    default:
      snprintf(value, sizeof(s_value_buffer), "--");
      break;
  }

  GColor accent = prv_format_color(s_format);

  text_layer_set_text(s_label_layer, prv_format_label(s_format));
  text_layer_set_text_color(s_label_layer, accent);
  text_layer_set_text(s_value_layer, value);
  text_layer_set_text(s_unit_layer, unit);

  layer_mark_dirty(s_bar_layer);
}

static void prv_save_format(int format) {
  persist_write_int(KEY_FORMAT, format);
}

static void prv_inbox_received_callback(DictionaryIterator *iterator, void *context) {
  Tuple *format_tuple = dict_find(iterator, MESSAGE_KEY_FORMAT);
  if (format_tuple) {
    int fresh = (int)format_tuple->value->int32;
    if (fresh >= 0 && fresh < FORMAT_COUNT) {
      s_format = fresh;
      prv_save_format(s_format);
      prv_update_display();
      APP_LOG(APP_LOG_LEVEL_INFO, "format set to %d", s_format);
    }
  }
}

static void prv_refresh_cb(void *context) {
  s_refresh_timer = NULL;
  prv_update_display();
  APP_LOG(APP_LOG_LEVEL_INFO, "refresh timer fired: sec_day=%d", s_sec_day);
  s_refresh_timer = app_timer_register(prv_refresh_delay(), prv_refresh_cb, NULL);
}

static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
  // Immediate refresh; restart the random interval from now.
  if (s_refresh_timer) {
    app_timer_cancel(s_refresh_timer);
    s_refresh_timer = NULL;
  }
  prv_update_display();
  APP_LOG(APP_LOG_LEVEL_INFO, "tap refresh fired: sec_day=%d", s_sec_day);
  s_refresh_timer = app_timer_register(prv_refresh_delay(), prv_refresh_cb, NULL);
}

static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  int w = bounds.size.w;

  window_set_background_color(window, GColorBlack);

  s_label_layer = text_layer_create(GRect(8, 18, w - 16, 20));
  text_layer_set_background_color(s_label_layer, GColorClear);
  text_layer_set_text_color(s_label_layer, prv_format_color(s_format));
  text_layer_set_font(s_label_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_alignment(s_label_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_label_layer));

  s_value_layer = text_layer_create(GRect(0, 72, w, 56));
  text_layer_set_background_color(s_value_layer, GColorClear);
  text_layer_set_text_color(s_value_layer, GColorWhite);
  text_layer_set_font(s_value_layer, fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS));
  text_layer_set_text_alignment(s_value_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_value_layer));

  s_unit_layer = text_layer_create(GRect(8, 132, w - 16, 20));
  text_layer_set_background_color(s_unit_layer, GColorClear);
  text_layer_set_text_color(s_unit_layer, GColorLightGray);
  text_layer_set_font(s_unit_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_text_alignment(s_unit_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_unit_layer));

  s_bar_layer = layer_create(GRect(BAR_MARGIN_X, BAR_Y, w - 2 * BAR_MARGIN_X, BAR_HEIGHT));
  layer_set_update_proc(s_bar_layer, prv_bar_update_proc);
  layer_add_child(window_layer, s_bar_layer);

  prv_update_display();
  APP_LOG(APP_LOG_LEVEL_INFO, "window loaded: sec_day=%d", s_sec_day);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_bar_layer);
  text_layer_destroy(s_unit_layer);
  text_layer_destroy(s_value_layer);
  text_layer_destroy(s_label_layer);
}

static void prv_init(void) {
  srand(time(NULL));

  int saved = persist_exists(KEY_FORMAT) ? persist_read_int(KEY_FORMAT) : FORMAT_SINCE_MIDNIGHT;
  if (saved < 0 || saved >= FORMAT_COUNT) saved = FORMAT_SINCE_MIDNIGHT;
  s_format = saved;

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);

  app_message_register_inbox_received(prv_inbox_received_callback);
  app_message_open(64, 64);

  accel_tap_service_subscribe(prv_tap_handler);
  s_refresh_timer = app_timer_register(prv_refresh_delay(), prv_refresh_cb, NULL);
}

static void prv_deinit(void) {
  if (s_refresh_timer) {
    app_timer_cancel(s_refresh_timer);
    s_refresh_timer = NULL;
  }
  accel_tap_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
