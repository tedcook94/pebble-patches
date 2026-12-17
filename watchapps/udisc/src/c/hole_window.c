#include "hole_window.h"

#include <pebble.h>

#include "comm.h"
#include "menus.h"
#include "round.h"

#define LONG_PRESS_MS 500
#define TOAST_MS 1000
// Ignore the phone's hole for a moment after navigating on the watch, so an older snapshot
// doesn't jump back before the phone has caught up.
#define LOCAL_NAVIGATION_HOLD_SECONDS 3

// Pebble Time 2 and Round 2 get larger fonts and rows.
#if PBL_DISPLAY_WIDTH >= 200
#define LARGE_SCREEN 1
#define IF_LARGE(large, small) (large)
#else
#define IF_LARGE(large, small) (small)
#endif

#define HIGHLIGHT_COLOR PBL_IF_COLOR_ELSE(GColorOrange, GColorBlack)

static Window *s_window;
static Layer *s_canvas;

static GFont s_font_title;
static GFont s_font_info;
static GFont s_font_row;
static GFont s_font_small;
static GFont s_font_big;
static GFont s_font_score;  // Hole score in rectangular rows.
static GFont s_font_toast;

static int s_hole;
static int s_cursor;  // Index into s_order.
static int s_scroll;  // First visible row on rectangular screens.
static uint8_t s_order[MAX_PLAYERS];
static bool s_showing_round;
// Shown after the last player on the last hole, like UDisc's Wear OS app.
static bool s_round_finished;
static time_t s_last_local_navigation;

static char s_toast[32];
static AppTimer *s_toast_timer;
static AppTimer *s_advance_timer;

static int current_player(void) {
  return s_order[s_cursor];
}

static void format_score(int player, int hole, char *buffer, size_t size) {
  uint8_t score = g_round.score[player][hole];
  if (score == SCORE_NONE) {
    snprintf(buffer, size, "-");
  } else {
    snprintf(buffer, size, "%d", score);
  }
}

// Empty until the player has a score, or when UDisc hides overall scores.
static void format_relative(int player, char *buffer, size_t size) {
  buffer[0] = '\0';
  if ((g_round.flags & FLAG_HIDE_OVERALL_SCORE) || round_holes_played(player) == 0) return;
  round_format_relative(round_relative_score(player), buffer, size);
}

static void draw_text(GContext *ctx, const char *text, GFont font, GRect rect, GTextAlignment align) {
  graphics_draw_text(ctx, text, font, rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

// region Drawing

static void draw_message(GContext *ctx, GRect bounds, const char *text) {
  GRect rect = grect_inset(bounds, GEdgeInsets(bounds.size.h / 3, 12, 0, 12));
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, text, s_font_row, rect, GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void draw_status(GContext *ctx, GRect bounds) {
  draw_message(ctx, bounds, comm_connected() ? "Start a round in UDisc" : "Connecting to UDisc...");
}

static void draw_toast(GContext *ctx, GRect bounds) {
  if (!s_toast[0]) return;
  int height = PBL_IF_RECT_ELSE(40, 44);
  GRect box = GRect(10, bounds.size.h / 2 - height / 2, bounds.size.w - 20, height);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, box, 6, GCornersAll);
  graphics_context_set_text_color(ctx, GColorWhite);
  // Offset measured from rendered glyphs so the text is vertically centered in the box.
  int text_top = box.origin.y + IF_LARGE(3, 7) + (height - 40) / 2;
  draw_text(ctx, s_toast, s_font_toast, GRect(box.origin.x + 4, text_top, box.size.w - 8, height - 8),
            GTextAlignmentCenter);
}

static void hole_title(char *buffer, size_t size) {
  snprintf(buffer, size, "Hole %s%s", round_hole_label(s_hole), comm_has_unsent() ? " !" : "");
}

#if defined(PBL_ROUND)

// Round screens, stacked on the vertical midline:
//   hole title, hole info, previous player, [band: name, hole score, total], next player.
// Positions are in Pebble Time Round units (180 px) and scaled to the screen height.
#define ROUND_BASE 180
#define ROUND_Y(h, y) ((y) * (h) / ROUND_BASE)

static int isqrt(int value) {
  int root = 0;
  while ((root + 1) * (root + 1) <= value) root++;
  return root;
}

// Width of the circle at height y, minus a margin, so text never runs into the edge.
static int chord_width(GRect bounds, int y) {
  int r = bounds.size.w / 2;
  int dy = y - bounds.size.h / 2;
  int width = 2 * isqrt(r * r - dy * dy) - 16;
  return width > 0 ? width : 0;
}

static void draw_centered(GContext *ctx, GRect bounds, const char *text, GFont font, int top, int height,
                          int text_center_y) {
  int width = chord_width(bounds, text_center_y);
  draw_text(ctx, text, font, GRect((bounds.size.w - width) / 2, top, width, height), GTextAlignmentCenter);
}

static int text_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, 400, 40), GTextOverflowModeFill,
                                               GTextAlignmentLeft).w;
}

// "Name  4", centered. A long name is shortened so the score always stays visible.
static void draw_neighbor(GContext *ctx, GRect bounds, int index, int top) {
  if (index < 0 || index >= g_round.player_count) return;
  int player = s_order[index];
  char score[8];
  char score_text[4];
  format_score(player, s_hole, score_text, sizeof(score_text));
  snprintf(score, sizeof(score), "  %s", score_text);
  int height = IF_LARGE(28, 22);
  int available = chord_width(bounds, top + height / 2 + 2);
  int score_width = text_width(score, s_font_small);
  int name_width = text_width(g_round.name[player], s_font_small);
  if (name_width > available - score_width) name_width = available - score_width;
  int left = (bounds.size.w - name_width - score_width) / 2;
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  draw_text(ctx, g_round.name[player], s_font_small, GRect(left, top, name_width, height), GTextAlignmentLeft);
  draw_text(ctx, score, s_font_small, GRect(left + name_width, top, score_width + 2, height), GTextAlignmentLeft);
}

static void draw_round_layout(GContext *ctx, GRect bounds) {
  int w = bounds.size.w;
  int h = bounds.size.h;
  char title[24];
  char info[32];
  hole_title(title, sizeof(title));
  round_format_hole_info(s_hole, info, sizeof(info));

  graphics_context_set_text_color(ctx, GColorBlack);
  draw_text(ctx, title, s_font_title, GRect(0, ROUND_Y(h, 2), w, 32), GTextAlignmentCenter);
  draw_text(ctx, info, s_font_info, GRect(0, ROUND_Y(h, 26), w, 26), GTextAlignmentCenter);

  draw_neighbor(ctx, bounds, s_cursor - 1, ROUND_Y(h, 46));

  // The band fits its contents (fonts don't scale with the screen): name, score, total.
  int band_top = ROUND_Y(h, 69);
  // Bitham 42 has about 12 px of empty space above its digits.
  int score_top = band_top + IF_LARGE(20, 13);
  int total_top = score_top + 46;
  int band_bottom = total_top + IF_LARGE(30, 25);
  graphics_context_set_fill_color(ctx, HIGHLIGHT_COLOR);
  graphics_fill_rect(ctx, GRect(0, band_top, w, band_bottom - band_top), 0, GCornerNone);

  int player = current_player();
  char score[4];
  char relative[8];
  char total[16] = "";
  format_score(player, s_hole, score, sizeof(score));
  format_relative(player, relative, sizeof(relative));
  if (relative[0]) snprintf(total, sizeof(total), "Total %s", relative);

  graphics_context_set_text_color(ctx, GColorWhite);
  int name_top = band_top - 4;
  draw_centered(ctx, bounds, g_round.name[player], s_font_row, name_top, 30, band_top + 12);
  draw_text(ctx, score, s_font_big, GRect(0, score_top, w, 50), GTextAlignmentCenter);
  draw_text(ctx, total, s_font_small, GRect(0, total_top, w, 30), GTextAlignmentCenter);

  draw_neighbor(ctx, bounds, s_cursor + 1, band_bottom + ROUND_Y(h, 2));
}

#else

// Rectangular screens: a header and one row per player.
static void draw_rect_layout(GContext *ctx, GRect bounds) {
  int w = bounds.size.w;
  int title_height = IF_LARGE(32, 26);
  int info_height = IF_LARGE(26, 20);
  int header_height = title_height + info_height + 2;
  int row_height = IF_LARGE(38, 32);
  int score_width = IF_LARGE(34, 30);
  int relative_width = (g_round.flags & FLAG_HIDE_OVERALL_SCORE) ? 0 : IF_LARGE(42, 32);

  char title[24];
  char info[32];
  hole_title(title, sizeof(title));
  round_format_hole_info(s_hole, info, sizeof(info));
  graphics_context_set_text_color(ctx, GColorBlack);
  draw_text(ctx, title, s_font_title, GRect(4, -4, w - 8, title_height + 4), GTextAlignmentLeft);
  draw_text(ctx, info, s_font_info, GRect(4, title_height - 4, w - 8, info_height + 4), GTextAlignmentLeft);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_line(ctx, GPoint(0, header_height - 1), GPoint(w, header_height - 1));

  int visible = (bounds.size.h - header_height) / row_height;
  if (visible < 1) visible = 1;
  if (s_cursor < s_scroll) s_scroll = s_cursor;
  if (s_cursor >= s_scroll + visible) s_scroll = s_cursor - visible + 1;

  for (int i = s_scroll; i < g_round.player_count && i < s_scroll + visible; i++) {
    int player = s_order[i];
    GRect row = GRect(0, header_height + (i - s_scroll) * row_height, w, row_height);
    bool selected = i == s_cursor;
    if (selected) {
      graphics_context_set_fill_color(ctx, HIGHLIGHT_COLOR);
      graphics_fill_rect(ctx, row, 0, GCornerNone);
    }
    graphics_context_set_text_color(ctx, selected ? GColorWhite : GColorBlack);

    char score[4];
    format_score(player, s_hole, score, sizeof(score));
    // Offsets measured from rendered glyphs so each font is vertically centered in the row.
    int text_y = row.origin.y + IF_LARGE(0, -1);
    int score_y = row.origin.y + IF_LARGE(0, -3);
    int name_width = w - 6 - score_width - relative_width;
    draw_text(ctx, g_round.name[player], s_font_row, GRect(4, text_y, name_width, row_height), GTextAlignmentLeft);
    draw_text(ctx, score, s_font_score, GRect(w - score_width - 2, score_y, score_width, row_height),
              GTextAlignmentRight);
    if (relative_width) {
      char relative[8];
      format_relative(player, relative, sizeof(relative));
      draw_text(ctx, relative, s_font_small,
                GRect(w - score_width - relative_width - 2, row.origin.y + IF_LARGE(2, 3),
                      relative_width, row_height), GTextAlignmentRight);
    }
  }
}

#endif

static void canvas_update(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  if (!g_round.has_round) {
    draw_status(ctx, bounds);
  } else if (s_round_finished) {
    draw_message(ctx, bounds, "Finish the round on your phone");
  } else {
    PBL_IF_ROUND_ELSE(draw_round_layout, draw_rect_layout)(ctx, bounds);
  }
  draw_toast(ctx, bounds);
}

// endregion

static void redraw(void) {
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void hide_toast(void *data) {
  s_toast_timer = NULL;
  s_toast[0] = '\0';
  redraw();
}

void hole_window_show_toast(const char *text) {
  strncpy(s_toast, text, sizeof(s_toast) - 1);
  s_toast[sizeof(s_toast) - 1] = '\0';
  if (s_toast_timer) app_timer_cancel(s_toast_timer);
  s_toast_timer = app_timer_register(TOAST_MS, hide_toast, NULL);
  redraw();
}

static void enter_hole(int hole, bool notify_phone) {
  s_hole = hole;
  s_round_finished = false;
  round_player_order(hole, s_order);
  s_cursor = 0;
  for (int i = 0; i < g_round.player_count; i++) {
    if (g_round.score[s_order[i]][hole] == SCORE_NONE) {
      s_cursor = i;
      break;
    }
  }
  s_scroll = 0;
  if (notify_phone) {
    s_last_local_navigation = time(NULL);
    comm_change_hole(hole);
  }
  redraw();
}

static void cancel_advance(void) {
  if (!s_advance_timer) return;
  app_timer_cancel(s_advance_timer);
  s_advance_timer = NULL;
  hide_toast(NULL);
}

static void advance_timer_fired(void *data) {
  s_advance_timer = NULL;
  enter_hole(round_next_hole(s_hole), true);
}

static void complete_hole(void) {
  vibes_short_pulse();
  char text[24];
  if (round_is_last_hole(s_hole)) {
    s_round_finished = true;
    comm_finish_on_phone(s_hole);
    redraw();
    return;
  }
  snprintf(text, sizeof(text), "Hole %s saved", round_hole_label(s_hole));
  hole_window_show_toast(text);
  s_advance_timer = app_timer_register(TOAST_MS, advance_timer_fired, NULL);
}

// region Buttons

static void change_score(int delta) {
  if (!g_round.has_round || s_advance_timer || s_round_finished) return;
  int player = current_player();
  int score = g_round.score[player][s_hole];
  if (score == SCORE_NONE) {
    // The first press sets par, like UDisc's Wear OS app.
    score = g_round.par[s_hole];
  } else {
    score += delta;
    if (score < 1) score = SCORE_NONE;
    if (score > SCORE_MAX) score = SCORE_MAX;
  }
  g_round.score[player][s_hole] = score;
  comm_score_edited(player, s_hole);
  redraw();
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  change_score(1);
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  change_score(-1);
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  if (!g_round.has_round || s_advance_timer || s_round_finished) return;
  if (s_cursor < g_round.player_count - 1) {
    s_cursor++;
    redraw();
  } else {
    complete_hole();
  }
}

static void back_click(ClickRecognizerRef recognizer, void *context) {
  if (s_advance_timer) {
    cancel_advance();
    return;
  }
  if (!g_round.has_round) {
    window_stack_pop(true);
    return;
  }
  if (s_round_finished) {
    // Back to the last hole, to fix a score before finishing on the phone.
    s_round_finished = false;
    redraw();
    return;
  }
  if (s_cursor > 0) {
    s_cursor--;
    redraw();
  } else if (s_hole != g_round.starting_hole) {
    // Back never exits during a round: on the first player it returns to the previous hole's last player.
    enter_hole(round_previous_hole(s_hole), true);
    s_cursor = g_round.player_count - 1;
    redraw();
  }
}

static void back_long_click(ClickRecognizerRef recognizer, void *context) {
  window_stack_pop(true);
}

static void up_long_click(ClickRecognizerRef recognizer, void *context) {
  if (!g_round.has_round) return;
  cancel_advance();
  enter_hole(round_previous_hole(s_hole), true);
}

static void down_long_click(ClickRecognizerRef recognizer, void *context) {
  if (!g_round.has_round) return;
  cancel_advance();
  enter_hole(round_next_hole(s_hole), true);
}

static void select_long_click(ClickRecognizerRef recognizer, void *context) {
  cancel_advance();
  menus_push_main();
}

static void click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
  window_long_click_subscribe(BUTTON_ID_UP, LONG_PRESS_MS, up_long_click, NULL);
  window_long_click_subscribe(BUTTON_ID_DOWN, LONG_PRESS_MS, down_long_click, NULL);
  window_long_click_subscribe(BUTTON_ID_SELECT, LONG_PRESS_MS, select_long_click, NULL);
  window_long_click_subscribe(BUTTON_ID_BACK, LONG_PRESS_MS, back_long_click, NULL);
}

// endregion

// region Comm events

void hole_window_scorecard_updated(int phone_current_hole) {
  if (!s_showing_round) {
    s_showing_round = true;
    enter_hole(phone_current_hole, false);
    return;
  }
  bool navigated_recently = time(NULL) - s_last_local_navigation < LOCAL_NAVIGATION_HOLD_SECONDS;
  if (phone_current_hole != s_hole && !navigated_recently && !s_advance_timer) {
    enter_hole(phone_current_hole, false);
    return;
  }
  // Scores may have changed the tee order: keep the cursor on the same player.
  int player = current_player();
  round_player_order(s_hole, s_order);
  for (int i = 0; i < g_round.player_count; i++) {
    if (s_order[i] == player) s_cursor = i;
  }
  if (s_cursor >= g_round.player_count) s_cursor = 0;
  redraw();
}

void hole_window_no_round(void) {
  s_showing_round = false;
  s_round_finished = false;
  cancel_advance();
  menus_close_all();
  redraw();
}

void hole_window_status_changed(void) {
  redraw();
}

int hole_window_current_hole(void) {
  return s_hole;
}

void hole_window_go_to_hole(int hole) {
  cancel_advance();
  enter_hole(hole, true);
}

// endregion

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, canvas_update);
  layer_add_child(root, s_canvas);
}

static void window_unload(Window *window) {
  layer_destroy(s_canvas);
  s_canvas = NULL;
}

void hole_window_push(void) {
#ifdef LARGE_SCREEN
  // One step above the standard menu, which is larger on these screens.
  s_font_title = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_font_info = fonts_get_system_font(FONT_KEY_GOTHIC_24);
  s_font_row = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_font_score = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_font_small = fonts_get_system_font(FONT_KEY_GOTHIC_24);
  s_font_toast = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
#else
  // Matches the standard menu: titles Gothic 24 bold, subtitles Gothic 18.
  s_font_title = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  s_font_info = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  s_font_row = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  s_font_score = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  s_font_small = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  s_font_toast = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
#endif
  s_font_big = fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD);

  s_window = window_create();
  window_set_click_config_provider(s_window, click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);
}
