// Plays thousands of balls without a watch, to find stuck balls, holes in the
// walls and a fair difficulty.   gcc -O2 -fsanitize=undefined -Isrc/c tools/sim.c src/c/phys.c -lm -o /tmp/sim && /tmp/sim 1500 0   (balls, table)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "phys.h"
static long n[16], tgt[4], lane[4], hole_hits; static int drained, dx_[8];
void phys_event(Event e, int id, Ball *b, int f) {
  (void)f; n[e]++;
  if (e == EV_DRAIN) { b->on = false; drained = 1; int x = b->x >> 16; dx_[x < 24 ? 0 : x > 161 ? 2 : 1]++; }
  if (e == EV_TARGET) tgt[id]++;
  if (e == EV_LANE) lane[id]++;
  if (e == EV_HOLE) { hole_hits++; P.hole_open = false; }
  if (e == EV_STAR) P.stars &= ~(1 << id);
}
static void launch(int power) { memset(&P, 0, sizeof P); P.gy = GRAVITY; P.ball[0] = (Ball){.x = 188 * ONE + ONE / 2, .y = 389 * ONE, .vy = -power, .on = true}; }
int main(int argc, char **argv) {
  int balls = argc > 1 ? atoi(argv[1]) : 3000;
  T = &TABLE[argc > 2 ? atoi(argv[2]) : 0]; printf("%s\n", T->name);
  for (int pw = 10; pw <= 26; pw += 2) {
    launch(ONE * pw / 10); int top = 999, t = 0;
    for (; t < 240 * 4 && !drained; t++) { phys_step(); int y = P.ball[0].y >> 16; if (y < top) top = y; if (P.ball[0].x < 178 * ONE) break; }
    printf("plunger %.1f: top y=%d, %s after %.2f s\n", pw / 10., top, P.ball[0].x < 178 * ONE ? "on the table" : "back in the lane", t / 240.); drained = 0;
  }
  for (int bot = 0; bot < 3; bot++) {  // 0: does nothing, 1: flips, 2: flips and tilts
    memset(n, 0, sizeof n); memset(tgt, 0, sizeof tgt); memset(lane, 0, sizeof lane); memset(dx_, 0, sizeof dx_); hole_hits = 0;
    long total = 0, stuck = 0, out = 0, vmax = 0; int longest = 0, shorts = 0, toplane = 0;
    for (int i = 0; i < balls; i++) {
      srand(i * 77 + bot); launch(ONE * (200 + rand() % 60) / 100); drained = 0; P.hole_open = i & 1;
      int t = 0, still = 0, hold[2] = {0, 0}; int32_t lx = 0, ly = 0; int up = 0;
      for (; !drained && t < 240 * 300; t++) {
        Ball *b = &P.ball[0]; int x = b->x >> 16, y = b->y >> 16;
        if (bot) for (int k = 0; k < 2; k++) {
          int rel = k ? 127 - x : x - 58;
          if (hold[k]) { if (--hold[k] == 0) P.press[k] = false; }
          else if (y > 366 && y < 392 && rel > 8 && rel < 34 && b->vy > -ONE / 4 && rand() % 9 == 0) { P.press[k] = true; hold[k] = 40; }
        }
        P.gx = bot == 2 ? (y > 250 ? (x < 40 || (x > 92 && x < 112) ? 1 : x > 145 || x > 72 ? -1 : 0) * GRAVITY / 2 : (rand() % 3 - 1) * GRAVITY / 2) : 0;
        phys_step();
        if (y < 70 && !up) { up = 1; toplane++; } if (y > 200) up = 0;
        long v = labs((long)b->vx) + labs((long)b->vy); if (v > vmax) vmax = v;
        if (x < 1 || x > 199 || y < 1) { out++; printf("OUT bot %d ball %d at %d,%d\n", bot, i, x, y); break; }
        if (labs((long)b->x - lx) + labs((long)b->y - ly) < ONE * 3) { if (++still > 240 * 6) { stuck++; if (stuck < 5) printf("STUCK bot %d ball %d at %d,%d v %d,%d\n", bot, i, x, y, b->vx, b->vy); break; } } else { still = 0; lx = b->x; ly = b->y; }
      }
      total += t; if (t > longest) longest = t; if (t < 240 * 6) shorts++;
    }
    printf("\nbot %d: %d balls, average %.1f s, longest %.0f s, under 6 s: %d%%, stuck %ld, outside %ld, vmax %.2f, to the top %.1fx\n", bot, balls, total / 240. / balls, longest / 240., shorts * 100 / balls, stuck, out, vmax / 65536., (double)toplane / balls);
    printf("  per ball: bumper %.1f sling %.1f target %.2f (%ld %ld %ld %ld) lane %.1f (%ld %ld %ld %ld) spin %.2f orbit %.2f hole %.2f; drains left %d middle %d right %d\n",
      (double)n[EV_BUMPER] / balls, (double)n[EV_SLING] / balls, (double)n[EV_TARGET] / balls, tgt[0], tgt[1], tgt[2], tgt[3], (double)n[EV_LANE] / balls, lane[0], lane[1], lane[2], lane[3],
      (double)n[EV_SPIN] / balls, (double)n[EV_ORBIT] / balls, hole_hits / (balls / 2.), dx_[0], dx_[1], dx_[2]);
  }
  // zero-g: a player who always tilts towards the nearest star
  int done = 0, missed[8] = {0}; double sum = 0;
  for (int i = 0; i < 200; i++) {
    srand(i); launch(0); P.zero_g = true; P.gy = 0; P.stars = 255; P.ball[0].x = T->hole[0] * ONE; P.ball[0].y = (T->hole[1] + i % 20) * ONE;
    int t = 0, bored = 0; long near = 1 << 30; int rx = 0, ry = 0, last = P.stars;
    for (; t < 240 * 60 && P.stars; t++) {
      int bx = 0, by = 0; long bd = 1 << 30;
      for (int k = 0; k < 8; k++) if (P.stars >> k & 1) { long dx = T->star[k][0] - (P.ball[0].x >> 16), dy = T->star[k][1] - (P.ball[0].y >> 16), d = dx * dx + dy * dy; if (d < bd) { bd = d; bx = dx; by = dy; } }
      int m = abs(bx) + abs(by) + 1; P.gx = GRAVITY * bx / m; P.gy = GRAVITY * by / m;
      // not getting closer for a second: something is in the way, wander off for a while
      if (P.stars != last || bd < near - 9) { near = bd; last = P.stars; if (bored < 240) bored = 0; }
      if (++bored == 240) { rx = rand() % 3 - 1; ry = rand() % 3 - 1; }
      if (bored >= 240) { P.gx = rx * GRAVITY; P.gy = ry * GRAVITY; }
      if (bored > 240 + 200) { bored = 0; near = 1 << 30; }
      phys_step();
    }
    for (int k = 0; k < 8; k++) missed[k] += P.stars >> k & 1;
    if (!P.stars) { done++; sum += t / 240.; }
  }
  printf("\nzero-g: all stars in %d of 200 runs, average %.1f s, missed:", done, sum / (done ? done : 1));
  for (int k = 0; k < 8; k++) printf(" %d", missed[k]);
  printf("\n");
}
