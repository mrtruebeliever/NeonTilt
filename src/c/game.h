#pragma once
#include "gfx.h"
#include "phys.h"
#include "snd.h"

#define TICK_MS 33
#define SEC(s) ((int)((s) * 1000 / TICK_MS))

typedef enum { MO_TITLE, MO_READY, MO_PLAY, MO_SUCK, MO_ZERO, MO_LOST, MO_OVER, MO_OPTIONS } Mode;

typedef struct {
  Mode mode;
  int t;                    // ticks in this mode
  bool paused;
  int32_t score, bonus;
  uint8_t ball, balls, mult;
  uint8_t lanes, targets;   // one bit per lit letter
  int8_t skill;             // lane that blinks at the launch, -1 = none
  bool extra, new_high;
  int save_t;               // ticks the ball saver still runs
  bool saver_armed;         // starts when the ball leaves the lane
  int tilt_meter, dead_t;   // nudging too much switches the flippers off
  int charge;               // plunger, 0..100
  int auto_t;               // launches by itself (saved ball, multiball)
  int zero_t;
  bool multi;
  // for the eye only
  uint8_t bump_t[5], sling_t[2], target_t[4];
  int spin_a, spin_v, flash;
  int8_t tilt_x, tilt_y;    // -100..100, how the watch is held
} Game;

typedef struct {
  uint8_t ver, volume, vibes, kids, swap, tilt;
  int32_t high[N_TABLES][2];  // normal, kids
  uint8_t table;
} Save;

extern Game G;
extern Save g_save;
extern int g_t;             // ticks since the start

// rules.c
void rules_title(void);
void rules_new_game(void);
void rules_tick(void);
void rules_nudge(int dir);
void rules_plunge(void);
void test_robot(void);                  // NEON_TEST only
void say(const char *s, int ticks);     // on the dot-matrix display
extern char g_msg[24];
extern int g_msg_t, g_msg_len;

// view.c
void view_load(void);                   // the pictures of table T
void view_deinit(void);
void view_tick(void);
void view_reset(void);
void view_draw(int option_row);
void spark(int x, int y, int n, col c);
void popup(int x, int y, int points);

// main.c
void save_store(void);
const char *option_text(int row);
#define N_OPTIONS 5
