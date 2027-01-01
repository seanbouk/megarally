#!/usr/bin/env python3
"""The printed paper-craft cars: one small picture per panel, for the Mega CD graphics chip.
Placeholder art, standard library only; run by build.sh.

  python3 tools/gen_car.py OUTDIR
    -> stamps.bin   the pictures as 32x32 stamps, loaded at Word RAM + 0x20000
       maps.bin     one stamp map per picture (8x8 stamps, 128 bytes), at Word RAM + 0x8000
       panels.h     each car's size and where its panels sit, for the sub CPU
       car_sheet.ppm  all the pictures, to look at

Each car (art/cars/NAME/car.json) is a side profile pulled out to the car's width, so every panel but the sides runs the full
width. Model units: metres, x right, y up, z forwards. 16 texels a metre (32 for the wheels).
Colours are 2-13 of the car's palette (the shadow is 15 of palette 3, the VDP's own), because 0 is see-through and the rival shares its palette with
the timers, which use 1 and 15.
"""
import math, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from art import car_palettes, swap, CARS
OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
BODY, SIDE, DARK, GLASS, TYRE, HUB, TAIL, PALE, SHADOW, LAMP, STR1, STR2 = range(2, 14)
MID = .6                           # height of the point the car turns about
W = L = 0; P = []; CAR = None      # the car being drawn: see art.py
DIGIT7 = ['11111', '00001', '00010', '00100', '01000', '01000', '01000']


whole = lambda v: math.ceil(v - 1e-6)         # the car tool works out the same sizes


def paint(w, h, f):
    """w x h texels plus a one texel margin; f(x, y) in texels from the outline's corner, None = outside."""
    return [[f(x - .5, y - .5) or 0 for x in range(w + 2)] for y in range(h + 2)]


def across(h, f):                  # a full-width panel, h texels long; f gets metres across from the middle, and 0-1 down
    w = 2 * W * 16

    def g(x, y):
        if not (-.6 < x < w + .6 and -.6 < y < h + .6):
            return 0
        return f(min(max(x, .01), w - .01) / 16 - W, min(max(y / h, .001), .999), y)
    return paint(whole(w), whole(h), g)


stripes = lambda x: STR1 if .12 < x < .3 else STR2 if .3 < x < .42 else 0


def end(x, y, lamp, grille):       # the tail or nose. y: texels from the top
    if y < 1:
        return SIDE
    if 2 <= y < 5 and abs(x) > (.45 if grille else .38):
        return lamp if abs(x) < W - .07 else DARK
    if 2 <= y < 5 and grille:
        return TYRE if int(y) & 1 else DARK
    if 2 <= y < 5 and not grille and abs(x) < .3:
        return PALE
    return DARK


def side(right):
    def inside(z, y):
        c = False
        for i in range(8):
            (y0, z0), (y1, z1) = P[i], P[(i + 1) % 8]
            if (y0 <= y) != (y1 <= y) and z < z0 + (y - y0) * (z1 - z0) / (y1 - y0):
                c = not c
        return c

    top, belt = CAR.height, max(P[2][0], P[5][0])
    middle = (CAR.rear + CAR.front) / 2

    def g(tx, ty):
        z = tx / 16 - L
        if not right:
            z = -z
        y = top - ty / 16
        e = .55 / 16
        if not any(inside(z + a, y + b) for a, b in ((0, 0), (e, 0), (-e, 0), (0, e), (0, -e))):
            return 0
        if y > belt:                                                    # cabin: pillars and side windows
            if y > top - .08:
                return PALE
            back, fore = (P[i][1] + (P[j][1] - P[i][1]) * (y - P[i][0]) / (P[j][0] - P[i][0]) for i, j in ((2, 3), (5, 4)))
            if y > belt + .04 and back + .14 < z < fore - .1 and abs(z - middle + .1) > .05:
                return GLASS
            return BODY
        if y > belt - .08:
            return SIDE
        nx = z - middle if right else middle - z                        # race number on a pale door disc
        if -.36 < nx < .30 and .34 < y:
            c, r = int((nx + .19) * 16), int((belt - .10 - y) * 16)
            if 0 <= c < 5 and 0 <= r < 7 and DIGIT7[r][c] == '1' and nx > -.19:
                return TYRE
            return PALE
        for wz in (CAR.rear, CAR.front):                                       # wheel arches
            if math.hypot(z - wz, y - .3) < .40:
                return SHADOW
        if .50 < y < .59 + .06 * (z + 2) / 4:
            return STR1
        if .42 < y <= .50:
            return STR2
        if y < .28:
            return DARK
        return SIDE
    return paint(whole(2 * L * 16), whole((top - CAR.low) * 16), g)


def wheel():
    def g(x, y):                   # 11 texels radius
        dx, dy = x - 11, y - 11
        r = math.hypot(dx, dy)
        if r > 11:
            return 0
        if r > 7.5:
            return TYRE
        if r < 2:
            return DARK
        a = (math.atan2(dy, dx) / (2 * math.pi) * 4) % 1
        return HUB if a < .5 or r > 6.7 else DARK
    return paint(22, 22, g)


ln = lambda i: 16 * math.hypot(P[(i + 1) % 8][0] - P[i][0], P[(i + 1) % 8][1] - P[i][1])


def rows():      # full-width panels, drawn in this order, which is right from every angle: only the cabin can hide anything
    axle = lambda v: min(abs(v - (z + L) / (2 * L)) for z in (CAR.rear, CAR.front)) < .07
    return [  # profile edge (from, to), picture
        ('bonnet', 6, 5, across(ln(5), lambda x, v, y: stripes(x) or (TYRE if .55 < v < .72 and .45 < abs(x) < .7 else BODY))),
        ('boot', 2, 1, across(ln(1), lambda x, v, y: stripes(x) or BODY)),
        ('screen', 5, 4, across(ln(4), lambda x, v, y: PALE if v > .9 else BODY if abs(x) > W - .09 else GLASS)),
        ('rearwin', 3, 2, across(ln(2), lambda x, v, y: BODY if abs(x) > W - .13 or v > .88 else GLASS)),
        ('roof', 4, 3, across(ln(3), lambda x, v, y: stripes(x) or (DARK if v < .14 and abs(x) < .3 else PALE))),
        ('nose', 6, 7, across(ln(6), lambda x, v, y: end(x, y, LAMP, True))),
        ('tail', 1, 0, across(ln(0), lambda x, v, y: end(x, y, TAIL, False))),
        ('under', 0, 7, across(2 * L * 16, lambda x, v, y: HUB if abs(x) < .09 and v < .7 else TYRE if abs(x) < .3 and .7 < v < .9
                               else TYRE if abs(x) > W - .25 and axle(v) else DARK)),
    ]


# Word RAM, from its start: maps at 0x8000, stamps from 0x20000. Stamps and maps that are the same are shared
MAPS, STAMPS = 0x8000, 0x20000
blank = b'\0' * 512
stamps, maps, sheet = {blank: 0}, {}, []


def add(img):
    """cut a picture into stamps (numbered down each column of cells) and make its map; it starts at (32, 32)"""
    m = [0] * 64                   # 0: the chip doesn't draw stamp 0
    sheet.append(img)
    for sy in range(0, len(img), 32):
        for sx in range(0, len(img[0]), 32):
            px = lambda x, y: img[sy + y][sx + x] if sy + y < len(img) and sx + x < len(img[0]) else 0
            data = b''.join(bytes(px(cx + x, cy + y) << 4 | px(cx + x + 1, cy + y) for y in range(8) for x in range(0, 8, 2))
                            for cx in range(0, 32, 8) for cy in range(0, 32, 8))
            if data != blank:
                m[(1 + sy // 32) * 8 + 1 + sx // 32] = (STAMPS + stamps.setdefault(data, len(stamps)) * 512) // 128
    return (MAPS + 128 * maps.setdefault(struct.pack('>64H', *m), len(maps))) >> 2


u = lambda m: round(m * 1024)      # model position: 1/1024 m
cm = lambda m: round(m * 128)      # as the handling has it: 1/128 m


def pic(img, w, h):
    """a picture whose outline is w x h texels: where its middle is, half its size with the edge's ragged texel, its map"""
    return '{ %d, %d, %d, %d, 0x%x }' % (round((33 + w / 2) * 2 ** 19), round((33 + h / 2) * 2 ** 19), round((w / 2 + 1) * 256), round((h / 2 + 1) * 256), add(img))


# ---- the banner over the start line, art/banner.png: four of them, each 12m wide and 0.8m high, in our car's palette: 1 is black, 14 white, 15 grey, 12 and 13 its stripes
FONT = {'S': ('01111', '10000', '10000', '01110', '00001', '00001', '11110'), 'T': ('11111', '00100', '00100', '00100', '00100', '00100', '00100'),
        'P': ('11110', '10001', '10001', '11110', '10000', '10000', '10000'), 'F': ('11111', '10000', '10000', '11110', '10000', '10000', '10000'),
        'I': ('01110', '00100', '00100', '00100', '00100', '00100', '01110'), 'N': ('10001', '11001', '10101', '10101', '10011', '10001', '10001'),
        'H': ('10001', '10001', '10001', '11111', '10001', '10001', '10001'), '2': ('01110', '10001', '00001', '00110', '01000', '10000', '11111'),
        '3': ('11110', '00001', '00001', '01110', '00001', '00001', '11110'), 'A': ('01110', '10001', '10001', '11111', '10001', '10001', '10001'),
        'R': ('11110', '10001', '10001', '11110', '10100', '10010', '10001'), 'L': ('10000', '10000', '10000', '10000', '10000', '10000', '11111'),
        ' ': ('00000',) * 7}
BW, BH, WORDS = 192, 64, ('START', 'LAP 2', 'LAP 3', 'FINISH')


def banner_px(x, y):
    word, y = WORDS[y // 16], y % 16
    end = min(x, BW - 1 - x)
    if end < 32:
        return 14 if (end // 8 + y // 8) & 1 else 1
    if end < 36:
        return 12
    x -= (BW - (18 * len(word) - 3)) // 2
    if 0 <= x < 18 * len(word) and x % 18 < 15 and 1 <= y < 15 and FONT[word[x // 18]][(y - 1) // 2][x % 18 // 3] == '1':
        return 14 if y < 9 else 15
    return 1


TYRE_H = .45
PALS = car_palettes()
o = ['/* made by tools/gen_car.py. Positions 1/1024 m, directions 1/16384; the last line of each car 1/128 m */',
     '#define NCARS %d' % len(CARS), 'static const Pic wheel = %s;' % pic(swap('car-wheel', wheel(), PALS[0], new_colours=False, slots=range(2, 14))[0], 22, 22),
     '#define WHEEL_Y %d\n#define TYRES_Y %d' % (u(.33 - MID), u(TYRE_H / 2 - MID)), '#define BANNER_W %d\n#define BANNER_H %d\n#define banner_map 0x%x' % (BW, BH, add(swap('banner', [[banner_px(x, y) for x in range(BW)] for y in range(BH)], PALS[0][:14] + [0xEEE, 0xAAA], new_colours=False)[0])),
     'static const Model models[NCARS] = {']
for CAR, pal in zip(CARS, PALS):
    P, W, L = CAR.P, CAR.W, CAR.L
    FULL = 2 * W * 16
    tall = CAR.height - CAR.low
    mine = lambda name, img: swap('cars/%s/%s' % (CAR.folder, name), img, pal, new_colours=False, slots=range(2, 14))[0]      # the picture in art/: docs/art.md
    o.append('{   { /* %s */' % CAR.name)
    for name, a, b, img in rows():
        (y0, z0), (y1, z1) = P[a], P[b]
        d = math.hypot(y1 - y0, z1 - z0)
        # viewed from outside with the left edge at -x, or at +x where the panel faces the other way
        o.append('    { %d, %d, %d, %d, %d, %s },  /* %s */' % (name == 'nose', u((y0 + y1) / 2 - MID), u((z0 + z1) / 2), round((y1 - y0) / d * 16384), round((z1 - z0) / d * 16384),
                                                                pic(mine(name, img), FULL, d * 16), name))
    o.append('  }, {  /* left, right, then both at half the length for seeing nearly end on */')
    left, right = mine('left', side(False)), mine('right', side(True))
    for half in (0, 1):
        for s, img in ((-1, left), (1, right)):
            if half:
                img = [[0] + [row[x] or (row[x + 1] if x + 1 < len(row) else 0) for x in range(1, len(row) - 1, 2)] + [0] for row in img]
            o.append('    { %d, %d, 0, %s },' % (u(s * W), u(CAR.low + tall / 2 - MID), pic(img, L * 16 if half else 2 * L * 16, tall * 16)))
    # the tyres seen end on are a separate panel so the body can move on its springs; the body covers their tops
    o.append('  }, %s,' % pic(across(TYRE_H * 16, lambda x, v, y: TYRE if W - .27 < abs(x) < W - .02 else 0), FULL, TYRE_H * 16))
    o.append('  %s,  /* shadow: the colour that darkens what is behind it */' % pic(across(2 * L * 16, lambda x, v, y: 15), FULL, 2 * L * 16))
    o.append('  %d, { %d, %d }, %d,' % (u(W + .02), u(CAR.rear), u(CAR.front), u(L - .05)))
    o.append('  %d, %d, %d, { %d, %d } },' % (cm(L), cm(W), cm(W - .08), cm(CAR.rear), cm(CAR.front)))
o.append('};')
# ---- boxes and boards beside the road: tools/trackside.py
import trackside as ts
cells = swap('trackside', ts.sheet(), [0] * 10 + ts.PAL, new_colours=False, slots=range(10, 16))[0]


def face(pic, wide, high):             # its map; its size in texels; texels a metre across and down, 1/1024
    if not pic:
        return '{0,0,0,0,0}'
    ks, w, h = pic
    img = [[cells[y][ks[x // 32] * 32 + x % 32] for x in range(w)] for y in range(h)]
    return '{0x%x,%d,%d,%d,%d}' % (add(img), w, h, round(w / wide * 1024), round(h / high * 1024))


n_sheet = len(sheet)
o.append('static const Kind kinds[] = {')
for name, (l, w, tall, end, along, top) in ts.KINDS.items():
    o.append('  { %d, %d, %d, %s, %s, %s },  /* %s */' % (cm(l), cm(w), cm(tall), face(end, 2 * w, tall), face(along, 2 * l, tall) if l else face(None, 0, 0), face(top, 2 * l + .12, 2 * w + .12), name))
o.append('};')
del sheet[n_sheet:]                    # they have their own picture: art/trackside.png
open(OUT + '/panels.h', 'w').write('\n'.join(o) + '\n')
s, m = b''.join(stamps), b''.join(maps)
assert len(s) <= 0x20000, "the cars' pictures are too big: %d of 131072 bytes" % len(s)
assert len(m) <= 0x8000
open(OUT + '/stamps.bin', 'wb').write(s)
open(OUT + '/maps.bin', 'wb').write(m)
print('cars: %d, %d pictures, %.1fKB of 128, maps %.1fKB of 32' % (len(CARS), len(maps), len(s) / 1024, len(m) / 1024))

col = [(60, 60, 90)] * 2 + [(255, 255, 255), (220, 220, 220), (150, 150, 180), (40, 70, 110), (36, 36, 36), (180, 180, 180), (255, 40, 40),
                           (255, 255, 220), (20, 20, 20), (255, 255, 180), (230, 110, 0), (0, 130, 130), (0, 0, 0), (0, 0, 0)]
w, h = 76 * 14, 76 * (len(sheet) // 14 + 1)
big = [[(60, 60, 90)] * w for _ in range(h)]
for i, img in enumerate(sheet):
    for y, r in enumerate(img):
        for x, c in enumerate(r):
            big[i // 14 * 76 + y][i % 14 * 76 + x] = col[c]
open(OUT + '/car_sheet.ppm', 'wb').write(b'P6 %d %d 255\n' % (w, h) + bytes(v for r in big for p in r for v in p))
