#!/usr/bin/env python3
"""Generate the placeholder art and the test courses (standard library only; run by build.sh).

  python3 tools/gen_game.py OUTDIR
    -> art.bin      everything the main CPU loads (tiles, maps, palettes)
       courses.h    the courses as C tables for the sub CPU, courses_main.h names for the menu

The road plane is 512x512: four sets of 128 rows. Each row of a set is a road of one width
(row_width below), so choosing a row chooses a width; the last row is road all the way across. Sets: 0 grass light, 1 grass dark,
2 cliff and water light, 3 cliff and water dark. The first four rows of set 0 are see-through, for the sky.
"""
import math, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from art import swap, nearest, rgb, car_palettes, CARS
OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)


def md(r, g, b):  # 0-7 each -> Mega Drive colour
    return b << 9 | g << 5 | r << 1


# ---------------------------------------------------------------- tiles
class Tiles:
    def __init__(self, base):
        self.base, self.data, self.seen = base, [], {}

    def add(self, t):
        """t = 64 colour numbers. Returns the map word (tile + flips), sharing flipped copies."""
        rows = [t[i:i + 8] for i in range(0, 64, 8)]
        for flip, v in ((0, rows), (0x800, [r[::-1] for r in rows]), (0x1000, rows[::-1]),
                        (0x1800, [r[::-1] for r in rows[::-1]])):
            k = tuple(sum(v, []))
            if k in self.seen:
                return self.seen[k] | flip
        n = self.base + len(self.data)
        self.seen[tuple(t)] = n
        self.data.append(t)
        return n

    def pack(self):
        return b''.join(pack(t) for t in self.data)


def pack(t):
    return bytes(t[i] << 4 | t[i + 1] for i in range(0, len(t), 2))


def plane(img, tiles, attr):
    out = []
    for ty in range(len(img) // 8):
        for tx in range(len(img[0]) // 8):
            t = []
            for y in range(8):
                t += img[ty * 8 + y][tx * 8:tx * 8 + 8]
            out.append(tiles.add(t) | attr)
    return struct.pack('>%dH' % len(out), *out)


# ---------------------------------------------------------------- font (5x7, columns, bit 0 = top)
F = {'0': '3E5149453E', '1': '00427F4000', '2': '4261514946', '3': '2141454B31', '4': '1814127F10',
     '5': '2745454539', '6': '3C4A494930', '7': '0171090503', '8': '3649494936', '9': '064949291E',
     'A': '7E1111117E', 'B': '7F49494936', 'C': '3E41414122', 'D': '7F4141221C', 'E': '7F49494941',
     'F': '7F09090901', 'G': '3E4149497A', 'H': '7F0808087F', 'I': '00417F4100', 'J': '2040413F01',
     'K': '7F08142241', 'L': '7F40404040', 'M': '7F020C027F', 'N': '7F0408107F', 'O': '3E4141413E',
     'P': '7F09090906', 'Q': '3E4151215E', 'R': '7F09192946', 'S': '4649494931', 'T': '01017F0101',
     'U': '3F4040403F', 'V': '1F2040201F', 'W': '3F4038403F', 'X': '6314081463', 'Y': '0708700807',
     'Z': '6151494543', ':': '0036360000', '.': '0060600000', '-': '0808080808', '/': '2010080402',
     '%': '2313086462', '>': '0041221408', '<': '0814224100', '+': '08083E0808'}
font = b''
for c in range(32, 96):
    cols = bytes.fromhex(F.get(chr(c), '0000000000'))
    font += pack([15 if 1 <= x <= 5 and y < 7 and cols[x - 1] >> y & 1 else 1 for y in range(8) for x in range(8)])

# ---------------------------------------------------------------- road plane
ROAD_L, ROAD_D, RUT, EDGE_L, EDGE_D, GR_L, GR_D, GR_F, RK_L, RK_D, WA_L, WA_D, FOAM, SAND, GR_X, RK_X = range(1, 17)
RK_X = RK_D
road_pal = [0, md(5, 4, 3), md(4, 3, 2), md(3, 2, 1), md(6, 6, 5), md(5, 2, 1), md(2, 4, 1), md(1, 3, 1), md(3, 5, 1),
            md(5, 4, 3), md(4, 3, 2), md(1, 3, 6), md(1, 2, 5), md(5, 6, 7), md(6, 5, 3), md(1, 4, 1)]


def hsh(*a):
    h = 2166136261
    for v in a:
        h = (h ^ (v & 0xFFFF)) * 16777619 & 0xFFFFFFFF
    return h >> 13


CLEAR = 4                  # empty rows at the top, for the sky. It uses rows 2 and 3. On a tilted road the leftmost column can
                           # get the next pair of lines' scroll a line early, and then it shows row 1, not the all-road
                           # row before row 0 (brown dashes down the left edge)


def row_width(row):         # half width in pixels: every pixel from 2 to 44, then every second one
    return 256 if row == 127 else row - 2 if row <= 46 else 44 + (row - 46) * 2


FAR = 32                   # half width in pixels: narrower than this, both shades of the bands are the same. At 20 they
                           # flickered on hills, about twice as much (measured).


def road_px(side, dark, row, dx):
    if side == 0 and row < CLEAR:
        return FOAM if dark else 0      # dark: the sky in two-player mode, where there's no backdrop
    r = row_width(row)
    if row == 127:
        return ROAD_D if dark else ROAD_L
    x = dx + 0.5
    u = abs(x) / max(r, 1)
    far = r < FAR           # both shades match far away, or the bands shimmer
    lite = not dark or far
    if u < 1:
        if 0.30 < u < 0.52 and r > 8:
            return RUT
        return ROAD_L if lite else ROAD_D
    if u < 1.13:
        return EDGE_L if lite else EDGE_D
    cell = int(u * 2)
    if side == 0:
        if r > 24 and u < 4 and hsh(cell, dark, x > 0) % 4 == 0:
            return GR_F if not dark else GR_X
        return GR_L if lite else GR_D
    if x < 0:               # cliff side
        if u < 1.45:
            return SAND
        if r > 24 and u < 4 and hsh(cell, dark, 7) % 3 == 0:
            return RUT
        return RK_L if lite else RK_D
    if u < 1.5:             # water side
        return SAND
    if u < 1.6:
        return FOAM
    if r > 24 and u < 4 and hsh(cell, dark, 9) % 4 == 0:
        return WA_D if not dark else WA_L
    return WA_L if lite else WA_D


road_img = [[road_px(s >> 1, s & 1, r, x - 256) for x in range(512)] for s in range(4) for r in range(128)]
built_in = list(road_pal)
road_img, road_pal = swap('road', road_img, road_pal)
road_img[:CLEAR] = [[0] * 512] * CLEAR     # the sky has to be see-through
ROAD_BASE = 65
road = Tiles(ROAD_BASE)
road_map = plane(road_img, road, 0x8000)      # high priority, palette 0

# ---------------------------------------------------------------- backdrop plane (horizon at row 256)
back_pal = [0, md(2, 4, 7), md(3, 5, 7), md(4, 6, 7), md(5, 6, 7), md(6, 7, 7), md(3, 4, 5), md(2, 3, 4), md(2, 4, 2),
            md(2, 4, 1), md(1, 3, 1)] + [0] * 5
SKY = [(150, 1), (180, 2), (205, 3), (228, 4), (999, 5)]


def ridge(x, seed, amp, base):
    t = x * 2 * math.pi / 512
    return base + amp * (math.sin(3 * t + seed) + .6 * math.sin(7 * t + seed * 2.3) + .35 * math.sin(13 * t + seed * 5)) / 1.95


far_r = [ridge(x, 1.0, 9, 13) for x in range(512)]
near_r = [ridge(x, 4.2, 5, 5) for x in range(512)]


def back_px(x, y):
    h = 256 - y
    if h <= 0 or h <= near_r[x]:
        return 9 if h <= 0 else 8
    if h <= far_r[x]:
        return 6 if h > far_r[x] - 3 else 7
    for i, (lim, c) in enumerate(SKY):
        if y < lim:
            return c                              # no dithered joins: they crawl when the backdrop moves


back_img = [[back_px(x, y) for x in range(512)] for y in range(512)]
back_img, back_pal = swap('backdrop', back_img, back_pal)
BACK_BASE = ROAD_BASE + len(road.data)
back = Tiles(BACK_BASE)
back_map = plane(back_img, back, 0x2000)      # low priority, palette 1
CAR_TILE = BACK_BASE + len(back.data)
total = CAR_TILE + 128 + 8 + 1 + 64 + 48 + 16     # two cars, 8 black mask tiles, one clear one, two shadows, 12 bits of dirt, 4 medals
print('tiles: road %d, backdrop %d, total with cars %d of 1344' % (len(road.data), len(back.data), total))
assert total <= 1344, 'too many different 8x8 tiles in the road and backdrop: %d over' % (total - 1344)

# ---------------------------------------------------------------- car colours, 2-13: see gen_car.py
car_pals = b''.join(struct.pack('>16H', *p) for p in car_palettes())
hud_pal = [0, 0] + [0] * 12 + [md(7, 6, 1), md(7, 7, 7)]

# ---------------------------------------------------------------- dirt thrown up by the wheels: 16x16, the road's palette
def puff(kind, frame):
    lite, mid, dark = ((EDGE_L, SAND, ROAD_L), (GR_F, GR_L, GR_D), (EDGE_L, FOAM, EDGE_L))[kind]      # dirt, grass, snow
    size = (4.5, 6.6, 8, 8.4)[frame]                    # spreads out and breaks up
    full = (1, .95, .75, .42)[frame]

    def px(x, y):
        dx, dy = x - 7.5, y - 7.5
        r = math.hypot(dx, dy) / (size * (.8 + .2 * math.sin(3 * math.atan2(dy, dx) + frame * 2 + kind)))
        lump = hsh(x >> 1, y >> 1, frame, kind) % 100 / 100         # lumps of two pixels, or it's just noise
        if r > 1 or lump > full * (1.25 - r * .5):
            return 0
        return lite if dy < -size * .25 else dark if dy > size * .4 else mid
    return [[px(x, y) for x in range(16)] for y in range(16)]


def puff_tiles(img):
    return b''.join(pack([img[ty + y][tx + x] for y in range(8) for x in range(8)]) for tx in (0, 8) for ty in (0, 8))


# a sheet: dirt, grass, snow down it, four ages across. If the road's colours changed, use the nearest
to = [0] + [nearest(rgb(c), road_pal) for c in built_in[1:]]
sheet = [sum(([to[v] for v in puff(k, f)[y]] for f in range(4)), []) for k in range(3) for y in range(16)]
sheet, _ = swap('dirt', sheet, road_pal, new_colours=False)
puffs = b''.join(puff_tiles([row[f * 16:f * 16 + 16] for row in sheet[k * 16:k * 16 + 16]]) for k in range(3) for f in range(4))

# ---------------------------------------------------------------- medals for the grid: gold, silver, bronze, none. 16x16 each
medal_cols = [0, 0, md(7, 6, 2), md(6, 4, 0), md(3, 2, 0), md(7, 7, 7), md(5, 5, 6), md(2, 2, 3), md(6, 4, 2), md(5, 2, 1), md(2, 1, 0), md(2, 2, 2)]
DIGITS = ('010110010010111', '110001010100111', '110001010001110')


def medal(k, x, y):              # the disc is level with a line of text, so it's at the top
    r = math.hypot(x - 5, y - 5)
    if k == 3:
        return 11 if r < 1.5 else 0
    if r > 5.4:
        return 0
    lite = 2 + k * 3
    if 4 <= x < 7 and 3 <= y < 8 and DIGITS[k][(y - 3) * 3 + x - 4] == '1':
        return lite + 2
    return lite + 1 if r > 4.4 and x + y > 9 or r > 3.4 and x + y > 13 else lite


medals, medal_pal = swap('medals', [[medal(x >> 4, x & 15, y) for x in range(64)] for y in range(16)], medal_cols, slots=range(2, 14))
used = sorted({v for r in medals for v in r} - {0})
if len(used) > 12:
    sys.exit('art/medals.png has %d colours; the most is 12' % len(used))
to = {v: i + 2 for i, v in enumerate(used)}
to[0] = 1                        # clear is the text's black
medals = [[to[v] for v in r] for r in medals]
medal_pal = [medal_pal[v] for v in used] + [0] * (12 - len(used))
medal_tiles = b''.join(puff_tiles([r[k * 16:k * 16 + 16] for r in medals]) for k in range(4))

# ---------------------------------------------------------------- art.bin: offsets table then blobs
blobs = [font, road.pack(), road_map, back.pack(), back_map,
         struct.pack('>16H', *road_pal), struct.pack('>16H', *back_pal), car_pals, struct.pack('>16H', *hud_pal), puffs, medal_tiles, struct.pack('>12H', *medal_pal)]
head, body, off = [], b'', len(blobs) * 8
for b in blobs:
    b += b'\0' * (-len(b) % 4)
    head += [off + len(body), len(b)]
    body += b
art = struct.pack('>%dI' % len(head), *head) + body
open(OUT + '/art.bin', 'wb').write(art)
open(OUT + '/art.h', 'w').write('#define ROAD_BASE %d\n#define BACK_BASE %d\n#define CAR_TILE %d\n'
                                % (ROAD_BASE, BACK_BASE, CAR_TILE))

# ---------------------------------------------------------------- courses: closed loops of 4m segments
SEG = 4.0


def spline(pts, n):
    """Closed Catmull-Rom through pts, resampled to n equal steps, scaled so each step is SEG."""
    dense = []
    k = len(pts)
    for i in range(k):
        p = [pts[(i + j - 1) % k] for j in range(4)]
        for s in range(200):
            t = s / 200
            dense.append(tuple(.5 * (2 * p[1][a] + (p[2][a] - p[0][a]) * t + (2 * p[0][a] - 5 * p[1][a] + 4 * p[2][a] - p[3][a]) * t * t
                                     + (3 * p[1][a] - p[0][a] - 3 * p[2][a] + p[3][a]) * t ** 3) for a in (0, 1)))
    d = [0]
    for i in range(len(dense)):
        a, b = dense[i], dense[(i + 1) % len(dense)]
        d.append(d[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    out, j = [], 0
    for i in range(n):
        want = d[-1] * i / n
        while d[j + 1] < want:
            j += 1
        t = (want - d[j]) / (d[j + 1] - d[j])
        a, b = dense[j], dense[(j + 1) % len(dense)]
        out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    chord = sum(math.hypot(out[(i + 1) % n][0] - out[i][0], out[(i + 1) % n][1] - out[i][1]) for i in range(n)) / n
    return [(x * SEG / chord, z * SEG / chord) for x, z in out]


RING = [(0, 0), (0, 120), (30, 190), (110, 200), (150, 140), (120, 80), (140, 10), (110, -60), (40, -70)]
TWISTY = [(0, 0), (0, 90), (-40, 150), (10, 210), (90, 200), (100, 130), (60, 80), (110, 40), (170, 80), (220, 30), (180, -50), (80, -60), (20, -60)]
waves = lambda *w: (lambda t: sum(a * math.sin(2 * math.pi * (n * t + p)) for a, n, p in w))
def humps(f, *at):          # add short humps to jump over: (where 0-1, height in metres, half length 0-1)
    return lambda t: f(t) + sum(h * (.5 + .5 * math.cos(math.pi * (t - c) / l)) for c, h, l in at if abs(t - c) < l)


COURSES = [  # name, points, segments, height(t) in metres, bank strength, roadside(t)
    ('FLAT RING', RING, 220, lambda t: 0, 0, lambda t: 0),
    ('CRESTS', RING, 240, humps(waves((3.5, 3, .1), (1.5, 8, 0)), (22 / 240, 1.6, 5 / 240), (36 / 240, 1.6, 5 / 240)), 0, lambda t: 0),
    ('BANKS', RING, 220, lambda t: 0, 1, lambda t: 0),
    ('ROADSIDE', TWISTY, 280, waves((2, 2, 0)), 0, lambda t: int(t * 5) & 1),
    ('MIX', TWISTY, 300, humps(waves((4, 2, .2), (1.6, 7, .4)), (12 / 300, 1.5, 5 / 300), (254 / 300, 1.6, 5 / 300)), .7, lambda t: int(t * 4) == 1 or int(t * 4) == 3),
]
h = open(OUT + '/courses.h', 'w')
for ci, (name, pts, n, hf, bank, sf) in enumerate(COURSES):
    p = spline(pts, n)
    head = [math.atan2(p[(i + 1) % n][0] - p[i][0], p[(i + 1) % n][1] - p[i][1]) for i in range(n)]
    turn = [(head[(i + 1) % n] - head[i - 1] + math.pi) % (2 * math.pi) - math.pi for i in range(n)]
    smooth = [sum(turn[(i + j) % n] for j in range(-4, 5)) / 9 for i in range(n)]
    print('%-10s %4dm, tightest corner %3.0fm radius' % (name, n * SEG, 2 * SEG / max(map(abs, turn))))
    h.write('static const Seg course%d[] = {\n' % ci)
    for i in range(n):
        b = max(-64, min(64, round(bank * 64 * smooth[i] / .16)))
        h.write('{%d,%d,%d,%d,%d,%d,0},\n' % (round(p[i][0] * 128), round(p[i][1] * 128), round(hf(i / n) * 128),
                                              (round(head[i] * 65536 / (2 * math.pi)) + 32768) % 65536 - 32768, b, int(sf(i / n))))
    h.write('};\n')
h.write('static const Course courses[] = {%s};\n' % ','.join('{course%d,%d}' % (i, c[2]) for i, c in enumerate(COURSES)))
h.write('static const s16 sintab[1024] = {%s};\n' % ','.join(str(round(16384 * math.sin(i * math.pi / 512))) for i in range(1024)))
h.write('static const u16 sectab[257] = {%s};\n' % ','.join(str(round(4096 * min(15.9, 1 / max(.01, math.cos(i * math.pi / 512))))) for i in range(257)))
h.write('static const u16 atantab[257] = {%s};\n' % ','.join(str(round(math.atan(i / 256) * 32768 / math.pi)) for i in range(257)))
h.write('static const s16 rowtab[257] = {%s};\n' % ','.join(str(max(2, w) + 2 if w <= 44 else 127 if w == 256 else min(126, 46 + (w - 44) // 2)) for w in range(257)))
h.close()
open(OUT + '/courses_main.h', 'w').write('#define NCOURSES %d\n#define NCARS %d\nstatic const char *const course_names[] = {%s};\nstatic const char *const car_names[] = {%s}, *const car_codes[] = {%s};\n'
    % (len(COURSES), len(CARS), ','.join('"%s"' % c[0] for c in COURSES), ','.join('"%s"' % c.name for c in CARS), ','.join('"%s"' % c.code for c in CARS)))
