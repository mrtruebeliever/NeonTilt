#include "phys.h"
#include <stdlib.h>
#include <string.h>
#include "tables.h"

Phys P;
const Table *T = &TABLE[0];

#define MAX_V (ONE * 27 / 10)       // half a ball per substep: nothing can be skipped

static int32_t root(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 30;
  while (bit > v) bit >>= 2;
  for (; bit; bit >>= 2) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
  }
  return r;
}

// (nx, ny) is Q12 and points at the ball, depth is Q8, bounce is Q8, (sx, sy)
// is the speed of the surface. Returns the speed of the hit, 0 if moving away.
static int32_t resolve(Ball *b, int32_t nx, int32_t ny, int32_t depth, int bounce, int32_t sx, int32_t sy) {
  b->x += (nx * depth >> 12) * 256;
  b->y += (ny * depth >> 12) * 256;
  int32_t vn = (((b->vx - sx) >> 4) * nx + ((b->vy - sy) >> 4) * ny) >> 8;
  if (vn >= 0) return 0;
  if (vn > -ONE / 10) bounce = 0;   // come to rest instead of trembling
  int32_t j = vn + (vn >> 8) * bounce;
  b->vx -= (j >> 4) * nx >> 8;
  b->vy -= (j >> 4) * ny >> 8;
  return -vn;
}

// Ball against a round surface point (cx, cy in Q8) at distance r (Q8).
static bool near_point(const Ball *b, int32_t cx, int32_t cy, int32_t r, int32_t *nx, int32_t *ny, int32_t *depth) {
  int32_t dx = (b->x >> 8) - cx, dy = (b->y >> 8) - cy;
  if (abs(dx) >= r || abs(dy) >= r) return false;
  int32_t d2 = dx * dx + dy * dy;
  if (d2 >= r * r) return false;
  int32_t d = root(d2);
  if (d < 8) { *nx = 0; *ny = -4096; *depth = r; return true; }
  *nx = dx * 4096 / d;
  *ny = dy * 4096 / d;
  *depth = r - d;
  return true;
}

static void kick(Ball *b, int32_t nx, int32_t ny, int32_t speed) {
  int32_t vn = ((b->vx >> 4) * nx + (b->vy >> 4) * ny) >> 8;
  if (vn < speed) {
    b->vx += ((speed - vn) >> 4) * nx >> 8;
    b->vy += ((speed - vn) >> 4) * ny >> 8;
  }
}

static void hit_segments(Ball *b) {
  static const uint8_t BOUNCE[] = {[M_WALL] = 90, [M_LANE] = 60, [M_GATE] = 60, [M_POST] = 110, [M_TARGET] = 120, [M_SLING] = 130};
  int px = b->x >> 16, py = b->y >> 16;
  for (int i = 0; i < T->n_seg; i++) {
    const Seg *s = &T->seg[i];
    if (px < s->x0 || px > s->x1 || py < s->y0 || py > s->y1) continue;
    int32_t rx = (b->x >> 8) - s->ax * 16, ry = (b->y >> 8) - s->ay * 16;
    if (s->mat == M_GATE) {
      // one way: only for a ball that is wholly on the playfield side
      int32_t side = (ry * s->ux - rx * s->uy) >> 12;
      if (side > 0) continue;
    }
    int32_t t = (rx * s->ux + ry * s->uy) >> 12;
    if (t < 0) t = 0;
    if (t > s->len * 16) t = s->len * 16;
    int32_t nx, ny, depth;
    if (!near_point(b, s->ax * 16 + (s->ux * t >> 12), s->ay * 16 + (s->uy * t >> 12), BALL_R * 256 + WALL_RAD, &nx, &ny, &depth)) continue;
    if (s->mat == M_GATE && (((b->vx >> 4) * nx + (b->vy >> 4) * ny) >> 8) >= 0) continue;
    int32_t f = resolve(b, nx, ny, depth, P.zero_g ? 150 : BOUNCE[s->mat], 0, 0);
    if (!f) continue;
    if (s->mat == M_SLING && f > ONE / 5 && !P.zero_g) {
      kick(b, nx, ny, ONE * 13 / 10);
      b->vy += (rand() % 5 - 3) * ONE / 16;   // never the same way twice, or it could go on forever
      phys_event(EV_SLING, s->id, b, f);
    } else if (s->mat == M_TARGET && f > ONE / 6) {
      phys_event(EV_TARGET, s->id, b, f);
    } else if (f > ONE / 2) {
      phys_event(EV_WALL, 0, b, f);
    }
  }
}

static void hit_flippers(Ball *b, const int8_t *moving) {
  if (b->y < (FLIP_PIVOT[0][1] - 36) * ONE) return;
  for (int k = 0; k < 2; k++) {
    int32_t ux = FLIP_DIR[P.flip[k]][0], uy = FLIP_DIR[P.flip[k]][1];
    if (k) ux = -ux;
    int32_t ox = FLIP_PIVOT[k][0] * 256, oy = FLIP_PIVOT[k][1] * 256;
    int32_t rx = (b->x >> 8) - ox, ry = (b->y >> 8) - oy;
    if (abs(rx) > 45 * 256 || abs(ry) > 45 * 256) continue;
    int32_t t = (rx * ux + ry * uy) >> 12;
    if (t < 0) t = 0;
    if (t > FLIP_LEN * 256) t = FLIP_LEN * 256;
    int32_t cx = ux * t >> 12, cy = uy * t >> 12, nx, ny, depth;
    if (!near_point(b, ox + cx, oy + cy, BALL_R * 256 + FLIP_RAD, &nx, &ny, &depth)) continue;
    // turning speed: the left flipper goes up against the clock, the right one with it
    int32_t w = moving[k] * FLIP_OMEGA * (k ? 1 : -1);
    resolve(b, nx, ny, depth, moving[k] ? 80 : 70, -(w * (cy / 16) / 16), w * (cx / 16) / 16);
  }
}

static bool passes(int32_t from, int32_t to, int line) {
  return (from < line * ONE) != (to < line * ONE);
}

bool ball_in_lane(const Ball *b) { return b->x > 182 * ONE && b->y > 96 * ONE; }

static void sensors(Ball *b, int32_t oy) {
  int px = b->x >> 16, py = b->y >> 16;
  if (passes(oy, b->y, 54)) {
    for (int i = 0; i < 4; i++) if (abs(px - LANE_POS[i][0]) < 11) phys_event(EV_LANE, i, b, 0);
  }
  if (passes(oy, b->y, 140) && px < 26) phys_event(EV_SPIN, b->vy < 0, b, abs(b->vy));
  if (passes(oy, b->y, 140) && px > 159 && px < 181) phys_event(EV_ORBIT, b->vy < 0, b, abs(b->vy));
  if (P.hole_open && !P.hole_shut && !P.zero_g) {
    int32_t dx = T->hole[0] - px, dy = T->hole[1] - py, d2 = dx * dx + dy * dy;
    if (d2 < 40 * 40) {  // it pulls
      b->vx += dx * 60;
      b->vy += dy * 60;
      if (d2 < 9 * 9) phys_event(EV_HOLE, 0, b, 0);
    }
  }
  if (P.stars) {
    for (int i = 0; i < 8; i++) {
      if (P.stars >> i & 1 && abs(px - T->star[i][0]) < 12 && abs(py - T->star[i][1]) < 12) phys_event(EV_STAR, i, b, 0);
    }
  }
  if (py > TH + 6) phys_event(EV_DRAIN, 0, b, 0);
}

static void step_ball(Ball *b, const int8_t *moving) {
  int32_t oy = b->y;
  b->vx += P.gx;
  b->vy += P.gy;
  int drag = P.zero_g ? 8 : 11;
  b->vx -= b->vx >> drag;
  b->vy -= b->vy >> drag;
  int32_t v2 = (b->vx >> 8) * (b->vx >> 8) + (b->vy >> 8) * (b->vy >> 8), m = MAX_V >> 8;
  if (v2 > m * m) {
    int32_t v = root(v2);
    b->vx = (b->vx >> 8) * m / v * 256;
    b->vy = (b->vy >> 8) * m / v * 256;
  }
  b->x += b->vx;
  b->y += b->vy;
  hit_segments(b);
  for (int i = 0; i < T->n_bump; i++) {
    int32_t nx, ny, depth;
    if (!near_point(b, T->bump[i][0] * 256, T->bump[i][1] * 256, (BUMPER_R + BALL_R) * 256, &nx, &ny, &depth)) continue;
    int32_t f = resolve(b, nx, ny, depth, 128, 0, 0);
    kick(b, nx, ny, P.zero_g ? ONE / 2 : ONE * 3 / 2);
    if (f) phys_event(EV_BUMPER, i, b, f);
  }
  hit_flippers(b, moving);
  if (P.zero_g) {  // force fields: across the bottom and in front of the lane
    if (b->y > (FIELD_Y - BALL_R) * ONE) { b->y = (FIELD_Y - BALL_R) * ONE; if (b->vy > 0) b->vy = -b->vy / 2; }
  }
  // a ball can balance on a post: help it off
  if (abs(b->vx) + abs(b->vy) < ONE / 24) {
    if (++b->slow > SUBSTEPS_PER_S * 3 / 2 && !P.zero_g && !P.press[0] && !P.press[1] && !ball_in_lane(b)) {
      b->vx += (rand() & 1 ? 1 : -1) * ONE / 3;
      b->vy -= ONE / 4;
      b->slow = 0;
    }
  } else {
    b->slow = 0;
  }
  sensors(b, oy);
}

void phys_step(void) {
  int8_t moving[2] = {0, 0};
  for (int k = 0; k < 2; k++) {
    if (P.press[k] && P.flip[k] < FLIP_N) { P.flip[k]++; moving[k] = 1; }
    else if (!P.press[k] && P.flip[k] > 0) { P.flip[k]--; moving[k] = -1; }
  }
  for (int i = 0; i < MAX_BALLS; i++) if (P.ball[i].on) step_ball(&P.ball[i], moving);
  Ball *a = &P.ball[0], *c = &P.ball[1];
  if (a->on && c->on) {  // ball against ball: swap the speed along the line between them
    int32_t nx, ny, depth;
    if (near_point(a, c->x >> 8, c->y >> 8, BALL_R * 512, &nx, &ny, &depth)) {
      int32_t vn = (((a->vx - c->vx) >> 4) * nx + ((a->vy - c->vy) >> 4) * ny) >> 8;
      int32_t mx = (nx * depth >> 13) * 256, my = (ny * depth >> 13) * 256;
      a->x += mx; a->y += my; c->x -= mx; c->y -= my;
      if (vn < 0) {
        int32_t jx = (vn >> 4) * nx >> 8, jy = (vn >> 4) * ny >> 8;
        a->vx -= jx; a->vy -= jy; c->vx += jx; c->vy += jy;
      }
    }
  }
}
