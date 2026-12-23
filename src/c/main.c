#include "game.h"
#include "glance.h"
#include "player.h"

// ---------------------------------------------------------------------------
// Neon Tilt - pinball for the Pebble Time 2 (emery) and Pebble Round 2
// (gabbro). UP and DOWN are the flippers, SELECT is the plunger, and tilting
// the watch steers the ball.
//
// main.c    input, tilt sensor, clock, options, saving
// rules.c   points and modes            view.c   everything you see
// phys.c    the ball (runs on a computer too, see tools/sim.c)
// tables.h  made by tools/gen_table.py, together with the picture
// ---------------------------------------------------------------------------
Save g_save;
int g_t;

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;
static int s_row, s_idle;
static bool s_charging;
static uint32_t s_last;

#define PK_SAVE 1
#define SAVE_VER 2

void save_store(void) {
  g_save.volume = g_volume;
  g_save.vibes = g_vibes;
  persist_write_data(PK_SAVE, &g_save, sizeof(g_save));
}

static void save_load(void) {
  if (persist_read_data(PK_SAVE, &g_save, sizeof(g_save)) != (int)sizeof(g_save) || g_save.ver != SAVE_VER) {
    struct { uint8_t ver, volume, vibes, kids, swap, tilt; int32_t high[2]; } v1;  // 1.0 had one table
    bool old = persist_read_data(PK_SAVE, &v1, sizeof(v1)) == (int)sizeof(v1) && v1.ver == 1;
    g_save = (Save){.ver = SAVE_VER, .volume = 2, .vibes = 1, .tilt = 2};
    if (old) {
      g_save.volume = v1.volume; g_save.vibes = v1.vibes; g_save.kids = v1.kids; g_save.swap = v1.swap; g_save.tilt = v1.tilt;
      memcpy(g_save.high[0], v1.high, sizeof(v1.high));
    }
  }
  g_save.table %= N_TABLES;
  T = &TABLE[g_save.table];
  g_volume = g_save.volume;
  g_vibes = g_save.vibes;
}

// ---------------------------------------------------------------------------
// Options
// ---------------------------------------------------------------------------
const char *option_text(int row) {
  static const char *const TILT[] = {"TILT: OFF", "TILT: SOFT", "TILT: NORMAL", "TILT: STRONG"};
  static const char *const VOL[] = {"SOUND: OFF", "SOUND: 1", "SOUND: 2", "SOUND: 3"};
  switch (row) {
    case 0: return g_save.kids ? "MODE: KIDS" : "MODE: NORMAL";
    case 1: return TILT[g_save.tilt & 3];
    case 2: return VOL[g_volume & 3];
    case 3: return g_vibes ? "BUZZ: ON" : "BUZZ: OFF";
    default: return g_save.swap ? "UP: RIGHT FLIP" : "UP: LEFT FLIP";
  }
}

static void option_change(void) {
  switch (s_row) {
    case 0: g_save.kids = !g_save.kids; break;
    case 1: g_save.tilt = (g_save.tilt + 1) % 4; break;
    case 2: g_volume = (g_volume + 1) % 4; break;
    case 3: g_vibes = !g_vibes; buzz(60); break;
    default: g_save.swap = !g_save.swap; break;
  }
  sfx(S_MENU);
  save_store();
}

// ---------------------------------------------------------------------------
// Tilt. "Level" is how the watch is held at the launch; it follows very slowly
// after that, so nobody has to keep their arm exactly still.
// ---------------------------------------------------------------------------
static int32_t s_ax, s_ay, s_level_x, s_level_y;   // mg, Q4

static void read_tilt(void) {
  static int nudge_wait;
  AccelData a;
  P.gx = 0;
  P.gy = P.zero_g ? 0 : GRAVITY;
  if (accel_service_peek(&a) != 0) return;
  int jerk = a.x - s_ax / 16;
  if (nudge_wait) nudge_wait--;
  else if (abs(jerk) > 900 && !a.did_vibrate) { rules_nudge(jerk > 0 ? 1 : -1); nudge_wait = 10; }
  s_ax += (a.x * 16 - s_ax) / 3;
  s_ay += (a.y * 16 - s_ay) / 3;
  int follow = G.mode == MO_READY || G.mode == MO_TITLE ? 8 : G.mode == MO_PLAY ? 600 : 0;
  if (follow) {
    s_level_x += (s_ax - s_level_x) / follow;
    s_level_y += (s_ay - s_level_y) / follow;
  }
  static const int FULL[4] = {0, 750, 520, 340};    // mg for a sideways pull as strong as gravity
  int full = P.zero_g ? 420 : FULL[g_save.tilt & 3];
  int x = (s_ax - s_level_x) / 16, y = (s_ay - s_level_y) / 16;
  if (G.mode == MO_TITLE) { G.tilt_x = clamp(s_ax / 16 / 5, -100, 100); return; }
  G.tilt_x = clamp(x / 5, -100, 100);
  if (!full) return;
  if (abs(x) < 25) x = 0;
  if (abs(y) < 25) y = 0;
  P.gx = clamp(x * GRAVITY / full, -GRAVITY * 5 / 4, GRAVITY * 5 / 4);
  // y points at the top of the screen
  if (P.zero_g) P.gy = clamp(-y * GRAVITY / full, -GRAVITY * 5 / 4, GRAVITY * 5 / 4);
  else P.gy = GRAVITY + clamp(-y * GRAVITY / full / 2, -GRAVITY / 3, GRAVITY / 3);
}

// ---------------------------------------------------------------------------
// The clock: the ball moves by real time, however long drawing takes.
// ---------------------------------------------------------------------------
static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static void tick(void *ctx) {
  uint32_t now = now_ms();
  int ms = clamp((int)(now - s_last), 5, 60);
  s_last = now;
  s_idle++;
  if (!G.paused) {
    g_t++;
    read_tilt();
#ifdef NEON_TEST
    test_robot();
    if (G.mode != MO_OVER) s_idle = 0;
#endif
    P.hole_shut = G.multi;
    if (s_charging) G.charge = clamp(G.charge + 4, 0, 100);
    static int rest;
    int speed = g_save.kids && G.mode != MO_TITLE ? SUBSTEPS_PER_S * 3 / 4 : SUBSTEPS_PER_S;
    rest += ms * speed;
    bool moves = G.mode != MO_SUCK && G.mode != MO_LOST && G.mode != MO_OVER;
    for (; rest >= 1000; rest -= 1000) if (moves && G.mode != MO_SUCK) phys_step();
    rules_tick();
    view_tick();
  }
  if (g_t % 60 == 0 && G.mode >= MO_READY && G.mode <= MO_LOST && !G.paused) light_enable_interaction();
  layer_mark_dirty(s_layer);
  // nobody there: hand the watch back
  if (s_idle > SEC(150)) { window_stack_pop_all(true); return; }
  if (s_idle > SEC(45) && G.mode == MO_READY) G.paused = true;
  int spent = (int)(now_ms() - now);
  s_timer = app_timer_register(clamp(TICK_MS - spent, 2, TICK_MS), tick, NULL);
}

static void layer_update(Layer *layer, GContext *ctx) {
#ifdef NEON_PERF
  static int sum, frames;
  static uint32_t since;
  uint32_t t0 = now_ms();
#endif
  if (!gfx_begin(ctx)) return;
  view_draw(s_row);
  gfx_end(ctx);
#ifdef NEON_PERF
  sum += now_ms() - t0;
  if (++frames == 100) {
    APP_LOG(APP_LOG_LEVEL_INFO, "mode %d: %d ms to draw, %d ms per frame, heap free %d, pull %d,%d", G.mode, sum / 100, (int)(t0 - since) / 100, (int)heap_bytes_free(), (int)P.gx, (int)P.gy);
    sum = frames = 0;
    since = t0;
  }
#endif
}

// Drawing takes long: the sound must not run dry meanwhile.
static void layer_paint(Layer *layer, GContext *ctx) {
  player_poll();
  layer_update(layer, ctx);
  player_poll();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void flipper(int side, bool down) {
  if (G.mode != MO_READY && G.mode != MO_PLAY) { P.press[side] = false; return; }
  if (down && G.dead_t) return;
  P.press[side] = down;
  if (!down) return;
  sfx(S_FLIP);
  // the lights of N E O N move along
  G.lanes = side ? (G.lanes << 1 | G.lanes >> 3) & 15 : (G.lanes >> 1 | G.lanes << 3) & 15;
}

static void charge(bool down) {
  if (G.mode != MO_READY && G.mode != MO_PLAY) { s_charging = false; return; }
  if (down) s_charging = true;
  else if (s_charging) { s_charging = false; rules_plunge(); }
}

static void start_game(void) {
  rules_new_game();
  sfx(S_NEON);
}

// Anything but a flipper: returns true when the press is used up.
static bool menu_press(ButtonId b) {
  if (G.paused) {
    if (b == BUTTON_ID_SELECT) { G.paused = false; s_last = now_ms(); }
    return true;
  }
  switch (G.mode) {
    case MO_TITLE:
      if (b == BUTTON_ID_SELECT) {
        start_game();
      } else if (b == BUTTON_ID_DOWN) {
        g_save.table = (g_save.table + 1) % N_TABLES;
        T = &TABLE[g_save.table];
        view_load();
        rules_title();
        sfx(S_LANE);
        save_store();
      }
      else { G.mode = MO_OPTIONS; s_row = 0; sfx(S_MENU); }
      return true;
    case MO_OPTIONS:
      if (b == BUTTON_ID_SELECT) option_change();
      else { s_row = (s_row + (b == BUTTON_ID_UP ? N_OPTIONS - 1 : 1)) % N_OPTIONS; sfx(S_MENU); }
      return true;
    case MO_OVER:
      if (G.t > SEC(1)) { if (b == BUTTON_ID_SELECT) start_game(); else rules_title(); }
      return true;
    default: return false;
  }
}

static void raw_down(ClickRecognizerRef r, void *ctx) {
  ButtonId b = click_recognizer_get_button_id(r);
  s_idle = 0;
  if (menu_press(b)) return;
  if (b == BUTTON_ID_SELECT) charge(true);
  else flipper((b == BUTTON_ID_DOWN) != g_save.swap, true);
}

static void raw_up(ClickRecognizerRef r, void *ctx) {
  ButtonId b = click_recognizer_get_button_id(r);
  if (b == BUTTON_ID_SELECT) charge(false);
  else flipper((b == BUTTON_ID_DOWN) != g_save.swap, false);
}

static void keep_high(void) {                     // a record counts, also for who stops half-way
  int32_t *h = &g_save.high[g_save.table][g_save.kids];
  if (G.mode >= MO_READY && G.mode <= MO_LOST && G.score > *h) *h = G.score;
}

static void back_click(ClickRecognizerRef r, void *ctx) {
  s_idle = 0;
  if (G.mode == MO_TITLE) window_stack_pop(true);
  else if (G.mode == MO_OPTIONS) { G.mode = MO_TITLE; sfx(S_MENU); }
  else if (G.paused || G.mode == MO_OVER) { keep_high(); save_store(); rules_title(); }
  else G.paused = true;
}

static void click_config(void *ctx) {
  window_raw_click_subscribe(BUTTON_ID_UP, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, raw_down, raw_up, NULL);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

// Touch is a second way to play: the left or right half of the glass is a
// flipper, and holding it pulls the plunger. Only the width counts: some
// Time 2 panels misread the height near the left edge.
static void touch_handler(const TouchEvent *e, void *ctx) {
  static int side;
  s_idle = 0;
  if (e->type == TouchEvent_Touchdown) {
    if (G.paused || G.mode == MO_TITLE || G.mode == MO_OVER) { menu_press(BUTTON_ID_SELECT); return; }
    if (G.mode == MO_OPTIONS) {
      int y0 = H / 2 - N_OPTIONS * 15 + 12, r = (e->y - y0) / 30;
      if (e->x > 46 && e->y >= y0 && r < N_OPTIONS) { s_row = r; option_change(); }
      return;
    }
    side = e->x >= CX;
    if (G.mode == MO_READY) charge(true);
    else flipper(side, true);
  } else if (e->type == TouchEvent_Liftoff) {
    if (s_charging) charge(false);
    flipper(side, false);
  }
}

static void focus_handler(bool in_focus) {
  if (in_focus) return;
  if (G.mode >= MO_READY && G.mode <= MO_LOST) G.paused = true;
  P.press[0] = P.press[1] = s_charging = false;
  G.charge = 0;
  snd_stop();
}

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------
static void init(void) {
  srand(time(NULL));
  save_load();
  view_load();
  rules_title();
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, layer_paint);
  layer_add_child(root, s_layer);
  accel_data_service_subscribe(0, NULL);  // only for accel_service_peek
  accel_service_set_sampling_rate(ACCEL_SAMPLING_100HZ);
  app_focus_service_subscribe(focus_handler);
  touch_service_subscribe(touch_handler, NULL);
  window_stack_push(s_window, true);
  s_last = now_ms();
  s_timer = app_timer_register(TICK_MS, tick, NULL);
}

// The line under the name in the app menu.
static void glance_update(void) {
  char b[40] = "";
  static const char *const NAME[N_TABLES] = {"Neon City", "Deep Sea", "Volcano", "Candy Land"};
  int32_t best = 0;                              // the best table, of the mode you play
  for (int k = 0; k < 2 && !best; k++) for (int i = 0; i < N_TABLES; i++) {
    int32_t h = g_save.high[i][k ? !g_save.kids : !!g_save.kids];
    if (h > best) { best = h; snprintf(b, sizeof(b), "%s: %ld", NAME[i], (long)h); }
  }
  glance_set(b);
}

static void deinit(void) {
  player_end();
  if (s_timer) app_timer_cancel(s_timer);
  touch_service_unsubscribe();
  app_focus_service_unsubscribe();
  accel_data_service_unsubscribe();
  keep_high();
  save_store();
  glance_update();
  view_deinit();
  layer_destroy(s_layer);
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
