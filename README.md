# Neon Tilt

A pinball machine for the Pebble Time 2 (emery) and the round Pebble Round 2
(gabbro), where you also steer the ball by tilting your watch. Four tables, each
with its own layout and high score:

- **Neon City**: two lanes up, three bumpers.
- **Deep Sea**: four bumpers in a diamond, two reefs with targets underneath.
- **Volcano**: a mountain in the middle, with the black hole in the crater.
- **Candy Land**: five bumpers, and sweets to bounce off.

DOWN on the title screen picks the next table.

![Neon Tilt](store/banner-720x320.png)

## Controls

| Button | What |
|---|---|
| **UP** / **DOWN** | left / right flipper (can be swapped in the options) |
| **SELECT** | hold = pull the spring, let go = launch |
| **BACK** | pause |
| **Tilt** | the ball leans along; how you hold the watch at launch is "straight" |
| **Short jerk** | nudges the table. Too often in a row: TILT, no flippers for 3 seconds |

Touch works too: each half of the screen is a flipper, and holding pulls the
spring.

## Gameplay

- **The four letters at the top** (NEON, DEEP, FIRE, YUMM): roll through the four
  lanes and the bonus goes times 2, 3 and so on. The flippers shift the lights. The
  lane that flashes at launch is the skill shot.
- **T I L T:** hit the four targets on the sides and the black hole opens.
- **Zero-G:** inside the hole gravity is gone. Tilt the watch and catch eight stars
  before time runs out.
- **All eight:** jackpot, and two balls at once; the targets are then worth ten
  times as much.
- Extra ball at 250,000 points.
- **Options** (UP on the title screen): normal or **KIDS** (slower, five balls,
  longer ball saver, never TILT), tilt strength, sound, vibration, swap flippers.

The game was tried on a Pebble Time 2. The Pebble Round 2 version has only been
tested in the emulator; that watch has no speaker, so it is silent there.

## Building

```sh
pebble build
python3 tools/release.py               # build/NeonTilt-release.pbw, for the store
NEON_MUTE=1 pebble build               # for the emulator, which has no speaker
NEON_MUTE=1 NEON_TEST=1 pebble build   # a robot plays, and the black hole is open
NEON_PERF=1 pebble build               # logs the drawing time per frame
python3 tools/gen_table.py             # tables: collisions and pictures from one description
gcc -O2 -Isrc/c tools/sim.c src/c/phys.c -lm -o /tmp/sim && /tmp/sim 1500 0   # 1500 balls on table 0
```

Always build a release without those flags.

More pictures and the store text are in [store/](store/). Dutch version of this
page: [README.nl.md](README.nl.md).

## License

MIT, see [LICENSE](LICENSE).
