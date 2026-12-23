#pragma once
#include <stdbool.h>
#include <stdint.h>

// Shared by all tables; tools/gen_table.py uses the same numbers.
#define TW 200
#define TH 420
#define BALL_R 5
#define BUMPER_R 13
#define WALL_RAD 384          // Q8
#define FLIP_RAD 896          // Q8
#define FLIP_LEN 29
#define FLIP_N 14
#define FLIP_OMEGA 4575       // 4 degrees per substep, Q16 rad
#define FIELD_Y 296
#define N_TABLES 4
enum { M_WALL, M_LANE, M_GATE, M_POST, M_TARGET, M_SLING };

// a and len in 1/16 px, u = unit direction * 4096, the box in px holds
// everything a ball could touch
typedef struct { int16_t ax, ay, ux, uy, len, x0, y0, x1, y1; uint8_t mat, id; } Seg;

typedef struct {
  const char *name, *word;  // word: the letters in the four lanes
  const Seg *seg;
  uint8_t n_seg, n_bump;
  int16_t bump[5][2], hole[2], star[8][2];
  int16_t target[4][6];     // from, to, and where the letter is painted
  uint8_t color[5];         // main, accent, dim, unlit letter, highlight
} Table;

extern const Table TABLE[N_TABLES];
extern const Table *T;      // the one being played
extern const int16_t FLIP_DIR[FLIP_N + 1][2];
static const int16_t FLIP_PIVOT[2][2] = {{58, 374}, {127, 374}};
static const int16_t LANE_POS[4][2] = {{59, 54}, {81, 54}, {103, 54}, {125, 54}};

// Ball physics in whole numbers, without anything from the Pebble SDK, so the
// same code runs in tools/sim.c on a computer.
// Positions are Q16 pixels, speeds Q16 pixels per substep. One second is
// SUBSTEPS_PER_S substeps.
#define ONE 65536
#define SUBSTEPS_PER_S 240
#define MAX_BALLS 2

typedef struct {
  int32_t x, y, vx, vy;
  bool on;
  uint16_t slow;            // substeps without real movement
} Ball;

typedef enum { EV_BUMPER, EV_SLING, EV_TARGET, EV_WALL, EV_LANE, EV_SPIN, EV_ORBIT, EV_DRAIN, EV_HOLE, EV_STAR } Event;

typedef struct {
  Ball ball[MAX_BALLS];
  uint8_t flip[2];          // 0 = rest .. FLIP_N = up
  bool press[2];
  int32_t gx, gy;           // pull per substep, Q16
  bool zero_g;              // no drain, soft walls
  bool hole_open;
  bool hole_shut;           // open, but it does not pull: multiball
  uint8_t stars;            // one bit per star still to collect
} Phys;

extern Phys P;
extern void phys_event(Event e, int id, Ball *b, int force);  // force: Q16 speed

void phys_step(void);
bool ball_in_lane(const Ball *b);   // on or above the plunger
#define GRAVITY 296                 // 260 px/s2
