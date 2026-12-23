#include "snd.h"
#include "player.h"

// Pitches stay at A4 (69) and up: a watch speaker barely moves air below
// about 400 Hz. NEON_MUTE=1 pebble build never touches the speaker, for the
// emulator, which has none.

uint8_t g_volume = 2;
bool g_vibes = true;

#define SI SpeakerWaveformSine
#define SQ SpeakerWaveformSquare
#define TR SpeakerWaveformTriangle
#define SW SpeakerWaveformSawtooth
#define A(name, ...) static const SpeakerNote name[] = {__VA_ARGS__}

A(FLIP, {74, SQ, 8, 45, 0});
A(WALL, {81, SI, 8, 25, 0});
A(SLING, {86, SW, 18, 80, 0}, {93, SW, 26, 70, 0});
A(BUMP1, {84, SQ, 22, 90, 0}, {96, SQ, 40, 70, 0});
A(BUMP2, {88, SQ, 22, 90, 0}, {100, SQ, 40, 70, 0});
A(BUMP3, {91, SQ, 22, 90, 0}, {103, SQ, 40, 70, 0});
A(SPIN, {98, SQ, 9, 50, 0});
A(TARGET, {79, SQ, 35, 90, 0}, {86, SQ, 60, 80, 0});
A(LANE, {88, TR, 45, 90, 0}, {93, TR, 70, 80, 0});
A(ORBIT, {76, SW, 25, 70, 0}, {81, SW, 25, 70, 0}, {86, SW, 25, 75, 0}, {91, SW, 25, 80, 0}, {96, SW, 60, 70, 0});
A(LAUNCH, {72, SW, 20, 80, 0}, {77, SW, 20, 80, 0}, {82, SW, 20, 80, 0}, {87, SW, 20, 80, 0}, {92, SW, 20, 70, 0}, {97, SW, 40, 50, 0});
A(MENU, {84, SQ, 30, 60, 0});
A(DRAIN, {81, TR, 90, 90, 0}, {76, TR, 90, 90, 0}, {72, TR, 90, 90, 0}, {69, TR, 260, 80, 0});
A(SAVED, {76, SQ, 60, 80, 0}, {81, SQ, 60, 80, 0}, {76, SQ, 60, 80, 0}, {88, SQ, 140, 80, 0});
A(WARN, {70, SW, 90, 100, 0}, {0, SI, 40, 0, 0}, {70, SW, 90, 100, 0});
A(NEON, {81, SQ, 60, 80, 0}, {84, SQ, 60, 80, 0}, {88, SQ, 60, 80, 0}, {93, SQ, 60, 85, 0}, {88, SQ, 60, 80, 0}, {93, SQ, 180, 90, 0});
A(OPENS, {69, TR, 70, 80, 0}, {75, TR, 70, 85, 0}, {81, TR, 70, 90, 0}, {87, TR, 70, 90, 0}, {93, TR, 220, 90, 0});
A(STARS, {91, SQ, 45, 80, 0}, {96, SQ, 45, 80, 0}, {103, SQ, 90, 70, 0});
A(SKILL, {84, SQ, 60, 85, 0}, {91, SQ, 60, 85, 0}, {96, SQ, 60, 85, 0}, {103, SQ, 200, 80, 0});
A(TILTS, {72, SW, 160, 100, 0}, {71, SW, 160, 100, 0}, {70, SW, 160, 100, 0}, {69, SW, 420, 100, 0});
A(ZERO, {100, SI, 60, 80, 0}, {97, SI, 60, 80, 0}, {94, SI, 60, 80, 0}, {91, SI, 60, 80, 0}, {88, SI, 60, 80, 0}, {85, SI, 60, 80, 0},
  {82, SI, 60, 80, 0}, {79, SI, 60, 80, 0}, {76, SI, 60, 80, 0}, {0, SI, 90, 0, 0}, {81, TR, 120, 80, 0}, {88, TR, 120, 80, 0}, {93, TR, 320, 80, 0});
A(BACKS, {93, SW, 50, 70, 0}, {86, SW, 50, 70, 0}, {79, SW, 50, 80, 0}, {72, SW, 160, 90, 0});
A(JACKPOT, {84, SQ, 70, 90, 0}, {88, SQ, 70, 90, 0}, {91, SQ, 70, 90, 0}, {96, SQ, 70, 90, 0}, {91, SQ, 70, 90, 0}, {96, SQ, 70, 90, 0},
  {100, SQ, 70, 95, 0}, {96, SQ, 70, 90, 0}, {100, SQ, 70, 95, 0}, {103, SQ, 380, 95, 0});
A(EXTRA, {88, SQ, 80, 90, 0}, {0, SQ, 30, 0, 0}, {88, SQ, 80, 90, 0}, {0, SQ, 30, 0, 0}, {88, SQ, 80, 90, 0}, {96, SQ, 300, 90, 0});
A(OVER, {81, SQ, 160, 80, 0}, {79, SQ, 160, 80, 0}, {76, SQ, 160, 80, 0}, {72, SQ, 160, 80, 0}, {74, SQ, 160, 80, 0}, {69, SQ, 480, 80, 0});
A(HIGH, {76, SQ, 100, 85, 0}, {76, SQ, 50, 85, 0}, {76, SQ, 50, 85, 0}, {81, SQ, 150, 90, 0}, {76, SQ, 100, 85, 0}, {81, SQ, 100, 90, 0},
  {85, SQ, 150, 90, 0}, {81, SQ, 100, 90, 0}, {85, SQ, 100, 90, 0}, {88, SQ, 480, 95, 0});

typedef struct { const SpeakerNote *n; uint8_t count, level; } Def;
#define D(a, level) {a, ARRAY_LENGTH(a), level}
static const Def DEFS[S_COUNT] = {
  [S_FLIP] = D(FLIP, 0), [S_WALL] = D(WALL, 0), [S_SLING] = D(SLING, 1), [S_BUMP1] = D(BUMP1, 1), [S_BUMP2] = D(BUMP2, 1),
  [S_BUMP3] = D(BUMP3, 1), [S_SPIN] = D(SPIN, 0), [S_TARGET] = D(TARGET, 1), [S_LANE] = D(LANE, 1), [S_ORBIT] = D(ORBIT, 1),
  [S_LAUNCH] = D(LAUNCH, 1), [S_MENU] = D(MENU, 1), [S_DRAIN] = D(DRAIN, 3), [S_SAVED] = D(SAVED, 2), [S_WARN] = D(WARN, 2),
  [S_NEON] = D(NEON, 2), [S_OPEN] = D(OPENS, 2), [S_STAR] = D(STARS, 1), [S_SKILL] = D(SKILL, 2), [S_TILT] = D(TILTS, 3),
  [S_ZERO] = D(ZERO, 3), [S_BACK] = D(BACKS, 3), [S_JACKPOT] = D(JACKPOT, 3), [S_EXTRA] = D(EXTRA, 3), [S_OVER] = D(OVER, 3),
  [S_HIGH] = D(HIGH, 3),
};

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static uint32_t s_until;
static uint8_t s_level;

static bool enabled(void) {
#ifdef NEON_MUTE
  return false;
#else
  return g_volume && !quiet_time_is_active() && !speaker_is_muted();
#endif
}

void sfx(Sfx s) {
  static const uint8_t V[4] = {0, 28, 56, 80};
  const Def *d = &DEFS[s];
  uint32_t now = now_ms();
  if (!enabled()) return;
  if ((int32_t)(s_until - now) > 0 && d->level < s_level) return;
  uint32_t len = 0;
  for (int i = 0; i < d->count; i++) len += d->n[i].duration_ms;
  s_until = now + len;
  s_level = d->level;
  player_notes(d->n, d->count, V[g_volume & 3], V[g_volume & 3], 1);
}

void snd_stop(void) {
  s_until = now_ms();
  player_stop();
}

void buzz(int ms) {
  if (!g_vibes || quiet_time_is_active()) return;
  static uint32_t seg[1];
  seg[0] = ms;
  vibes_enqueue_custom_pattern((VibePattern){.durations = seg, .num_segments = 1});
}
