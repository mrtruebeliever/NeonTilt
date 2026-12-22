#include "game.h"

// ---------------------------------------------------------------------------
// The table scrolls under a dot-matrix display. Everything here is given in
// table pixels; X() and Y() turn those into screen pixels.
// ---------------------------------------------------------------------------
#define OX ((W - TW) / 2)
#define HUD_Y (ROUND ? 20 : 0)
#define HUD_H 24
#define HUD_W (ROUND ? 156 : W)
#define CAM_MIN (ROUND ? -48 : -HUD_H)
#define CAM_MAX (ROUND ? 190 : TH - H - 4)

static Bmp s_top, s_bottom;
static col s_pal[2][16], s_pal_zero[2][16];
static int s_cam;           // Q4
static int32_t s_shown;     // the score counts up
#define X(x) ((x) + OX)
#define Y(y) ((y) - s_cam / 16)

#define MAIN (T->color[0])
#define ACCENT (T->color[1])
#define DIM (T->color[2])
#define UNLIT (T->color[3])
#define HOT (T->color[4])
#define CYAN RGB(0, 3, 3)
#define PINK RGB(3, 0, 2)
#define YELLOW RGB(3, 3, 0)
#define AMBER RGB(3, 2, 0)

void view_load(void) {
  static const uint32_t RES[N_TABLES][2] = {
    {RESOURCE_ID_T0_TOP, RESOURCE_ID_T0_BOTTOM}, {RESOURCE_ID_T1_TOP, RESOURCE_ID_T1_BOTTOM},
    {RESOURCE_ID_T2_TOP, RESOURCE_ID_T2_BOTTOM}, {RESOURCE_ID_T3_TOP, RESOURCE_ID_T3_BOTTOM},
  };
  Bmp *b[2] = {&s_top, &s_bottom};
  view_deinit();  // first make room
  for (int k = 0; k < 2; k++) {
    bmp_load(b[k], RES[T - TABLE][k]);
    for (int i = 0; i < 16; i++) {
      col c = b[k]->pal[i];
      s_pal[k][i] = c;
      // zero-g: the same table in another light (red becomes blue, blue green)
      s_pal_zero[k][i] = RGB(c >> 2 & 3, c & 3, c >> 4 & 3);
      if ((c & 63) == 63) s_pal_zero[k][i] = c;
    }
  }
}
void view_deinit(void) { bmp_free(&s_top); bmp_free(&s_bottom); }

// ---------------------------------------------------------------------------
// Sparks, points that float up, and the trail of the ball
// ---------------------------------------------------------------------------
typedef struct { int16_t x, y, vx, vy; uint8_t life; col c; } Spark;
#define N_SPARK 32
static Spark s_spark[N_SPARK];
static struct { int16_t x, y; uint8_t life; char s[8]; } s_pop[4];
#define TRAIL 6
static int16_t s_trail[MAX_BALLS][TRAIL][2];

void spark(int x, int y, int n, col c) {
  static int next;
  while (n--) {
    int32_t a = rnd(0x10000);
    int v = 20 + rnd(45);
    s_spark[next] = (Spark){x * 16, y * 16, sin_s(a, v), cos_s(a, v), 8 + rnd(8), c};
    next = (next + 1) % N_SPARK;
  }
}

void popup(int x, int y, int points) {
  static int next;
  s_pop[next].x = x;
  s_pop[next].y = y - 20;
  s_pop[next].life = 24;
  snprintf(s_pop[next].s, sizeof(s_pop[next].s), "%d", points);
  next = (next + 1) % 4;
}

void view_reset(void) {
  memset(s_spark, 0, sizeof(s_spark));
  memset(s_pop, 0, sizeof(s_pop));
}

static const Ball *followed(void) {
  const Ball *a = &P.ball[0], *b = &P.ball[1];
  if (!a->on || (b->on && b->y > a->y && !ball_in_lane(b))) return b->on ? b : a;
  return a;
}

void view_tick(void) {
  const Ball *b = followed();
  if (b->on) {
    int mid = HUD_Y + HUD_H + (H - HUD_Y - HUD_H) / 2;
    // look a little ahead of a fast ball
    int goal = clamp((b->y >> 16) - mid + b->vy / (ONE / 14), CAM_MIN, CAM_MAX) * 16;
    s_cam += (goal - s_cam) / 5;
  }
  for (int i = 0; i < N_SPARK; i++) {
    Spark *s = &s_spark[i];
    if (!s->life) continue;
    s->life--;
    s->x += s->vx;
    s->y += s->vy;
    if (!P.zero_g) s->vy += 3;
  }
  for (int i = 0; i < 4; i++) if (s_pop[i].life) { s_pop[i].life--; s_pop[i].y--; }
  for (int k = 0; k < MAX_BALLS; k++) {
    memmove(&s_trail[k][1], &s_trail[k][0], sizeof(s_trail[k][0]) * (TRAIL - 1));
    s_trail[k][0][0] = P.ball[k].on ? P.ball[k].x >> 16 : -99;
    s_trail[k][0][1] = P.ball[k].y >> 16;
  }
  int32_t d = G.score - s_shown;
  s_shown = d < 0 ? G.score : d < 10 ? G.score : s_shown + d / 5;
}

// ---------------------------------------------------------------------------
// Parts of the table that move or light up
// ---------------------------------------------------------------------------
static void letter(char c, int x, int y, bool lit, col on) {
  char s[2] = {c, 0};
  dots_mid(s, X(x) + 1, Y(y) - 7, 2, lit ? on : UNLIT);
}

static void star(int x, int y, int r, int32_t turn, col c) {
  GPoint o[5], in[5];
  for (int i = 0; i < 5; i++) {
    int32_t a = turn + 0x10000 * i / 5;
    o[i] = GPoint(x + sin_s(a, r), y - cos_s(a, r));
    in[i] = GPoint(x + sin_s(a + 0x10000 / 10, r / 2), y - cos_s(a + 0x10000 / 10, r / 2));
  }
  for (int i = 0; i < 5; i++) tri(o[i], in[i], in[(i + 4) % 5], c);
  ell(x, y, r / 2, r / 2, c);
}

static void draw_hole(void) {
  int x = X(T->hole[0]), y = Y(T->hole[1]);
  bool open = P.hole_open || G.mode == MO_SUCK;
  if (!open) {
    if (P.zero_g) return;
    ell(x, y, 11, 8, DIM);
    ell(x, y, 9, 6, BLACK);
    return;
  }
  int r = 15 + sin_s(g_t * 2500, 2);
  if (G.mode == MO_SUCK) r += clamp(G.t * 2, 0, 24);
  ell(x, y, r + 2, r + 2, g_t & 4 ? PINK : RGB(2, 0, 3));
  ell(x, y, r, r, BLACK);
  for (int arm = 0; arm < 3; arm++) {
    for (int i = 2; i < r; i++) {
      int32_t a = g_t * 3500 + arm * 0x10000 / 3 + i * 3200;
      rect(x + sin_s(a, i) - 1, y - cos_s(a, i) - 1, 2, 2, i > r * 2 / 3 ? RGB(2, 0, 3) : i > r / 3 ? CYAN : WHITE);
    }
  }
}

static void draw_lights(void) {
  static const char TILT[] = "TILT";
  bool blink = g_t & 4;
  for (int i = 0; i < 4; i++) {
    bool skill = G.skill == i;
    letter(T->word[i], LANE_POS[i][0], LANE_POS[i][1], skill ? blink : G.lanes >> i & 1, skill ? WHITE : HOT);
    const int16_t *t = T->target[i];
    bool lit = G.targets >> i & 1;
    int push = G.target_t[i] ? (t[4] < (t[0] + t[2]) / 2 ? 2 : -2) : 0;   // it gives way
    line(X(t[0]) + push, Y(t[1]), X(t[2]) + push, Y(t[3]), 5, BLACK);
    line(X(t[0]) + push, Y(t[1]), X(t[2]) + push, Y(t[3]), 3, G.target_t[i] ? WHITE : G.multi ? (blink ? YELLOW : AMBER) : lit ? HOT : RGB(2, 2, 2));
    letter(TILT[i], t[4], t[5], lit, HOT);
  }
  // arrows into the orbits
  for (int s = 0; s < 2; s++) {
    for (int k = 0; k < 3; k++) {
      int x = X(s ? 170 : 15), y = Y(200 - k * 9);
      bool on = (g_t / 4 + 2 - k) % 5 == 0;
      for (int i = 0; i < 5; i++) { rect(x - i, y + i, 1, 2, on ? MAIN : DIM); rect(x + i, y + i, 1, 2, on ? MAIN : DIM); }
    }
  }
  if (G.mult > 1) {
    char b[4] = {'X', '0' + G.mult, 0};
    dots_mid(b, X(92), Y(72), 2, HOT);
  }
}

static void draw_bumpers(void) {
  for (int i = 0; i < T->n_bump; i++) {
    int x = X(T->bump[i][0]), y = Y(T->bump[i][1]), h = G.bump_t[i], r = BUMPER_R + (h > 5 ? 2 : 0);
    col c = i % 3 == 0 ? ACCENT : i % 3 == 1 ? MAIN : HOT;
    if (y < -20 || y > H + 20) continue;
    ell(x, y, r + 1, r + 1, BLACK);
    ell(x, y, r, r, h ? WHITE : c);
    ell(x, y, r - 2, r - 2, h ? c : BLACK);
    ell(x, y, r - 4, r - 4, h ? WHITE : DIM);
    star(x, y, 7, h * 1800, h ? c : WHITE);
  }
}

static void capsule(int x0, int y0, int x1, int y1, int r0, int r1, col c) {
  for (int i = 0; i <= 12; i++) {
    int r = r0 + (r1 - r0) * i / 12;
    ell(x0 + (x1 - x0) * i / 12, y0 + (y1 - y0) * i / 12, r, r, c);
  }
}

static void draw_flippers(void) {
  for (int k = 0; k < 2; k++) {
    int x = X(FLIP_PIVOT[k][0]), y = Y(FLIP_PIVOT[k][1]), s = k ? -1 : 1;
    int tx = x + s * FLIP_DIR[P.flip[k]][0] * FLIP_LEN / 4096, ty = y + FLIP_DIR[P.flip[k]][1] * FLIP_LEN / 4096;
    bool dead = G.dead_t;
    capsule(x, y, tx, ty, 6, 4, BLACK);
    capsule(x, y, tx, ty, 5, 3, dead ? RGB(1, 1, 1) : ACCENT);
    capsule(x, y, tx, ty, 2, 1, dead ? RGB(2, 2, 2) : WHITE);
    ell(x, y, 2, 2, dead ? BLACK : HOT);
  }
}

static void draw_slings(void) {
  for (int i = 0; i < T->n_seg; i++) {
    const Seg *s = &T->seg[i];
    if (s->mat != M_SLING || !G.sling_t[s->id]) continue;
    int x0 = s->ax / 16, y0 = s->ay / 16, x1 = x0 + s->ux * s->len / 65536, y1 = y0 + s->uy * s->len / 65536;
    int out = (s->id ? -1 : 1) * G.sling_t[s->id];
    line(X(x0), Y(y0), X((x0 + x1) / 2 + out), Y((y0 + y1) / 2 - 1), 3, YELLOW);
    line(X((x0 + x1) / 2 + out), Y((y0 + y1) / 2 - 1), X(x1), Y(y1), 3, YELLOW);
  }
}

static void draw_spinner(void) {
  int x = X(15), y = Y(140), h = abs(cos_s(G.spin_a, 9));
  rect(x - 9, y - h - 1, 18, 2 * h + 2, BLACK);
  rect(x - 8, y - h, 16, 2 * h + 1, G.spin_a >> 15 & 1 ? HOT : ACCENT);
  rect(x - 9, y, 18, 1, WHITE);
}

static void draw_plunger(void) {
  int pull = G.charge / 8, x = X(188);
  int y = Y(397 + pull);
  rect(x - 5, y, 12, 3, WHITE);
  for (int i = 0; i < 5; i++) rect(x - 3, y + 4 + i * (4 - pull / 6), 8, 2, i & 1 ? RGB(1, 1, 1) : RGB(2, 2, 2));
  // the arrows in the lane fill up with the charge
  if (G.charge) {
    for (int k = 0; k < G.charge / 10; k++) {
      int ay = Y(354 - k * 26);
      for (int i = 0; i < 5; i++) { rect(x - i, ay + i, 1, 2, k > 6 ? PINK : YELLOW); rect(x + 1 + i, ay + i, 1, 2, k > 6 ? PINK : YELLOW); }
    }
  }
}

static void draw_ball(int k) {
  const Ball *b = &P.ball[k];
  if (!b->on) return;
  int x = X(b->x >> 16), y = Y(b->y >> 16), r = BALL_R;
  if (G.mode == MO_READY && ball_in_lane(b)) y += G.charge / 8;
  if (G.mode == MO_SUCK) r = clamp(BALL_R - G.t / 7, 0, BALL_R);
  col c = P.zero_g ? YELLOW : MAIN;
  for (int i = TRAIL - 1; i > 0; i--) {
    int tx = s_trail[k][i][0], ty = s_trail[k][i][1];
    if (tx < 0 || abs(tx - s_trail[k][i - 1][0]) + abs(ty - s_trail[k][i - 1][1]) < 3) continue;
    int q = 5 - i * 4 / TRAIL;
    for (int j = -q; j <= q; j++) hdither(X(tx) - q + abs(j) / 2, X(tx) + q - abs(j) / 2, Y(ty) + j, i < 3 ? c : DIM);
  }
  if (r < 1) return;
  ell(x, y, r + 1, r + 1, BLACK);
  ell(x, y, r, r, RGB(2, 2, 3));
  ell(x - 1, y - 1, r - 1, r - 1, WHITE);
  if (r > 3) { rect(x + 1, y + 2, 2, 1, RGB(1, 1, 2)); rect(x + 2, y + 1, 1, 1, RGB(1, 1, 2)); }
}

static void draw_zero(void) {
  for (int i = 0; i < 8; i++) {
    if (!(P.stars >> i & 1)) continue;
    int x = X(T->star[i][0]), y = Y(T->star[i][1]), r = 9 + sin_s(g_t * 2000 + i * 9000, 2);
    if (y > -12 && y < H + 12) {
      star(x, y, r + 2, g_t * 500, BLACK);
      star(x, y, r, g_t * 500, YELLOW);
    }
  }
  int y = Y(FIELD_Y);
  for (int x = 5; x < 180; x += 3) rect(X(x), y + rnd(3) - 1, 3, 2, rnd(3) ? CYAN : WHITE);
  // arrow to the nearest star when none is in view
  int best = 0, by = P.ball[0].y >> 16, top = HUD_Y + HUD_H;
  for (int i = 0; i < 8; i++) {
    if (!(P.stars >> i & 1)) continue;
    int sy = Y(T->star[i][1]);
    if (sy > top && sy < H - 6) return;
    if (!best || abs(T->star[i][1] - by) < abs(best - by)) best = T->star[i][1];
  }
  if (!best || !(g_t & 8)) return;
  if (best < by) tri(GPoint(CX, top + 6), GPoint(CX - 10, top + 18), GPoint(CX + 10, top + 18), YELLOW);
  else tri(GPoint(CX, H - 8), GPoint(CX - 10, H - 20), GPoint(CX + 10, H - 20), YELLOW);
}

// ---------------------------------------------------------------------------
// The dot-matrix display
// ---------------------------------------------------------------------------
static void draw_hud(void) {
  int x0 = CX - HUD_W / 2, y = HUD_Y + 5;
  rect(x0, HUD_Y, HUD_W, HUD_H, BLACK);
  if (ROUND) { rect(x0 - 2, HUD_Y, 2, HUD_H, RGB(1, 1, 1)); rect(x0 + HUD_W, HUD_Y, 2, HUD_H, RGB(1, 1, 1)); rect(x0, HUD_Y - 2, HUD_W, 2, RGB(1, 1, 1)); }
  for (int j = 0; j < 7; j++) for (int i = 0; i < HUD_W; i += 4) px(x0 + i + 1, y + j * 2, RGB(1, 0, 0));
  rect(x0, HUD_Y + HUD_H - 2, HUD_W, 2, G.dead_t ? RGB(3, 0, 0) : ACCENT);
  char b[24];
  if (g_msg_t && G.mode != MO_TITLE && G.mode != MO_OPTIONS && G.mode != MO_OVER) {
    int in = g_msg_len - g_msg_t;                 // drops in, then blinks when it matters
    int dot = dots_width(g_msg, 2) > HUD_W ? 1 : 2;
    dots_mid(g_msg, CX, y + (dot == 1 ? 3 : 0) - (in < 5 ? (5 - in) * 4 : 0), dot, G.flash & 2 ? WHITE : AMBER);
    return;
  }
  if (G.mode == MO_TITLE || G.mode == MO_OPTIONS) {
    int32_t h = g_save.high[g_save.table][g_save.kids];
    int k = g_t / SEC(2) % (h ? 4 : 3);
    static const char *const HELP[] = {"SELECT:PLAY", "DOWN:TABLE", "UP:OPTIONS"};
    if (k == 3) snprintf(b, sizeof(b), "HI %ld", (long)h);
    else strcpy(b, HELP[k]);
    dots_mid(G.mode == MO_OPTIONS ? "OPTIONS" : b, CX, y, 2, AMBER);
    return;
  }
  if (G.mode == MO_ZERO) {
    int n = 0;
    for (int i = 0; i < 8; i++) n += !(P.stars >> i & 1);
    snprintf(b, sizeof(b), "%d/8", n);
    dots(b, x0 + 4, y, 2, YELLOW);
    snprintf(b, sizeof(b), "%d", G.zero_t / SEC(1) + 1);
    dots(b, x0 + HUD_W - 4 - dots_width(b, 2), y, 2, G.zero_t < SEC(5) && g_t & 4 ? RGB(3, 0, 0) : CYAN);
    return;
  }
  // small lamps on the left: the balls still to come
  for (int i = 0; i < G.balls - G.ball; i++) ell(x0 + 6 + i % 3 * 9, y + (G.balls - G.ball > 3 ? 2 + i / 3 * 9 : 6), 3, 3, G.save_t && g_t & 8 ? CYAN : RGB(2, 2, 3));
  snprintf(b, sizeof(b), "%ld", (long)s_shown);
  dots(b, x0 + HUD_W - 4 - dots_width(b, 2), y, 2, AMBER);
}

// ---------------------------------------------------------------------------
// Title, options, pause and the end
// ---------------------------------------------------------------------------
static void neon_word(const char *s, int cx, int y, int dot, col c, col glow) {
  static const int8_t D[4][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}};
  for (int i = 0; i < 4; i++) dots_mid(s, cx + D[i][0], y + D[i][1], dot, glow);
  dots_mid(s, cx, y, dot, c);
}

static void box(int y, int h) {
  int w = ROUND ? 208 : 184;
  rect(CX - w / 2 - 2, y - 2, w + 4, h + 4, PINK);
  rect(CX - w / 2, y, w, h, BLACK);
}

static void draw_title(void) {
  // the letters of TILT slide along with the watch
  int y = H * 34 / 100;
  neon_word("NEON", CX, y, 7, WHITE, CYAN);
  static const char TILT[] = "TILT";
  for (int i = 0; i < 4; i++) {
    char s[2] = {TILT[i], 0};
    int dx = G.tilt_x / 5, dy = (i * 2 - 3) * G.tilt_x / 16 + sin_s(g_t * 1200 + i * 9000, 2);
    neon_word(s, CX + (i * 2 - 3) * 21 + dx, y + 62 + dy, 7, WHITE, PINK);
  }
  // DOWN picks the next table
  int ny = H * 87 / 100, half = dots_width(T->name, 2) / 2 + 12;
  neon_word(T->name, CX, ny, 2, MAIN, BLACK);
  int nudge = g_t / 8 & 1;
  tri(GPoint(CX - half - nudge, ny + 6), GPoint(CX - half + 7 - nudge, ny), GPoint(CX - half + 7 - nudge, ny + 13), HOT);
  tri(GPoint(CX + half + nudge, ny + 6), GPoint(CX + half - 7 + nudge, ny), GPoint(CX + half - 7 + nudge, ny + 13), HOT);
}

static void draw_options(int row) {
  int rh = 30, y0 = H / 2 - N_OPTIONS * rh / 2 + 12;
  box(y0 - 4, N_OPTIONS * rh + 6);
  for (int i = 0; i < N_OPTIONS; i++) {
    int y = y0 + i * rh;
    if (i == row) rect(CX - (ROUND ? 104 : 92), y - 2, ROUND ? 208 : 184, rh - 2, RGB(1, 0, 2));
    dots_mid(option_text(i), CX, y + 5, 2, i == row ? YELLOW : RGB(2, 2, 2));
  }
}

static void draw_over(void) {
  char b[24];
  int y = H / 2 - 48;
  box(y, 112);
  neon_word("GAME OVER", CX, y + 12, 3, WHITE, PINK);
  snprintf(b, sizeof(b), "%ld", (long)G.score);
  dots_mid(b, CX, y + 50, dots_width(b, 4) > 176 ? 3 : 4, AMBER);
  if (G.new_high) { if (g_t & 8) dots_mid("NEW HIGH SCORE", CX, y + 90, 2, YELLOW); }
  else { snprintf(b, sizeof(b), "HI %ld", (long)g_save.high[g_save.table][g_save.kids]); dots_mid(b, CX, y + 90, 2, CYAN); }
}

static void draw_pause(void) {
  int y = H / 2 - 40;
  box(y, 92);
  neon_word("PAUSE", CX, y + 12, 3, WHITE, CYAN);
  dots_mid("SELECT:GO ON", CX, y + 46, 2, YELLOW);
  dots_mid("BACK:STOP", CX, y + 68, 2, RGB(2, 2, 2));
}

void view_draw(int option_row) {
  memcpy(s_top.pal, P.zero_g ? s_pal_zero[0] : s_pal[0], 16);
  memcpy(s_bottom.pal, P.zero_g ? s_pal_zero[1] : s_pal[1], 16);
  int cam = s_cam / 16;
  for (int y = 0; y < H; y++) {
    int ty = y + cam;
    if (ty < 0 || ty >= TH) { hline(0, W, y, BLACK); continue; }
    if (OX) {  // the cabinet beside the table, with running lights
      col c = (ty + g_t) % 32 < 4 ? ACCENT : ty % 8 == 0 ? RGB(1, 0, 1) : RGB(0, 0, 1);
      hline(0, OX - 1, y, c);
      hline(OX + TW, W, y, c);
    }
    if (ty < TH / 2) bmp_row(&s_top, ty, OX, y); else bmp_row(&s_bottom, ty - TH / 2, OX, y);
  }
  draw_lights();
  draw_hole();
  if (cam < 160) { draw_spinner(); draw_bumpers(); }
  draw_plunger();
  if (P.zero_g) draw_zero();
  for (int i = 0; i < MAX_BALLS; i++) draw_ball(i);
  draw_slings();
  draw_flippers();
  for (int i = 0; i < N_SPARK; i++) {
    const Spark *s = &s_spark[i];
    if (s->life) rect(X(s->x / 16), Y(s->y / 16), s->life > 6 ? 3 : 2, s->life > 6 ? 3 : 2, s->life > 11 ? WHITE : s->c);
  }
  for (int i = 0; i < 4; i++) {
    if (!s_pop[i].life) continue;
    int w = dots_width(s_pop[i].s, 1), px_ = clamp(X(s_pop[i].x), OX + w / 2 + 6, OX + TW - w / 2 - 6);
    rect(px_ - w / 2 - 2, Y(s_pop[i].y) - 2, w + 4, 11, BLACK);
    dots_mid(s_pop[i].s, px_, Y(s_pop[i].y), 1, YELLOW);
  }
  if (G.dead_t) darken(HUD_Y + HUD_H, H);
  if (G.mode == MO_TITLE || G.mode == MO_OPTIONS || G.mode == MO_OVER || G.paused) darken(0, H);
  draw_hud();
  if (G.mode == MO_TITLE) draw_title();
  if (G.mode == MO_OPTIONS) draw_options(option_row);
  if (G.mode == MO_OVER) draw_over();
  if (G.paused) draw_pause();
}
