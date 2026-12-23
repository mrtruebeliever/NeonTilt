#include "game.h"

// ---------------------------------------------------------------------------
// What the table is worth.
//   lanes     light the four lanes: multiplier up. Flippers move the lights.
//   T I L T   hit the four targets: the black hole opens.
//   hole      zero-g: no gravity, catch eight stars by tilting the watch.
//   8 stars   jackpot and two balls at once; targets are worth ten times more.
// ---------------------------------------------------------------------------
Game G;
char g_msg[24];
int g_msg_t, g_msg_len;

#define LANE_X (188 * ONE + ONE / 2)
#define LANE_Y (389 * ONE)
#define ZERO_S 25
#define EXTRA_AT 250000

void say(const char *s, int ticks) {
  strncpy(g_msg, s, sizeof(g_msg) - 1);
  g_msg_t = g_msg_len = ticks;
}

static void points(int32_t n, const Ball *b) {
  if (G.mode == MO_TITLE) return;
  G.score += n;
  if (b && n >= 250) popup(b->x >> 16, b->y >> 16, n);
  if (!G.extra && G.score >= EXTRA_AT) {
    G.extra = true;
    G.balls++;
    say("EXTRA BALL!", SEC(2));
    sfx(S_EXTRA);
    buzz(120);
  }
}

static void go(Mode m) { G.mode = m; G.t = 0; }

static void ball_ready(void) {
  bool multi = P.ball[0].on;
  Ball *b = &P.ball[multi ? 1 : 0];
  *b = (Ball){.x = LANE_X, .y = LANE_Y, .on = true};
  G.charge = 0;
  G.saver_armed = !multi;
  if (!multi) {
    G.skill = rnd(4);
    go(MO_READY);
    view_reset();
  }
}

static void field_reset(void) {
  memset(&P, 0, sizeof(P));
  P.gy = GRAVITY;
}

void rules_title(void) {
  field_reset();
  memset(&G, 0, sizeof(G));
  G.skill = -1;
  G.mult = 1;
  P.ball[0] = (Ball){.x = LANE_X, .y = LANE_Y, .vy = -ONE * 23 / 10, .on = true};
}

void rules_new_game(void) {
  field_reset();
  memset(&G, 0, sizeof(G));
  G.ball = 1;
  G.balls = g_save.kids ? 5 : 3;
  G.mult = 1;
#ifdef NEON_TEST
  P.hole_open = true;
  G.targets = 15;
#endif
  ball_ready();
  char b[24];
  snprintf(b, sizeof(b), "BALL %d", G.ball);
  say(b, SEC(1.5));
}

static Ball *lane_ball(void) {
  for (int i = 0; i < MAX_BALLS; i++) if (P.ball[i].on && ball_in_lane(&P.ball[i]) && P.ball[i].y > 380 * ONE) return &P.ball[i];
  return NULL;
}

static void launch(Ball *b, int power) {  // power 0..100; from 30 on it reaches the table
  b->vy = -(ONE * 17 / 10 + ONE * power / 115);
  sfx(S_LAUNCH);
  buzz(30);
  if (G.mode == MO_READY) go(MO_PLAY);
}

void rules_plunge(void) {
  Ball *b = lane_ball();
  if (b && G.mode != MO_TITLE) launch(b, G.charge < 20 ? 20 : G.charge);   // less does not reach the table
  G.charge = 0;
}

void rules_nudge(int dir) {
  if ((G.mode != MO_PLAY && G.mode != MO_ZERO) || G.dead_t) return;
  for (int i = 0; i < MAX_BALLS; i++) {
    if (!P.ball[i].on || ball_in_lane(&P.ball[i])) continue;
    P.ball[i].vx += dir * ONE * 6 / 10;
    P.ball[i].vy -= ONE * 3 / 10;
  }
  buzz(20);
  if (g_save.kids || G.mode == MO_ZERO) return;
  G.tilt_meter += 45;
  if (G.tilt_meter > 110) {
    G.tilt_meter = 0;
    G.dead_t = SEC(3);
    P.press[0] = P.press[1] = false;
    say("TILT", SEC(3));
    sfx(S_TILT);
    buzz(300);
  } else if (G.tilt_meter > 60) {
    say("DANGER", SEC(1));
    sfx(S_WARN);
  }
}

static void zero_end(bool all) {
  P.zero_g = false;
  P.stars = 0;
  G.targets = 0;
  go(MO_PLAY);
  G.save_t = SEC(6);
  P.ball[0].vx = P.ball[0].vy = 0;
  if (all) {
    points(50000, NULL);
    say("JACKPOT 50000!", SEC(2.5));
    sfx(S_JACKPOT);
    buzz(200);
    G.flash = 20;
    G.multi = true;
    G.auto_t = SEC(1.5);
    G.save_t = SEC(12);
    ball_ready();
  } else {
    say("GRAVITY BACK", SEC(1.5));
    sfx(S_BACK);
  }
}

void phys_event(Event e, int id, Ball *b, int force) {
  bool show = G.mode == MO_TITLE;   // the title screen plays by itself, in silence
  int x = b->x >> 16, y = b->y >> 16;
  #define SFX(s) do { if (!show) sfx(s); } while (0)
  switch (e) {
    case EV_WALL:
      if (force > ONE) SFX(S_WALL);
      break;
    case EV_BUMPER:
      G.bump_t[id] = 8;
      points(G.multi ? 500 : 100, NULL);
      G.bonus += 50;
      SFX(S_BUMP1 + id % 3);
      if (!show) buzz(12);
      spark((x + T->bump[id][0]) / 2, (y + T->bump[id][1]) / 2, 4, T->color[4]);
      break;
    case EV_SLING:
      G.sling_t[id] = 6;
      points(50, NULL);
      SFX(S_SLING);
      break;
    case EV_TARGET:
      G.target_t[id] = 10;
      points(G.multi ? 5000 : 500, b);
      G.bonus += 200;
      spark(x, y, 5, T->color[1]);
      if (G.targets >> id & 1 || P.hole_open || P.zero_g) { SFX(S_TARGET); break; }
      G.targets |= 1 << id;
      if (G.targets == 15) {
        P.hole_open = true;
        points(3000, NULL);
        if (!show) say("HOLE IS OPEN!", SEC(2));
        SFX(S_OPEN);
        G.flash = 10;
      } else {
        SFX(S_TARGET);
      }
      break;
    case EV_LANE:
      if (P.zero_g) break;
      if (G.skill >= 0) {
        if (id == G.skill) {
          points(5000, b);
          say("SKILL SHOT!", SEC(1.5));
          sfx(S_SKILL);
          G.flash = 8;
        }
        G.skill = -1;
      }
      points(250, NULL);
      SFX(S_LANE);
      G.lanes |= 1 << id;
      if (G.lanes == 15) {
        G.lanes = 0;
        points(3000, NULL);
        if (G.mult < 9) G.mult++;
        if (!show) {
          char m[24];
          snprintf(m, sizeof(m), "BONUS X%d", G.mult);
          say(m, SEC(1.5));
        }
        SFX(S_NEON);
        G.flash = 8;
      }
      break;
    case EV_SPIN:
      G.spin_v = (id ? -1 : 1) * clamp(force / 40, 600, 3500);
      break;
    case EV_ORBIT:
      if (!id || P.zero_g) break;
      points(1000, b);
      G.bonus += 300;
      SFX(S_ORBIT);
      break;
    case EV_HOLE:
      if (show || G.multi) break;
      P.hole_open = false;
      b->vx = b->vy = 0;
      go(MO_SUCK);
      say("ZERO-G!", SEC(2));
      sfx(S_ZERO);
      buzz(150);
      break;
    case EV_STAR: {
      P.stars &= ~(1 << id);
      points(2500, b);
      SFX(S_STAR);
      buzz(20);
      spark(T->star[id][0], T->star[id][1], 10, RGB(3, 3, 0));
      break;
    }
    case EV_DRAIN:
      b->on = false;
      break;
  }
}

static void ball_lost(void) {
  sfx(S_DRAIN);
  buzz(200);
  go(MO_LOST);
  g_msg_t = 0;
}

static void check_drain(void) {
  int on = P.ball[0].on + P.ball[1].on;
  if (G.save_t > 0 && on < (G.multi ? 2 : 1)) {   // saved: it comes back by itself
    Ball keep = P.ball[0].on ? P.ball[0] : P.ball[1];
    if (on && lane_ball()) return;                // one at a time in the lane
    P.ball[0] = keep;
    P.ball[1].on = false;
    Mode m = G.mode;
    int s = G.save_t;
    ball_ready();
    G.mode = m;
    G.saver_armed = false;
    G.save_t = s;
    G.skill = -1;
    G.auto_t = SEC(0.6);
    say("BALL SAVED", SEC(1.2));
    sfx(S_SAVED);
    return;
  }
  if (on == 1 && G.multi && !G.save_t) {
    if (!P.ball[0].on) { P.ball[0] = P.ball[1]; P.ball[1].on = false; }
    G.multi = false;
  }
  if (!on) { G.multi = false; ball_lost(); }
}

// The title screen shows a robot at play.
static void robot(void) {
  static int hold[2];
  for (int k = 0; k < 2; k++) {
    if (hold[k]) { if (--hold[k] == 0) P.press[k] = false; continue; }
    for (int i = 0; i < MAX_BALLS; i++) {
      int x = P.ball[i].x >> 16, y = P.ball[i].y >> 16, rel = k ? FLIP_PIVOT[1][0] - x : x - FLIP_PIVOT[0][0];
      if (P.ball[i].on && y > 355 && y < 390 && rel > 8 && rel < 34) { P.press[k] = true; hold[k] = 6; }
    }
  }
}

#ifdef NEON_TEST
// The robot plays whole games: it launches, flips, and in zero-g it tilts
// towards the nearest star. Called right after the real tilt was read.
void test_robot(void) {
  static Mode was;
  if (G.mode != was) APP_LOG(APP_LOG_LEVEL_INFO, "mode %d -> %d ball %d/%d score %ld stars %d multi %d", was, G.mode, G.ball, G.balls, (long)G.score, P.stars, G.multi);
  was = G.mode;
  if (G.mode == MO_READY && G.t > 30) { G.charge = 40 + rnd(60); rules_plunge(); }
  if (G.mode == MO_PLAY) { if (G.dead_t) P.press[0] = P.press[1] = false; else robot(); }
  if (G.mode != MO_ZERO) return;
  int bx = 0, by = 0, best = 1 << 30;
  for (int i = 0; i < 8; i++) {
    int dx = T->star[i][0] - (P.ball[0].x >> 16), dy = T->star[i][1] - (P.ball[0].y >> 16);
    if (P.stars >> i & 1 && dx * dx + dy * dy < best) { best = dx * dx + dy * dy; bx = dx; by = dy; }
  }
  int m = abs(bx) + abs(by) + 1;
  P.gx = GRAVITY * bx / m + rnd(200) - 100;
  P.gy = GRAVITY * by / m + rnd(200) - 100;
}
#endif

void rules_tick(void) {
  G.t++;
  for (int i = 0; i < 5; i++) if (G.bump_t[i]) G.bump_t[i]--;
  for (int i = 0; i < 4; i++) if (G.target_t[i]) G.target_t[i]--;
  for (int i = 0; i < 2; i++) if (G.sling_t[i]) G.sling_t[i]--;
  if (G.flash) G.flash--;
  if (g_msg_t) g_msg_t--;
  if (G.tilt_meter) G.tilt_meter--;
  if (G.dead_t) G.dead_t--;
  if (G.spin_v) {  // each half turn counts
    int a = G.spin_a;
    G.spin_a += G.spin_v * 3;
    if ((a >> 15) != (G.spin_a >> 15)) { points(100, NULL); if (G.mode != MO_TITLE) sfx(S_SPIN); }
    G.spin_v = G.spin_v * 31 / 32;
    if (abs(G.spin_v) < 250) G.spin_v = 0;
  }
  switch (G.mode) {
    case MO_TITLE:
    case MO_OPTIONS:
      robot();
      if (!P.ball[0].on || lane_ball()) {
        if (G.t > SEC(1)) P.ball[0] = (Ball){.x = LANE_X, .y = LANE_Y, .vy = -ONE * (22 + rnd(4)) / 10, .on = true};
        G.t = 0;
      }
      break;
    case MO_READY:
    case MO_PLAY:
      if (G.auto_t && --G.auto_t == 0) {
        Ball *b = lane_ball();
        if (b) launch(b, 70 + rnd(30));
      }
      if (G.saver_armed && P.ball[0].x < 170 * ONE) {
        G.saver_armed = false;
        G.save_t = g_save.kids ? SEC(25) : SEC(9);
      } else if (G.save_t) {
        G.save_t--;
      }
      if (G.mode == MO_PLAY) check_drain();
      break;
    case MO_SUCK:
      P.ball[0].x += (T->hole[0] * ONE - P.ball[0].x) / 4;
      P.ball[0].y += (T->hole[1] * ONE - P.ball[0].y) / 4;
      if (G.t > SEC(1.3)) {
        go(MO_ZERO);
        G.zero_t = g_save.kids ? SEC(ZERO_S + 15) : SEC(ZERO_S);
        P.zero_g = true;
        P.stars = 255;
        P.press[0] = P.press[1] = false;
        say("TILT THE WATCH", SEC(2));
      }
      break;
    case MO_ZERO:
      if (!P.stars) zero_end(true);
      else if (--G.zero_t <= 0) zero_end(false);
      else if (G.zero_t < SEC(5) && G.zero_t % SEC(1) == 0) sfx(S_SPIN);
      break;
    case MO_LOST: {
      if (G.t == SEC(0.8)) {
        char m[24];
        snprintf(m, sizeof(m), "BONUS %ld", (long)(G.bonus * G.mult));
        say(m, SEC(1.6));
        points(G.bonus * G.mult, NULL);
        G.bonus = 0;
      }
      if (G.t < SEC(2.4)) break;
      if (G.ball >= G.balls) {
        int32_t *h = &g_save.high[g_save.table][g_save.kids];
        G.new_high = G.score > *h;
        if (G.new_high) { *h = G.score; save_store(); }
        go(MO_OVER);
        sfx(G.new_high ? S_HIGH : S_OVER);
        break;
      }
      G.ball++;
      G.mult = 1;
      G.lanes = 0;
      G.tilt_meter = G.dead_t = 0;
      ball_ready();
      char m[24];
      if (G.ball == G.balls) strcpy(m, "LAST BALL"); else snprintf(m, sizeof(m), "BALL %d", G.ball);
      say(m, SEC(1.5));
      break;
    }
    default: break;
  }
}
