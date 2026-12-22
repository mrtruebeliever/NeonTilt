#!/usr/bin/env python3
"""The four tables. One description per table gives both the collision data
(src/c/tables.h) and the picture (resources/images/t<n>_*.png), so they can never
disagree. Coordinates are pixels, y down.

  python3 tools/gen_table.py            PREVIEW=out.png shows all four side by side
"""
import math, os
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TW, TH = 200, 420
MID = 92.5                      # mirror axis of the playfield (the launch lane is outside)
BALL_R, WALL_R, BUMPER_R = 5, 1.5, 13
FLIP = [(58, 374), (127, 374)]
FLIP_LEN, FLIP_R, FLIP_REST, FLIP_UP, FLIP_N = 29, 3.5, 28, -28, 14
FIELD_Y = 296                   # the force field that closes the bottom in zero-g
LANES = [48 + 22 * i for i in range(5)]
SL = [(40, 304), (40, 338), (62, 354)]
MATS = ['WALL', 'LANE', 'GATE', 'POST', 'TARGET', 'SLING']
K = (0, 0, 0); W3 = (3, 3, 3)

def arc(cx, cy, r, a0, a1, n):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
def mir(p): return [(2 * MID - x, y) for x, y in p]

Y, X = np.mgrid[0:TH, 0:TW].astype(float)
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])[Y.astype(int) & 3, X.astype(int) & 3] / 16

class Table:
    def __init__(s, name, word, hole, bumpers, stars, wall, lane, sling, colors):
        s.name, s.word, s.hole, s.bumpers, s.stars = name, word, hole, bumpers, stars
        s.neon = {'WALL': wall, 'LANE': wall, 'POST': lane, 'SLING': sling}; s.colors = colors
        s.segs = []; s.targets = []; s.im = np.zeros((TH, TW, 3), int)
        # the cabinet is the same everywhere: wall, arched top, launch lane, gates, lanes, slingshots
        s.poly([(4, 440), (4, 84)] + arc(84, 84, 80, 180, 270, 12)[1:] + arc(116, 84, 80, 270, 360, 12) + [(196, 396), (181, 396)])
        s.poly([(181, 92), (181, 440)], 'LANE')
        s.poly([(181, 92), (185.3, 44)], 'GATE')      # lets a ball out of the lane, not back in
        s.poly([(11, 50), (31, 90)], 'GATE')          # out of the left orbit; a launch drops into the lanes
        for x in LANES: s.poly([(x, 45), (x, 63)], 'POST')
        for k, f in enumerate((lambda p: p, mir)):
            t = f(SL); s.poly(t); s.poly([t[2], t[0]], 'SLING', k); s.poly(f([(20, 314), (20, 349), (56, 371)]))
    def poly(s, pts, mat='WALL', i=0):
        for a, b in zip(pts, pts[1:]): s.segs.append((*a, *b, mat, i))
    def both(s, pts, mat='WALL'): s.poly(pts, mat); s.poly(mir(pts), mat)
    def target(s, a, b, letter):                       # the ball comes from the side of the letter
        s.segs.append((*a, *b, 'TARGET', len(s.targets))); s.targets.append((a, b, letter))
    def targets_both(s, *t):                           # T, I on the left; L, T mirrored on the right
        for a, b, l in t: s.target(a, b, l)
        for a, b, l in t: s.target(*mir([a, b, l]))
    def put(s, mask, c): s.im[mask] = c
    def shade(s, v, *cols):                            # dithered steps: v 0..1 runs through cols
        i = np.clip(np.floor(np.clip(v, 0, 1) * (len(cols) - 1) + BAYER * .999), 0, len(cols) - 1).astype(int)
        s.im[:] = np.array(cols)[i]
    def inside(s, p):
        q = [(b[0] - a[0]) * (Y - a[1]) - (b[1] - a[1]) * (X - a[0]) for a, b in zip(p, p[1:] + p[:1])]
        return np.all([v >= 0 for v in q], 0) | np.all([v <= 0 for v in q], 0)

    def finish(s):
        lane = (X > 181) & (Y > 90); s.put(lane, K)
        g = s.neon['WALL'][2]
        for y0 in range(120, 380, 26): s.put(lane & (abs(Y - y0 - abs(X - 188.5)) < 1.2) & (abs(X - 188.5) < 5), g)
        s.put((X > 196) | (X < 4) | (Y < 4) | ((Y < 84) & (((X < 84) & (np.hypot(X - 84, Y - 84) > 80)) | ((X > 116) & (np.hypot(X - 116, Y - 84) > 80)))), K)
        for p in (SL, mir(SL)): s.put(s.inside(p), K); s.put(s.inside(p) & ((X + Y) % 6 < 2), s.neon['SLING'][2])
        best = np.full(X.shape, 1e9); which = np.zeros(X.shape, int); names = list(s.neon)
        for ax, ay, bx, by, mat, i in s.segs:
            if mat not in s.neon: continue
            l2 = (bx - ax) ** 2 + (by - ay) ** 2; t = np.clip(((X - ax) * (bx - ax) + (Y - ay) * (by - ay)) / l2, 0, 1)
            d = np.hypot(X - ax - t * (bx - ax), Y - ay - t * (by - ay)); m = d < best; best[m] = d[m]; which[m] = names.index(mat)
        for n, (core, mid, glow) in s.neon.items():
            w = which == names.index(n)
            s.put(w & (best < 5.5) & ((best - 2.4) / 3.4 < BAYER), glow); s.put(w & (best < 2.6), glow); s.put(w & (best < 1.9), mid); s.put(w & (best < .75), core)
        flat = s.im.reshape(-1, 3); u, inv, n = np.unique(flat, axis=0, return_inverse=True, return_counts=True)
        need = [c for t in s.neon.values() for c in t]
        order = sorted(range(len(u)), key=lambda i: (tuple(u[i]) not in need, -n[i])); keep = u[order[:16]]
        idx = np.argmin(((u[:, None] - keep[None]) ** 2).sum(-1), 1)[inv.ravel()].reshape(TH, TW)
        s.lost = len(u) - len(keep); pal = (keep * 85).astype(np.uint8).ravel().tolist(); s.pic = Image.fromarray((keep[idx] * 85).astype(np.uint8))
        for nm, a, b in (('top', 0, TH // 2), ('bottom', TH // 2, TH)):
            p = Image.fromarray(idx[a:b].astype(np.uint8), 'P'); p.putpalette(pal + [0] * (768 - len(pal)))
            p.save(f'{ROOT}/resources/images/t{TABLES.index(s)}_{nm}.png', bits=4, optimize=True)

rng = np.random.default_rng(11)
SIDE = [((7, 220), (7, 238), (21, 229)), ((7, 246), (7, 264), (21, 255))]
ORB = [(31, 90), (26, 102), (26, 178)]
CYAN_T, PINK_T = (W3, (0, 3, 3), (0, 1, 2)), (W3, (3, 0, 2), (1, 0, 2))

# --- 0  Neon City: orbits left and right, three bumpers ------------------------------------------
c = Table('NEON CITY', 'NEON', (92.5, 214), [(66, 116), (119, 116), (92.5, 160)],
          [(15, 70), (60, 32), (125, 32), (170, 78), (92.5, 90), (40, 200), (146, 200), (92.5, 280)],
          CYAN_T, (W3, (3, 3, 0), (2, 1, 0)), PINK_T, [(0, 3, 3), (3, 0, 2), (1, 0, 2), (1, 1, 3), (3, 2, 0)])
c.both(ORB); c.targets_both(*SIDE)
c.shade((Y - 20) / 230, K, (0, 0, 1), (1, 0, 1), (1, 0, 2))
for _ in range(60): c.im[int(rng.integers(6, 90)), rng.integers(6, 180)] = [(1, 1, 2), (0, 1, 2), (2, 2, 3)][int(rng.integers(3))]
HZ = 232
for layer, (col, lit, lo, hi) in enumerate([((0, 0, 1), [(1, 0, 2), (0, 1, 2)], 90, 150), (K, [(3, 2, 0), (0, 2, 2), (2, 0, 1), (2, 1, 0)], 140, 200)]):
    x = 4
    while x < 181:
        w = int(rng.integers(13, 27)); top = int(rng.integers(lo, hi)); b = (X >= x) & (X < x + w) & (Y >= top) & (Y < HZ); c.put(b, col)
        c.put(b & ((X == x) | (Y == top)), (1, 0, 2) if layer else (1, 0, 1))
        if rng.random() < .5: c.put((X == x + w // 2) & (Y > top - 12) & (Y < top), (1, 0, 2)); c.put((X == x + w // 2) & (Y == top - 12), (3, 0, 0))
        for wy in range(top + 5, HZ - 3, 6):
            for wx in range(x + 3, x + w - 3, 4):
                if rng.random() < (.42 if layer else .3): c.put((X >= wx) & (X < wx + 2) & (Y >= wy) & (Y < wy + 3), lit[int(rng.integers(len(lit)))])
        x += w + int(rng.integers(0, 3))
low = Y >= HZ                                           # wet street: the lights run down, and a road to the horizon
c.put(low, K); refl = c.im[np.clip(HZ - 2 - (Y - HZ) * .6, 90, HZ - 2).astype(int), X.astype(int)]
wet = low & (BAYER > .3 + (Y - HZ) / 300) & (Y.astype(int) % 3 > 0); c.im[wet] = refl[wet]
road = 14 + (Y - HZ) * .42; c.put(low & (abs(X - MID) < road), K); c.put(low & (abs(abs(X - MID) - road) < 1.2), (3, 0, 2))
c.put(low & (abs(X - MID) < .8 + (Y - HZ) / 70) & ((np.maximum(Y - HZ + 4, 0) ** .62 * 1.2) % 5 < 2.4), (2, 1, 0)); c.put(abs(Y - HZ) < 1, (0, 2, 2))

# --- 1  Deep Sea: four bumpers in a diamond, reefs in the middle with targets underneath ----------
d = Table('DEEP SEA', 'DEEP', (92.5, 232), [(92.5, 98), (59, 130), (126, 130), (92.5, 162)],
          [(15, 172), (60, 32), (125, 32), (170, 172), (92.5, 196), (18, 250), (167, 250), (92.5, 285)],
          (W3, (0, 3, 2), (0, 1, 1)), (W3, (2, 3, 1), (0, 2, 1)), (W3, (3, 1, 0), (2, 0, 0)), [(0, 3, 2), (3, 1, 1), (0, 1, 2), (1, 2, 2), (3, 3, 0)])
d.both([(31, 90), (26, 104), (26, 148)])
d.both([(63, 213), (60, 206), (48, 201), (38, 212), (39, 232), (42, 235)])
d.targets_both(((7, 216), (7, 234), (21, 225)), ((42, 235), (63, 213), (62, 234)))   # one on the wall, one under the reef
d.shade((Y - 10) / 330, (0, 1, 2), (0, 0, 2), (0, 0, 1), (0, 0, 1), K)
for a, w in ((-.55, 9), (-.2, 14), (.12, 8), (.45, 12)): d.put((abs(X - MID - 20 - a * (Y + 60)) < w * (1 + Y / 300)) & (BAYER > .55 + Y / 420), (0, 1, 2) )
jy = 128; dome = (np.hypot((X - MID) / 1.12, Y - jy) < 50) & (Y < jy + 6 + 4 * np.sin(X / 5)); r = np.hypot((X - MID) / 1.12, Y - jy) / 50
d.put(dome, (1, 0, 2)); d.put(dome & (r > .7) & (BAYER < (r - .7) * 3), (2, 0, 2)); d.put(dome & (abs(r - .55) < .02 + .05 * (Y < jy - 10)), (2, 0, 2)); d.put(dome & (abs(r - 1) < .035), (3, 1, 2))
for k in range(9):
    x0 = MID - 44 + k * 11; ln = 60 + 22 * math.sin(k * 2.1)
    d.put((Y > jy + 4) & (Y < jy + ln) & (abs(X - x0 - 6 * np.sin(Y / 11 + k)) < (1.6 if k % 2 else .8)), (2, 0, 2) if k % 2 else (1, 0, 2))
for x0, y0, s, dr in ((40, 190, 5, 1), (150, 178, 6, -1), (30, 270, 7, 1), (150, 262, 5, -1), (120, 330, 6, 1), (70, 312, 4, -1), (132, 40, 4, -1)):
    fx = (X - x0) * dr; f = (np.hypot(fx / 1.9, Y - y0) < s) | ((fx < -s * 1.5) & (fx > -s * 2.9) & (abs(Y - y0) < (-fx - s * 1.3) * .8)); d.put(f, (0, 1, 2)); d.put(f & (Y < y0 - s * .3), (0, 2, 2)); d.put((abs(fx - s) < 1) & (abs(Y - y0 + 1) < 1), K)
sand = Y > 378 - 9 * np.sin(X / 23) - 5 * np.sin(X / 9 + 1); d.put(sand, (0, 0, 1)); d.put(sand & (BAYER > .6), (1, 1, 1))
for x0, h, ph in ((10, 150, 0), (17, 100, 2), (24, 60, 1), (174, 160, 1), (167, 110, 3), (160, 70, 0), (92, 40, 2), (84, 30, 0)):
    k = (Y > 420 - h) & (abs(X - x0 - 4 * np.sin(Y / 13 + ph)) < 1.3 + 2.2 * (np.sin(Y / 4 + ph) > .1)); d.put(k, (0, 1, 1)); d.put(k & (X < x0 + 4 * np.sin(Y / 13 + ph)), (0, 2, 1))
for _ in range(26):
    bx, by, br = rng.integers(8, 178), rng.integers(200, 372), rng.integers(1, 4); d.put(abs(np.hypot(X - bx, Y - by) - br) < .6, (0, 2, 2))

# --- 2  Volcano: a mountain in the middle, the hole is its crater ---------------------------------
v = Table('VOLCANO', 'FIRE', (92.5, 150), [(52, 116), (133, 116), (92.5, 104)],
          [(15, 70), (60, 32), (125, 32), (170, 78), (40, 160), (145, 160), (40, 270), (145, 270)],
          (W3, (3, 2, 0), (2, 0, 0)), (W3, (3, 3, 0), (3, 1, 0)), (W3, (3, 0, 0), (2, 0, 1)), [(3, 2, 0), (3, 0, 0), (1, 0, 1), (2, 1, 1), (3, 3, 0)])
v.both([(31, 90), (26, 102), (26, 150)])
v.poly([(66, 216), (79, 177), (92.5, 169), (106, 177), (119, 216), (92.5, 227), (66, 216)])
v.targets_both(((7, 206), (7, 224), (21, 215)), ((7, 250), (7, 268), (21, 259)))
v.shade((Y - 10) / 200, K, (1, 0, 0), (1, 0, 1), (2, 0, 0))
for _ in range(50): v.im[int(rng.integers(8, 150)), rng.integers(6, 180)] = [(3, 1, 0), (2, 0, 0), (2, 1, 0)][int(rng.integers(3))]
smoke = np.zeros(X.shape, bool)
for cx, cy, r in ((92, 134, 8), (95, 120, 11), (88, 104, 14), (100, 88, 16), (84, 74, 17), (108, 66, 16), (94, 50, 17), (72, 52, 13), (122, 46, 14), (60, 38, 10), (138, 34, 11), (100, 30, 14)):
    smoke |= np.hypot(X - cx, (Y - cy) * 1.15) < r
edge = smoke & ~np.roll(smoke, -4, 0); v.put(smoke, K); v.put(smoke & (BAYER > .45), (1, 0, 1)); v.put(edge, (2, 0, 0)); v.put(edge & ~np.roll(smoke, -2, 0) & (Y > 60), (3, 1, 0))   # lit from below
slope = 16 + np.maximum(0, Y - 146) * .62 + 3 * np.sin(Y / 5) + 2 * np.sin(Y / 2.3); mt = (Y > 146) & (abs(X - MID) < slope) & (Y < 240)
v.put(mt, K); v.put(mt & (abs(abs(X - MID) - slope) < 1.5), (3, 1, 0)); v.put(mt & (BAYER > .8), (1, 0, 0))
v.put((np.hypot((X - MID) / 15, (Y - 148) / 5) < 1), (3, 2, 0)); v.put((np.hypot((X - MID) / 11, (Y - 148) / 3) < 1), (3, 3, 0))
for k, a in enumerate((-.42, -.08, .3)):
    st = mt & (abs(X - MID - a * (Y - 146) - 3 * np.sin(Y / 7 + k)) < 2.4); v.put(st, (3, 1, 0)); v.put(st & (abs(X - MID - a * (Y - 146) - 3 * np.sin(Y / 7 + k)) < 1), (3, 3, 0))
pts = np.array([(rng.uniform(0, 185), 232 + 200 * rng.random() ** .8) for _ in range(75)]); sc = 1.0
dd = np.sort(np.hypot(X[..., None] - pts[:, 0], (Y[..., None] - pts[:, 1]) * 1.25), -1); e = dd[..., 1] - dd[..., 0]; g = Y > 236 + 3 * np.sin(X / 6)
v.put(g, K); v.put(g & (e > 9) & (BAYER > .75), (1, 0, 0)); v.put(g & (e < 5) & (BAYER > e / 5), (2, 0, 0)); v.put(g & (e < 1.8), (2, 0, 0)); v.put(g & (e < 1.6) & ((Y - 236) / 130 < 1 - BAYER), (3, 1, 0)); v.put(g & (e < .8) & (Y < 290), (3, 2, 0))

# --- 3  Candy Land: five bumpers and gumdrops to bounce on; the friendliest table -----------------
y = Table('CANDY LAND', 'YUMM', (92.5, 222), [(62, 108), (123, 108), (92.5, 135), (62, 162), (123, 162)],
          [(15, 70), (60, 32), (125, 32), (170, 78), (92.5, 90), (30, 214), (155, 214), (92.5, 280)],
          (W3, (3, 1, 2), (2, 0, 2)), (W3, (0, 3, 2), (0, 1, 2)), (W3, (3, 3, 0), (3, 1, 0)), [(0, 3, 3), (3, 1, 2), (2, 0, 2), (3, 2, 3), (3, 3, 0)])
y.both([(31, 90), (26, 102), (26, 170)]); y.targets_both(((7, 212), (7, 230), (21, 221)), ((7, 238), (7, 256), (21, 247)))
for p in ((50, 206), (92.5, 190), (64, 246)): y.poly([p, (p[0] + 1, p[1])], 'POST'); y.poly([(2 * MID - p[0], p[1]), (2 * MID - p[0] + 1, p[1])], 'POST') if p[0] != MID else None
y.shade((Y - 10) / 240, (0, 0, 1), (1, 0, 1), (1, 0, 2), (2, 0, 2))
for _ in range(40): y.im[int(rng.integers(8, 170)), rng.integers(6, 180)] = [(3, 2, 3), (2, 2, 3), (3, 1, 2)][int(rng.integers(3))]
def lolly(cx, cy, r, a, b, stick):
    y.put((abs(X - cx) < max(1.5, r * .07)) & (Y > cy) & (Y < cy + stick), (2, 2, 2)); q = np.hypot(X - cx, Y - cy); th = np.arctan2(Y - cy, X - cx) / (2 * math.pi)
    y.put(q < r, a); y.put((q < r) & ((q / r * 2.2 + th * 3) % 1 < .5), b); y.put(abs(q - r) < 1, (3, 1, 2))
lolly(MID, 134, 58, (1, 0, 2), (2, 0, 1), 110)
hill = lambda b, a, p, f: Y > b - a * np.sin(X / f + p)
y.put(hill(214, 9, 0, 19), (0, 1, 1)); y.put(hill(214, 9, 0, 19) & (BAYER > .6), (0, 2, 1)); y.put(abs(Y - 214 + 9 * np.sin(X / 19)) < 1, (0, 3, 2))
lolly(20, 196, 9, (0, 1, 2), (0, 2, 2), 26); lolly(166, 190, 10, (2, 1, 0), (3, 2, 0), 30); lolly(150, 210, 6, (0, 1, 2), (0, 2, 2), 16)
fl = hill(244, 6, 2, 13); y.put(fl, (1, 0, 1)); u1, u2 = (X + Y * 1.0) % 26, (X - Y * 1.0) % 26        # a waffle floor under dripping icing
y.put(fl & ((u1 < 2) | (u2 < 2)), (2, 1, 0))
ice = fl & (Y < 252 + 7 * abs(np.sin(X / 7)) + 5 * np.sin(X / 17)); y.put(ice, (3, 1, 2)); y.put(ice & (Y < 247 - 6 * np.sin(X / 13 + 2)), (3, 2, 3))
for _ in range(46):
    sx, sy, a = rng.uniform(8, 178), rng.uniform(268, 414), rng.uniform(0, 3.14); t = (X - sx) * math.cos(a) + (Y - sy) * math.sin(a); q = -(X - sx) * math.sin(a) + (Y - sy) * math.cos(a)
    y.put((abs(t) < 3) & (abs(q) < .9), [(0, 2, 2), (3, 1, 2), (3, 2, 0), (0, 3, 2)][int(rng.integers(4))])

TABLES = [c, d, v, y]
q = lambda v, k: int(round(v * k))
def rgb(t): return 'RGB(%d, %d, %d)' % t
def header():
    fl = [FLIP_REST + (FLIP_UP - FLIP_REST) * k / FLIP_N for k in range(FLIP_N + 1)]
    o = ['// Generated by tools/gen_table.py - do not edit.', '// Included by phys.c only; the types are in phys.h.']
    m = BALL_R + WALL_R + 1
    for n, t in enumerate(TABLES):
        o.append(f'static const Seg SEG{n}[] = {{')
        for ax, ay, bx, by, mat, i in t.segs:
            l = math.hypot(bx - ax, by - ay)
            o.append('  {%d, %d, %d, %d, %d, %d, %d, %d, %d, M_%s, %d},' % (q(ax, 16), q(ay, 16), q((bx - ax) / l, 4096),
                q((by - ay) / l, 4096), q(l, 16), math.floor(min(ax, bx) - m), math.floor(min(ay, by) - m),
                math.ceil(max(ax, bx) + m), math.ceil(max(ay, by) + m), mat, i))
        o.append('};')
    pt = lambda l: '{' + ', '.join('{%d, %d}' % (int(a), int(b)) for a, b in l) + '}'
    o.append(f'const Table TABLE[N_TABLES] = {{')
    for n, t in enumerate(TABLES):
        o += [f'  {{"{t.name}", "{t.word}", SEG{n}, {len(t.segs)}, {len(t.bumpers)},', f'   {pt(t.bumpers)},', f'   {pt([t.hole])[1:-1]}, {pt(t.stars)},',
              '   {' + ', '.join('{%d, %d, %d, %d, %d, %d}' % tuple(int(z) for p in tg for z in p) for tg in t.targets) + '},',
              '   {' + ', '.join('0x%02X' % (0xC0 | r << 4 | g << 2 | b) for r, g, b in t.colors) + '}},']
    o += ['};', f'const int16_t FLIP_DIR[FLIP_N + 1][2] = {pt([(q(math.cos(math.radians(a)), 4096), q(math.sin(math.radians(a)), 4096)) for a in fl])};']
    open(ROOT + '/src/c/tables.h', 'w').write('\n'.join(o) + '\n')

for t in TABLES: t.finish(); print(t.name, len(t.segs), 'segments, colours merged:', t.lost)
header()
if os.environ.get('PREVIEW'):
    im = Image.new('RGB', (TW * 4 + 30, TH))
    for i, t in enumerate(TABLES): im.paste(t.pic, (i * (TW + 10), 0))
    im.resize((im.width * 2, im.height * 2), 0).save(os.environ['PREVIEW'])
