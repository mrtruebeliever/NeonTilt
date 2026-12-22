#pragma once
#include <pebble.h>

typedef enum {
  S_FLIP, S_WALL, S_SLING, S_BUMP1, S_BUMP2, S_BUMP3, S_SPIN, S_TARGET, S_LANE, S_ORBIT, S_LAUNCH, S_MENU,
  S_DRAIN, S_SAVED, S_WARN, S_NEON, S_OPEN, S_STAR, S_SKILL, S_TILT, S_ZERO, S_BACK, S_JACKPOT, S_EXTRA, S_OVER, S_HIGH, S_COUNT
} Sfx;

extern uint8_t g_volume;   // 0 off .. 3 loud
extern bool g_vibes;

void sfx(Sfx s);           // a small sound never cuts off a big one
void snd_stop(void);
void buzz(int ms);
