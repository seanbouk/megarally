#!/usr/bin/env python3
"""Generate the placeholder art and the test courses (standard library only; run by build.sh).

  python3 tools/gen_game.py OUTDIR
    -> art.bin      everything the main CPU loads (tiles, maps, palettes)
       cars.bin     the car's 65 frames
       courses.h    the courses as C tables for the sub CPU, courses_main.h names for the menu

The road plane is 512x512: four sets of 128 rows. Each row of a set is a road of one width
(row_width below), so choosing a row chooses a width; the last row is road all the way across. Sets: 0 grass light, 1 grass dark,
2 cliff and water light, 3 cliff and water dark. Rows 0 and 1 of set 0 are see-through: they are the
sky (two of them because a tilted road sets its scroll every second line).
"""
import math, os, struct, sys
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


def row_width(row):         # half width in pixels: every pixel up to 48, then every second one
    return 256 if row == 127 else row if row <= 48 else 48 + (row - 48) * 2


def road_px(side, dark, row, dx):
    if side == 0 and dark == 0 and row < 2:
        return 0
    r = row_width(row)
    if row == 127:
        return ROAD_D if dark else ROAD_L
    x = dx + 0.5
    u = abs(x) / max(r, 1)
    far = r < 20            # both shades match far away, or the bands shimmer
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
            if lim - y <= 4 and (x + y) & 1:      # dithered join
                return SKY[i + 1][1]
            return c


back_img = [[back_px(x, y) for x in range(512)] for y in range(512)]
BACK_BASE = ROAD_BASE + len(road.data)
back = Tiles(BACK_BASE)
back_map = plane(back_img, back, 0x2000)      # low priority, palette 1
CAR_TILE = BACK_BASE + len(back.data)
total = CAR_TILE + 48 + 8      # and 8 black mask tiles
print('tiles: road %d, backdrop %d, total with car %d of 1344' % (len(road.data), len(back.data), total))
assert total <= 1344

# ---------------------------------------------------------------- placeholder car: 65 frames, 64x48
# Frame f is turned right by f * 2.8125 degrees, 0 to 180; left turns are the same frames flipped.
# Paper-craft panels: 1 body, 2 body side, 3 body dark, 4 glass, 5 tyre, 6 hub, 7 tail lamp, 8 roof,
# 9 shadow, 10 headlamp
PXM = 16.0            # pixels a metre at the car's distance
TILT = math.atan2(6, 16)
CAR_FRAMES = 65


def car_frame(yaw):
    img = [[0] * 64 for _ in range(48)]
    cy, sy, ct, st = math.cos(yaw), math.sin(yaw), math.cos(TILT), math.sin(TILT)

    def P(x, y, z):   # x right, y up, z forward -> screen x, y and depth; origin on the ground, car's centre
        X, Z = x * cy + z * sy, z * cy - x * sy
        return 32 + X * PXM, 34 - (y * ct + Z * st) * PXM, Z * ct - y * st

    def draw(q, col):
        for y in range(48):
            xs, yc = [], y + .5
            for i in range(len(q)):
                (x0, y0, _), (x1, y1, _) = q[i], q[(i + 1) % len(q)]
                if (y0 <= yc) != (y1 <= yc):
                    xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for a, b in zip(xs[::2], xs[1::2]):
                for x in range(max(0, math.ceil(a - .5)), min(64, math.ceil(b - .5))):
                    img[y][x] = col
    W, L, R = .88, 1.95, .7
    lamps = lambda z, y0, y1, c: [([(a, y1, z), (b, y1, z), (b, y0, z), (a, y0, z)], c) for a, b in ((-W + .06, -.5), (.5, W - .06))]
    ring = lambda x, z, k: [(x, .3 + k * math.sin(a * math.pi / 5), z + k * math.cos(a * math.pi / 5)) for a in range(10)]
    panels = [  # outline, colour, what's printed on it, outward normal
        ([(-W, .62, L), (W, .62, L), (W, .75, .75), (-W, .75, .75)], 1, [], (0, 1, .1)),                 # bonnet
        ([(-W, .75, .75), (W, .75, .75), (R, 1.25, .1), (-R, 1.25, .1)], 4, [], (0, .65, .5)),           # windscreen
        ([(-R, 1.25, .1), (R, 1.25, .1), (R, 1.25, -.85), (-R, 1.25, -.85)], 8, [], (0, 1, 0)),          # roof
        ([(-R, 1.25, -.85), (R, 1.25, -.85), (W, .82, -1.4), (-W, .82, -1.4)], 4, [], (0, .55, -.43)),   # rear window
        ([(-W, .82, -1.4), (W, .82, -1.4), (W, .82, -L), (-W, .82, -L)], 1, [], (0, 1, 0)),              # boot top
        ([(-W, .82, -L), (W, .82, -L), (W, .2, -L), (-W, .2, -L)], 3, lamps(-L, .52, .72, 7), (0, 0, -1)),    # back
        ([(-W, .62, L), (W, .62, L), (W, .2, L), (-W, .2, L)], 3, lamps(L, .4, .58, 10), (0, 0, 1)),      # front
    ]
    for s in (-1, 1):
        x = s * W
        wheels = [(ring(x, z, k), c) for z in (-1.2, 1.25) for k, c in ((.33, 5), (.16, 6))]
        panels.append(([(x, .2, -L), (x, .2, L), (x, .62, L), (x, .75, .75), (x, .82, -1.4), (x, .82, -L)], 2, wheels, (s, 0, 0)))
        panels.append(([(x, .75, .75), (s * R, 1.25, .1), (s * R, 1.25, -.85), (x, .82, -1.4)], 4, [], (s, .3, 0)))
    draw([P(-W, 0, -L), P(-W, 0, L), P(W, 0, L), P(W, 0, -L)], 9)
    for z in (-L + .3, L - .3):          # tyres seen from the ends
        for x in (-W + .02, W - .24):
            draw([P(x, .3, z), P(x + .22, .3, z), P(x + .22, 0, z), P(x, 0, z)], 5)
    shown = []
    for pts, col, extra, (nx, ny, nz) in panels:
        Z = nz * cy - nx * sy
        if Z * ct - ny * st < -.02:      # faces the camera
            q = [P(*p) for p in pts]
            shown.append((-sum(p[2] for p in q) / len(q), q, col, extra))
    for _, q, col, extra in sorted(shown, key=lambda t: t[0]):
        draw(q, col)
        for pts, c in extra:
            draw([P(*p) for p in pts], c)
    return img


frames = b''
for f in range(CAR_FRAMES):
    img = car_frame(math.pi * f / (CAR_FRAMES - 1))
    # sprites: 4x4 left, 4x4 right, 4x2 left, 4x2 right; tiles run down each column
    for ox, oy, h in ((0, 0, 4), (32, 0, 4), (0, 32, 2), (32, 32, 2)):
        for tx in range(4):
            for ty in range(h):
                frames += pack([img[oy + ty * 8 + y][ox + tx * 8 + x] for y in range(8) for x in range(8)])
base = [0, 0, 0, 0, md(1, 2, 3), md(1, 1, 1), md(5, 5, 5), md(7, 1, 1), 0, md(1, 1, 1), md(7, 7, 5)] + [0] * 5
BODY = {'037': [md(7, 7, 7), md(6, 6, 6), md(4, 4, 5), md(7, 7, 6)],
        'QUATTRO': [md(6, 5, 1), md(5, 4, 1), md(4, 2, 0), md(7, 6, 2)],
        'METRO': [md(2, 3, 7), md(1, 2, 6), md(1, 1, 4), md(6, 6, 7)]}
car_pals = b''
for b in BODY.values():
    p = list(base)
    p[1], p[2], p[3], p[8] = b
    car_pals += struct.pack('>16H', *p)
hud_pal = [0, 0] + [0] * 12 + [md(7, 6, 1), md(7, 7, 7)]

open(OUT + '/cars.bin', 'wb').write(frames)
# ---------------------------------------------------------------- art.bin: offsets table then blobs
blobs = [font, road.pack(), road_map, back.pack(), back_map,
         struct.pack('>16H', *road_pal), struct.pack('>16H', *back_pal), car_pals, struct.pack('>16H', *hud_pal)]
head, body, off = [], b'', len(blobs) * 8
for b in blobs:
    b += b'\0' * (-len(b) % 4)
    head += [off + len(body), len(b)]
    body += b
art = struct.pack('>%dI' % len(head), *head) + body
open(OUT + '/art.bin', 'wb').write(art)
open(OUT + '/art.h', 'w').write('#define ROAD_BASE %d\n#define BACK_BASE %d\n#define CAR_TILE %d\n#define CAR_FRAMES %d\n'
                                % (ROAD_BASE, BACK_BASE, CAR_TILE, CAR_FRAMES))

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
COURSES = [  # name, points, segments, height(t) in metres, bank strength, roadside(t)
    ('FLAT RING', RING, 220, lambda t: 0, 0, lambda t: 0),
    ('CRESTS', RING, 240, waves((3.5, 3, .1), (1.5, 8, 0)), 0, lambda t: 0),
    ('BANKS', RING, 220, lambda t: 0, 1, lambda t: 0),
    ('ROADSIDE', TWISTY, 280, waves((2, 2, 0)), 0, lambda t: int(t * 5) & 1),
    ('MIX', TWISTY, 300, waves((4, 2, .2), (1.6, 7, .4)), .7, lambda t: int(t * 4) == 1 or int(t * 4) == 3),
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
h.write('static const s16 rowtab[257] = {%s};\n' % ','.join(str(max(2, w) if w <= 48 else 127 if w == 256 else min(126, 48 + (w - 48) // 2)) for w in range(257)))
h.close()
open(OUT + '/courses_main.h', 'w').write('#define NCOURSES %d\n#define NCARS %d\nstatic const char *const course_names[] = {%s};\nstatic const char *const car_names[] = {%s};\n'
    % (len(COURSES), len(BODY), ','.join('"%s"' % c[0] for c in COURSES), ','.join('"%s"' % c for c in BODY)))
