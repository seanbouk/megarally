#!/usr/bin/env python3
"""Generate the placeholder art and the test courses (standard library only; run by build.sh).

  python3 tools/gen_game.py OUTDIR
    -> art.bin      everything the main CPU loads (tiles, maps, palettes)
       courses.h    the courses as C tables for the sub CPU, courses_main.h names for the menu

There are two road pictures (art/road.png, art/road-tarmac.png); a course uses one of them, in its own colours
(art/course-colours.png). Each has two looks, and the course says what surface each look is.

The road plane is 512x512: four sets of 128 rows. Each row of a set is a road of one width
(row_width below), so choosing a row chooses a width; the last row is road all the way across. Sets: 0 grass light, 1 grass dark,
2 cliff and water (or tarmac) light, 3 the same dark. The first four rows of set 0 are see-through, for the sky.
"""
import itertools
import math, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import canopy
import headlights
from art import swap, nearest, rgb, car_palettes, course_palettes, CARS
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


# the second picture has the same gravel road first, then tarmac through the same grass
TAR_L, TAR_D, LINE, PATCH = RK_L, RK_D, WA_L, WA_D
tar_pal = list(road_pal)
tar_pal[TAR_L], tar_pal[TAR_D], tar_pal[LINE], tar_pal[PATCH] = md(3, 3, 4), md(2, 2, 3), md(7, 7, 7), md(2, 2, 2)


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


def tarmac_px(dark, row, dx):
    r = row_width(row)
    if row == 127:
        return TAR_D if dark else TAR_L
    x = dx + 0.5
    u = abs(x) / max(r, 1)
    far = r < FAR
    lite = not dark or far
    if u < 1:
        if u < .035 and not dark and not far or .88 < u < .95 and r > 8:
            return LINE                         # the middle one is only on the light pieces, so it's dashed
        if r > 24 and .25 < u < .7 and hsh(int(u * 9), dark, x > 0) % 9 == 0:
            return PATCH
        return TAR_L if lite else TAR_D
    if u < 1.13:
        return SAND if lite else ROAD_L
    return road_px(0, dark, row, dx)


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
tar_img = [[road_px(0, s & 1, r, x - 256) if s < 2 else tarmac_px(s & 1, r, x - 256) for x in range(512)] for s in range(4) for r in range(128)]
ROAD_BASE = 65
pictures = []                                  # tiles, map, palette
for name, img, pal in (('road', road_img, road_pal), ('road-tarmac', tar_img, tar_pal)):
    img, pal = swap(name, img, pal)
    img[:CLEAR] = [[0] * 512] * CLEAR           # the sky has to be see-through
    t = Tiles(ROAD_BASE)
    pictures.append((t, plane(img, t, 0x8000), pal, img))      # high priority, palette 0
road_tiles = max(len(p[0].data) for p in pictures)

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
BACK_BASE = ROAD_BASE + road_tiles
back = Tiles(BACK_BASE)
back_map = plane(back_img, back, 0x2000)      # low priority, palette 1
CAR_TILE = BACK_BASE + len(back.data)
assert not any(10 in r for r in back_img), 'the backdrop can only use colours 1-9: 10 is the forest\'s bark'
total = CAR_TILE + 128 + 8 + 1 + 64 + 48 + 16     # two cars, 8 black mask tiles, one clear one, two shadows, 12 bits of dirt, 4 medals
print('tiles: road %d and %d, backdrop %d, total with cars %d of 1344' % (len(pictures[0][0].data), len(pictures[1][0].data), len(back.data), total))
assert total <= 1344, 'too many different 8x8 tiles in the road and backdrop: %d over' % (total - 1344)

# ---------------------------------------------------------------- the trees over the road, on the backdrop's plane: see roof.h
# The picture's made by tools/canopy.py, which also has its layout. Colours 10-15 only: the rest are the backdrop's.
def plain_trees(kind):                         # if it's missing: plain humps
    img = [[0] * 512 for _ in range(384)]
    for w, h, y0 in canopy.STRIPS:
        for which, x, size in canopy.row_of_trees(w, kind)[1]:
            for y in range(h):
                for i in range(size):
                    d = (y + .5) / h - ((i + .5) / size * 2 - 1) ** 2 - (which != 'B') * .2
                    if d > 0 and x + i < 256:
                        img[y0 + y][256 + x + i] = img[y0 + y][255 - x - i] = max(11, 15 - int(d * 5)) if which != 'T' else 10
    return img


# One is in video memory at a time. Only the right half of each is used, as the left is always its mirror image: that's what lets two fit in Word RAM.
# ---- the start line, for courses that only use the road's first look: its second look becomes the first with a chequered road. Two pieces of
# the course have it, a light and a dark one, which are each other's opposite: so it's two rows of squares, 4m long
LINE_L, LINE_D = WA_L, WA_D           # white and black there (nothing else on those courses uses them)


def line_px(s, row, x):
    r = row_width(row)
    if row < CLEAR:
        return 0
    if row != 127 and abs(x + .5) >= r:
        return pictures_img[(s & 1) * 128 + row][x + 256]
    if row == 127:
        r = 208
    k = 8 if r >= 12 else 4 if r >= 5 else 2
    return LINE_L if (int((x + .5 + r * 4) / r / 2 * k) + s) & 1 else LINE_D


pictures_img = pictures[0][3]
first = Tiles(ROAD_BASE)
plane(pictures_img[:256], first, 0)
LINE_FROM = len(first.data)
line_map = plane([[line_px(s, r, x - 256) for x in range(512)] for s in (0, 1) for r in range(128)], first, 0x8000)
line_tiles = first.data[LINE_FROM:]
print('start line: %d tiles, room for %d' % (len(line_tiles), road_tiles - LINE_FROM))
assert len(first.data) + 129 <= road_tiles, 'the start line needs too many tiles: the banner needs 129 after it'

# ---- big letters for the countdown and the places: 16x32 each, art/big-letters.png
BIG = '12345678GOSTNDRH'


def big_px(x, y):                      # the small lettering, three times as wide and four as tall, with an edge
    k, x = x >> 4, x & 15
    cols = bytes.fromhex(F[BIG[k]])
    on = lambda x, y: 0 <= x < 15 and 0 <= y < 28 and cols[x // 3] >> (y // 4) & 1
    if on(x, y - 2):
        return 14 if y < 17 else 15
    return 1 if any(on(x + a, y - 2 + b) for a in (-1, 0, 1) for b in (-2, -1, 0, 1)) else 0


big_img, _ = swap('big-letters', [[big_px(x, y) for x in range(256)] for y in range(32)], [0] * 14 + [md(7, 7, 7), md(5, 5, 5)], new_colours=False)
big_art = b''.join(pack([big_img[ty + y][k * 16 + tx + x] for y in range(8) for x in range(8)]) for k in range(16) for tx in (0, 8) for ty in (0, 8, 16, 24))

# ---- snow and rain, as sprites at every size: art/weather.png, 32x32 cells, ten across. Snow, small to large, then six lengths of rain: straight, slanting, slanting more. See flakes.h
SNOW_PX, SNOW_WIDE = (4, 5, 6.3, 8, 10, 12.7, 16, 20, 25, 32), (1, 1, 1, 1, 2, 2, 2, 3, 4, 4)
RAIN_PX, RAIN_HIGH = (3, 5, 8, 12, 18, 28), (1, 1, 1, 2, 3, 4)


def fall_px(k, x, y):
    if k < 10:
        px, w = SNOW_PX[k], SNOW_WIDE[k] * 8
        r = max(.55, px * .062)
        for fx, fy, big in ((-.36, -.22, 1), (.3, -.38, .8), (.1, .36, 1.15)):
            cx, cy = w / 2 + fx * px, w / 2 + fy * px
            if max(abs(x + .5 - cx), abs(y + .5 - cy)) <= r * big and math.hypot(x + .5 - cx, y + .5 - cy) <= r * big * 1.25:
                return 1 if k > 3 else 2
        return 0
    n, slant = (k - 10) % 6, (0, .25, .6)[(k - 10) // 6]
    size, top = RAIN_PX[n], RAIN_HIGH[n] * 4 - RAIN_PX[n] / 2
    for cx, drop in ((8, 0),) if slant or n > 4 else ((3, 0), (12, -1)):
        d = y + .5 - top - drop
        if 0 <= d < size and x == int(cx + (d - size / 2) * slant):
            return 1 if d > size / 2 else 2
    return 0


fall_img, _ = swap('weather', [[fall_px(y // 32 * 10 + x // 32, x & 31, y & 31) if y // 32 * 10 + x // 32 < 28 else 0 for x in range(320)] for y in range(96)], [0, md(7, 7, 7), md(5, 5, 6)] + [0] * 13, new_colours=False, slots=range(1, 3))
fall_tiles, fall_at = [], []
for k in range(28):
    fall_at.append(len(fall_tiles))
    w, t = (SNOW_WIDE[k],) * 2 if k < 10 else (2, RAIN_HIGH[(k - 10) % 6])
    fall_tiles += [[fall_img[k // 10 * 32 + cy * 8 + y][k % 10 * 32 + cx * 8 + x] for y in range(8) for x in range(8)] for cx in range(w) for cy in range(t)]
fall_art = b''.join(bytes(t[i] << 6 | t[i + 1] << 4 | t[i + 2] << 2 | t[i + 3] for i in range(0, 64, 4)) for t in fall_tiles)      # two bits a pixel
fall_at = fall_at[:10] + [a for a in fall_at[10:]]
DITHER_TILE = total + 1 + len(fall_tiles) + 129             # after the snow and the banner
pairs = [{ROAD_L: ROAD_D, GR_L: GR_D, RK_L: RK_D, WA_L: WA_D}, {ROAD_L: ROAD_D, GR_L: GR_D, TAR_L: TAR_D}]
for t, m, _, _ in pictures:
    far = {struct.unpack_from('>H', m, (s * 16 + y) * 128 + x * 2)[0] & 0x7FF for s in range(4) for y in range(4) for x in range(64)}
    print('fog: %d far tiles of %d' % (len(far), 1336 - DITHER_TILE))
    assert DITHER_TILE + len(far) <= 1336, 'too many tiles in the far part of the road for fog'
    assert len(far) <= len(back.data), 'too many tiles in the far part of the road for fog with boxes'

ROOF_COLOURS = {'canopy': [md(3, 2, 1), md(0, 1, 1), md(0, 2, 1), md(1, 3, 1), md(3, 4, 1), md(5, 6, 2)],
                'canopy-pine': [md(3, 2, 1), md(0, 1, 1), md(0, 2, 2), md(1, 3, 2), md(4, 5, 6), md(7, 7, 7)]}
ROOF_TILE = total
roof_art, roof_offs, roof_sizes, roof_pals = b'', [], [], []
import trackside as ts
tyre_at, tyre_art = ts.tyre_tiles(swap('tyres', ts.tyre_sheet(), [0] * 10 + ts.PAL, new_colours=False, slots=range(10, 16))[0])
print('tyres: %d tiles of 45' % (len(tyre_art) // 32))
assert len(tyre_art) <= 45 * 32
beam_tiles, beam_rows, beam_table = headlights.cells()
beam_art = b''.join(beam_tiles) + headlights.halo() + bytes(sum(beam_rows, []))          # goes after the big letters
print('headlights: %d tiles of 129' % len(beam_tiles))
assert len(beam_tiles) <= 112                               # then the glare (HALO_TILE)
extra = line_map + b''.join(map(pack, line_tiles)) + big_art + beam_art + fall_art          # goes after the maps of the cars' panels
EXTRA_AT = 0x10000 - len(extra)
open(OUT + '/extra.bin', 'wb').write(extra)
for kind in canopy.KINDS:
    roof_img, roof_pal = swap(kind.picture, plain_trees(kind), back_pal[:10] + ROOF_COLOURS[kind.picture], slots=range(10, 16))
    roof = Tiles(ROOF_TILE)
    roof_offs.append(len(roof_art)); roof_pals.append(roof_pal)
    roof_art += plane([r[256:] for r in roof_img], roof, 0xA000) + roof.pack()      # 48 rows of 32: palette 1, in front of the cars. Then its tiles
    roof_sizes.append(len(roof.data))
    print('%s: %d tiles of %d' % (kind.picture, len(roof.data), 1344 - total))
    assert total + len(roof.data) <= 1344, 'too many different 8x8 tiles in art/%s.png: %d over' % (kind.picture, total + len(roof.data) - 1344)
print('canopies: %.1fKB' % (len(roof_art) / 1024))
ROOF_AT = (0x40000 - len(roof_art)) & ~31        # the end of Word RAM, after the cars' pictures
open(OUT + '/roof.bin', 'wb').write(roof_art)

# ---------------------------------------------------------------- car colours, 2-13: see gen_car.py
car_pals = b''.join(struct.pack('>16H', *p) for p in car_palettes())
hud_pal = [0, 0] + [0] * 12 + [md(7, 6, 1), md(7, 7, 7)]

# ---------------------------------------------------------------- dirt thrown up by the wheels, the road's palette: 16x8, and 8x8 for a car further off
def puff(kind, frame, small):
    lite, mid, dark = ((EDGE_L, SAND, ROAD_L), (GR_F, GR_L, GR_D), (EDGE_L, FOAM, EDGE_L))[kind]      # dirt, grass, smoke or snow
    wide, high = (5.5, 7, 8, 8)[frame], (4.5, 6.5, 7.5, 6.5)[frame]      # as wide as the tyre's mark from the start; then it breaks up
    full = (1, .9, .62, .34)[frame]
    if small:
        wide /= 2; high /= 2

    def px(x, y):                                       # y up from the ground
        dx, up = (x - (3.5 if small else 7.5)) / wide, (7 - y + .5) / high
        edge = dx * dx + max(0, up - .35) ** 2 * 2.2
        lump = hsh(x if small else x >> 1, y if small else y >> 1, frame + 4 * small, kind) % 100 / 100
        if up > 1 or edge > 1 or lump > full * (1.3 - edge * .5):
            return 0
        return lite if up > .6 else dark if up < .25 and frame else mid
    return [[px(x, y) for x in range(8 if small else 16)] for y in range(8)]


def puff_tiles(img, high=16):
    return b''.join(pack([img[ty + y][tx + x] for y in range(8) for x in range(8)]) for tx in range(0, len(img[0]), 8) for ty in range(0, high, 8))


# a sheet: dirt, grass, smoke down it, four ages across, then the same four small. If the road's colours changed, use the nearest
road_pal = pictures[0][2]
to = [0] + [nearest(rgb(c), road_pal) for c in built_in[1:]]
sheet = [sum(([to[v] for v in puff(k, f, s)[y]] for s in (0, 1) for f in range(4)), []) for k in range(3) for y in range(8)]
sheet, _ = swap('dirt', sheet, road_pal, new_colours=False)
puffs = []
for _, _, pal, _ in pictures:                      # the same dirt in each picture's colours
    to = [0] + [i if pal[i] == road_pal[i] else nearest(rgb(road_pal[i]), pal) for i in range(1, 16)]
    puffs.append(b''.join(puff_tiles([[to[v] for v in row[x:x + w]] for row in sheet[k * 8:k * 8 + 8]], 8) for at, w in ((0, 16), (64, 8)) for k in range(3) for x in range(at, at + 4 * w, w)))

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
# the courses: name, picture, what its two looks are, and colours to start from (see art/course-colours.png)
GRAVEL, TARMAC, SNOW = range(3)
SUMMER = {GR_L: md(4, 5, 1), GR_D: md(3, 4, 1), GR_F: md(6, 6, 2), GR_X: md(4, 4, 1), SAND: md(7, 6, 4), 16: md(1, 4, 7), 17: md(2, 5, 7), 18: md(4, 6, 7),
          19: md(5, 7, 7), 20: md(7, 7, 7), 21: md(5, 5, 4), 22: md(4, 4, 3), 23: md(3, 4, 1), 24: md(4, 5, 1)}
AUTUMN = {ROAD_L: md(5, 3, 2), ROAD_D: md(4, 2, 1), RUT: md(3, 1, 1), GR_L: md(5, 3, 1), GR_D: md(4, 2, 1), GR_F: md(7, 4, 1), GR_X: md(5, 2, 0), FOAM: md(7, 6, 5),
          16: md(4, 4, 6), 17: md(5, 5, 6), 18: md(6, 5, 5), 19: md(7, 6, 5), 20: md(7, 6, 4), 21: md(5, 3, 4), 22: md(4, 2, 3), 23: md(4, 2, 1), 24: md(5, 3, 1)}
WINTER = {ROAD_L: md(5, 6, 7), ROAD_D: md(4, 5, 6), RUT: md(3, 4, 5), EDGE_L: md(7, 7, 7), EDGE_D: md(6, 2, 2), GR_L: md(6, 7, 7), GR_D: md(5, 6, 7), GR_F: md(7, 7, 7), GR_X: md(4, 5, 7),
          RK_L: md(4, 4, 5), RK_D: md(3, 3, 4), WA_L: md(2, 4, 6), WA_D: md(1, 3, 5), FOAM: md(7, 7, 7), SAND: md(6, 6, 7),
          16: md(3, 4, 5), 17: md(4, 5, 6), 18: md(5, 5, 6), 19: md(6, 6, 6), 20: md(7, 6, 6), 21: md(6, 6, 7), 22: md(4, 5, 6), 23: md(3, 4, 4), 24: md(6, 7, 7)}
FOREST = {GR_L: md(2, 3, 1), GR_D: md(1, 3, 1), GR_F: md(3, 4, 1), GR_X: md(1, 2, 1), FOAM: md(1, 3, 1), ROAD_L: md(5, 4, 2), ROAD_D: md(4, 3, 2), RUT: md(3, 2, 1),
          21: md(1, 3, 2), 22: md(1, 2, 2), 23: md(1, 3, 1), 24: md(2, 3, 1), 25: md(1, 2, 1)}
PINES = dict(WINTER)
PINES.update({FOAM: md(6, 7, 7), 16: md(3, 4, 6), 17: md(4, 5, 6), 18: md(5, 6, 7), 19: md(6, 6, 7), 20: md(7, 7, 7), 21: md(4, 5, 6), 22: md(3, 4, 5), 23: md(6, 7, 7)})
LOOKS = {'PINES': (0, (SNOW, SNOW), PINES), 'FOREST': (0, (GRAVEL, GRAVEL), FOREST), 'TARMAC': (1, (GRAVEL, TARMAC), SUMMER), 'CHANGING': (1, (GRAVEL, TARMAC), AUTUMN), 'SNOW': (0, (SNOW, SNOW), WINTER)}
look_of = lambda name: LOOKS.get(name, (0, (GRAVEL, GRAVEL), {}))
NAMES = ['FLAT RING', 'CRESTS', 'BANKS', 'NIGHT', 'MIX', 'TARMAC', 'CHANGING', 'SNOW', 'FOREST', 'PINES']
ROOFS = {'FOREST': 0, 'PINES': 1}              # which of canopy.KINDS
course_pals = course_palettes([(n, pictures[look_of(n)[0]][2], roof_pals[ROOFS[n]] if n in ROOFS else back_pal, look_of(n)[2]) for n in NAMES])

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
WINDING = [(0, 0), (0, 100), (-30, 170), (20, 230), (100, 220), (150, 170), (130, 100), (160, 30), (130, -50), (50, -70)]
waves = lambda *w: (lambda t: sum(a * math.sin(2 * math.pi * (n * t + p)) for a, n, p in w))
def humps(f, *at):          # add short humps to jump over: (where 0-1, height in metres, half length 0-1)
    return lambda t: f(t) + sum(h * (.5 + .5 * math.cos(math.pi * (t - c) / l)) for c, h, l in at if abs(t - c) < l)


COURSES = [  # name, points, segments, height(t) in metres, bank strength, roadside(t)
    ('FLAT RING', RING, 220, lambda t: 0, 0, lambda t: 0),
    ('CRESTS', RING, 240, humps(waves((3.5, 3, .1), (1.5, 8, 0)), (22 / 240, 1.6, 5 / 240), (36 / 240, 1.6, 5 / 240)), 0, lambda t: 0),
    ('BANKS', RING, 220, lambda t: 0, 1, lambda t: 0),
    ('NIGHT', TWISTY, 280, waves((3.5, 3, .1), (1.5, 8, 0)), 0, lambda t: 0),
    ('MIX', TWISTY, 300, humps(waves((4, 2, .2), (1.6, 7, .4)), (12 / 300, 1.5, 5 / 300), (254 / 300, 1.6, 5 / 300)), .7, lambda t: int(t * 4) == 1 or int(t * 4) == 3),
    ('TARMAC', RING, 240, waves((2.5, 2, .3)), 0, lambda t: 1),
    ('CHANGING', TWISTY, 280, waves((2, 3, .1)), 0, lambda t: int(t * 4) & 1),
    ('SNOW', RING, 260, waves((2.5, 3, .6), (.8, 7, 0)), 0, lambda t: int(t * 6) == 2 or int(t * 6) == 4),
    ('FOREST', RING, 260, waves((3, 2, .1), (1, 5, .3)), 0, lambda t: 0),
    ('PINES', WINDING, 280, waves((4, 2, .4), (1, 5, .1)), 0, lambda t: 0),
]
assert [c[0] for c in COURSES] == NAMES


# ---- weather: what falls on which course (1 snow, 2 rain) and how much fog. Then colours: a flake far off, a flake, and the fog
WEATHER = {'TARMAC': (2, 5), 'CHANGING': (0, 8), 'SNOW': (1, 5)}
SHADES = {'TARMAC': (md(6, 6, 7), md(7, 7, 7), md(4, 5, 5)), 'CHANGING': (md(6, 6, 7), md(7, 7, 7), md(6, 6, 6)), 'SNOW': (md(7, 7, 7), md(7, 7, 7), md(5, 5, 6))}
for name, p in zip(NAMES, course_pals):
    if name in WEATHER:                # art/course-colours.png can say otherwise
        p[29:32] = [a or b for a, b in zip(p[29:32], SHADES[name])]


def ramp(pal, fog):
    """The road's palette at 16 steps from clear to fog. Of the console's colours near each step, take the one that's closest without a tint: red, green and
    blue rounded separately turn grey roads pink and green on the way"""
    out = []
    for l in range(16):
        for i in range(16):
            a, b = [[v >> s & 7 for s in (1, 5, 9)] for v in (pal[i], fog)]
            want = [x + (y - x) * l / 15 for x, y in zip(a, b)]
            def off(c):
                d = [x - y for x, y in zip(c, want)]
                return sum(x * x for x in d) + 3 * ((d[0] - d[1]) ** 2 + (d[1] - d[2]) ** 2 + (d[2] - d[0]) ** 2)
            c = min(itertools.product(*[range(max(0, int(w) - 1), min(7, int(w) + 2) + 1) for w in want]), key=off) if 0 < l < 15 else (a, b)[l == 15]
            out.append(md(*c) if i else 0)
    return out


def one_look(name, n, sf):             # it never changes to the road's second look, so it can have a start line
    return look_of(name)[0] == 0 and not any(sf(i / n) for i in range(n))


LINED = [one_look(name, n, sf) for name, _, n, _, _, sf in COURSES]
for p, lined in zip(course_pals, LINED):
    if lined:
        p[LINE_L], p[LINE_D] = md(7, 7, 7), md(1, 1, 1)
pals_of = dict(zip(NAMES, map(list, course_pals)))
course_pals = b''.join(struct.pack('>32H', *p) for p in course_pals)

blobs = [font, pictures[0][0].pack(), pictures[0][1], back.pack(), back_map, pictures[1][0].pack(), pictures[1][1], car_pals, struct.pack('>16H', *hud_pal),
         puffs[0], medal_tiles, struct.pack('>12H', *medal_pal), puffs[1], course_pals, tyre_art]
head, body, off = [], b'', len(blobs) * 8
for b in blobs:
    b += b'\0' * (-len(b) % 4)
    head += [off + len(body), len(b)]
    body += b
art = struct.pack('>%dI' % len(head), *head) + body
print('art.bin %.1fKB of 64' % (len(art) / 1024))
assert len(art) <= 65536
open(OUT + '/art.bin', 'wb').write(art)
open(OUT + '/art.h', 'w').write('#define BEAM_AT 0x%x\n#define BEAM_TILES %d\n#define TYRE_TILES %d\n#define FLAKES_AT 0x%x\n#define FLAKE_TILES %d\n#define SNOW_AT {%s}\n#define SNOW_WIDE {%s}\n#define RAIN_AT {%s}\n#define RAIN_HIGH {%s}\n#define DITHER_TILE %d\n#define ROAD_TILES %d\n#define DITHER {%s}\n' % (
    EXTRA_AT + len(line_map) + 32 * len(line_tiles) + len(big_art), len(beam_tiles), len(tyre_art) // 32, 0x10000 - len(fall_art), len(fall_tiles), ','.join(map(str, fall_at[:10])), ','.join(map(str, SNOW_WIDE)), ','.join(map(str, fall_at[10:])), ','.join(map(str, RAIN_HIGH)), DITHER_TILE, road_tiles,
    ','.join('{%s}' % ','.join(str(p.get(i, i)) for i in range(16)) for p in pairs)) + '#define ROAD_BASE %d\n#define BACK_BASE %d\n#define CAR_TILE %d\n#define ROOF_TILE %d\n#define ROOF_AT 0x%x\n#define EXTRA_AT 0x%x\n#define LINE_TILE %d\n#define LINE_TILES %d\n#define BIG_AT %d\n#define BIG_LETTERS "%s"\n#define ROOF_OFFS {%s}\n#define ROOF_SIZES {%s}\n'
                                % (ROAD_BASE, BACK_BASE, CAR_TILE, ROOF_TILE, ROOF_AT, EXTRA_AT, ROAD_BASE + LINE_FROM, len(line_tiles), EXTRA_AT + len(line_map) + 32 * len(line_tiles), BIG, ','.join(map(str, roof_offs)), ','.join(map(str, roof_sizes))))


# the canopy: metres from the middle of the road to the trees, left and right, at points round the course (0-1). None: no trees
CANOPY = {'FOREST': [(0, None), (.04, None), (.045, (6, 6)), (.10, (5.5, 5.5)), (.16, (5, 5)), (.20, (4, 4)), (.23, (3.2, 3.2)), (.25, (3.2, 3.2)), (.28, (5, 5)), (.33, (6.5, 6)),
                     (.40, (6, 5)), (.45, (5, 5)), (.47, (5, 5)), (.475, None), (.53, None), (.535, (6, 6)), (.60, (4, 6.5)), (.66, (5, 4)), (.70, (3.2, 3.2)), (.76, (3.2, 3.2)),
                     (.80, (5.5, 5.5)), (.86, (4.5, 4.5)), (.92, (6, 6)), (.95, (6, 6)), (.955, None), (1, None)],
          'PINES': [(0, None), (.03, None), (.035, (6.5, 6.5)), (.12, (5.5, 5.5)), (.18, (4.5, 6)), (.24, (6, 6)), (.30, (4.2, 4.2)), (.35, (4.2, 4.2)), (.40, (6.5, 6)), (.445, (6, 6)), (.45, None), (.50, None),
                    (.505, (6, 6)), (.56, (6, 4.5)), (.62, (6, 6)), (.68, (4.2, 4.2)), (.74, (4.2, 4.2)), (.80, (6.5, 6.5)), (.88, (5, 5)), (.955, (6, 6)), (.96, None), (1, None)]}


roof_no = lambda name: ROOFS[name] + 1 if name in ROOFS else (3 if WEATHER[name][0] else 4) if name in WEATHER else 5 if name == 'NIGHT' else 0        # 3-5: WEATHER, FOG_ONLY and NIGHT in shared.h


def gaps(name, i, n):
    pts = CANOPY.get(name)
    if not pts:
        return 255, 255
    t = i / n
    a, b = next((a, b) for a, b in zip(pts, pts[1:]) if a[0] <= t < b[0])
    if a[1] is None or b[1] is None:
        return 255, 255
    k = (t - a[0]) / (b[0] - a[0])
    return tuple(min(254, max(5, round(4 * (a[1][j] + (b[1][j] - a[1][j]) * k) * (.96 + .08 * (hsh(i, j, 77) % 100) / 100)))) for j in (0, 1))


h = open(OUT + '/courses.h', 'w')
placed = []
for ci, (name, pts, n, hf, bank, sf) in enumerate(COURSES):
    p = spline(pts, n)
    head = [math.atan2(p[(i + 1) % n][0] - p[i][0], p[(i + 1) % n][1] - p[i][1]) for i in range(n)]
    turn = [(head[(i + 1) % n] - head[i - 1] + math.pi) % (2 * math.pi) - math.pi for i in range(n)]
    smooth = [sum(turn[(i + j) % n] for j in range(-4, 5)) / 9 for i in range(n)]
    print('%-10s %4dm, tightest corner %3.0fm radius' % (name, n * SEG, 2 * SEG / max(map(abs, turn))))
    placed.append(ts.place(name, p, head, turn))
    if placed[-1][1]:
        print('    tyres at pieces', sorted(r[0] for r in placed[-1][1]))
    h.write('static const Seg course%d[] = {\n' % ci)
    for i in range(n):
        b = max(-64, min(64, round(bank * 64 * smooth[i] / .16)))
        h.write('{%d,%d,%d,%d,%d,%d,{%d,%d}},\n' % ((round(p[i][0] * 128), round(p[i][1] * 128), round(hf(i / n) * 128),
                                              (round(head[i] * 65536 / (2 * math.pi)) + 32768) % 65536 - 32768, b, int(sf(i / n) or LINED[ci] and i in (1, 2))) + gaps(name, i, n)))
    h.write('};\n')
h.write('static const Course courses[] = {%s};\n' % ','.join('{course%d,%d,{%d,%d},%d,%d}' % ((i, c[2]) + look_of(c[0])[1] + (roof_no(c[0]), [n for n in NAMES if n in WEATHER].index(c[0]) if c[0] in WEATHER else 0)) for i, c in enumerate(COURSES)))
for ci, lists in enumerate(placed):
    for kind, letter, v in zip(('Prop', 'Tyres', 'Solid'), 'pts', lists):
        if v:
            h.write('static const %s %s%d[] = {%s};\n' % (kind, letter, ci, ','.join('{%s}' % ','.join(map(str, r)) for r in v)))
h.write('static const Beside beside[] = {%s};\n' % ','.join('{%s}' % ','.join(['%s%d' % (l, ci) if v else '0' for l, v in zip('pts', lists)] + [str(len(v)) for v in lists]) for ci, lists in enumerate(placed)))
h.write('static const u8 weathers[][2] = {%s};\n' % ','.join('{%d,%d}' % WEATHER.get(c[0], (0, 0)) for c in COURSES))
h.write('static const u16 __attribute__((aligned(4))) ramps[][16][16] = {%s};\n' % ','.join('{%s}' % ','.join('{%s}' % ','.join(map(str, v[l * 16:l * 16 + 16])) for l in range(16))
                                                                for v in (ramp(pals_of[n][:16], pals_of[n][31]) for n in NAMES if n in WEATHER)))
h.write('static const s16 sintab[1024] = {%s};\n' % ','.join(str(round(16384 * math.sin(i * math.pi / 512))) for i in range(1024)))
h.write('static const u16 sectab[257] = {%s};\n' % ','.join(str(round(4096 * min(15.9, 1 / max(.01, math.cos(i * math.pi / 512))))) for i in range(257)))
h.write('static const u16 atantab[257] = {%s};\n' % ','.join(str(round(math.atan(i / 256) * 32768 / math.pi)) for i in range(257)))
h.write('#define CLEAR_ROW %d\n' % ((320 + canopy.CLEAR_ROW) % 512))
nearest = [min(canopy.STRIPS, key=lambda s: abs(s[0] - w)) for w in range(0, canopy.STRIPS[-1][0] + 1, 4)]
open(OUT + '/strips.h', 'w').write('#define NSTRIPS %d\nstatic const Strip strips[][NSTRIPS] = {%s};\n' % (len(nearest), ',\n'.join('{%s}' % ','.join('{%d,%d,%d,%d}' % ((320 + y) % 512, h, canopy.height(w, kind), (320 + canopy.STEMS.get(w, canopy.CLEAR_ROW)) % 512) for w, h, y in nearest) for kind in canopy.KINDS)))
h.write('static const s16 rowtab[257] = {%s};\n' % ','.join(str(max(2, w) + 2 if w <= 44 else 127 if w == 256 else min(126, 46 + (w - 44) // 2)) for w in range(257)))
h.close()
open(OUT + '/courses_main.h', 'w').write('#define NCOURSES %d\n#define NCARS %d\nstatic const u8 course_picture[] = {%s}, course_roof[] = {%s}, course_line[] = {%s};\nstatic const char *const course_names[] = {%s};\nstatic const char *const car_names[] = {%s}, *const car_codes[] = {%s};\n'
    % (len(COURSES), len(CARS), ','.join(str(look_of(c[0])[0]) for c in COURSES), ','.join(str(roof_no(c[0])) for c in COURSES), ','.join(str(int(v)) for v in LINED), ','.join('"%s"' % c[0] for c in COURSES), ','.join('"%s"' % c.name for c in CARS), ','.join('"%s"' % c.code for c in CARS)))

open(OUT + '/beam.h', 'w').write('/* made by tools/gen_game.py */\n#define BEAM_REACH %d\n#define BEAM_STEP %d\n#define BEAM_FADES %d\n#define BEAM_WIDEST %d\n#define BEAM_WIDTHS %d\nstatic const s16 beam_rows[BEAM_FADES + 1][BEAM_WIDTHS] = {%s};\n'
    % (headlights.REACH, headlights.STEP, headlights.FADES, headlights.WIDE[-1], len(beam_table[0]), ','.join('{%s}' % ','.join(map(str, t)) for t in beam_table)))
open(OUT + '/trackside.h', 'w').write('/* made by tools/gen_game.py */\nstatic const u8 tyre_at[] = {%s}, tyre_size[] = {%s}, tyre_high[] = {%s}, tyre_wide[] = {%s};\nstatic const u16 prop_pal[] = {%s};\nstatic const u8 course_props[] = {%s};\nstatic const u8 tyre_fog[][3] = {%s};\nstatic const u16 tyre_fog_pal[] = {%s};\n' % (
    ','.join(map(str, tyre_at)), ','.join(str((w - 1) << 2 | h - 1) for w, h in ts.TILES), ','.join(str(h * 8) for w, h in ts.TILES), ','.join(str(w * 4) for w, h in ts.TILES),
    ','.join(map(str, ts.PAL)), ','.join(str(int(any(v))) for v in placed), *ts.in_fog(pals_of['CHANGING'][31], WEATHER['CHANGING'][1])))
open(OUT + '/tyres.h', 'w').write('/* made by tools/gen_game.py: which size of tyre stack for each height in pixels; how tall they are, 1/128 m */\nstatic const u8 tyre_for[32] = {%s};\n#define TYRE_TALL %d\n' % (
    ','.join(str(min(range(len(ts.SIZES)), key=lambda k: abs(ts.SIZES[k][1] - v))) for v in range(32)), round(ts.TYRE_TALL * 128)))
