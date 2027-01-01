"""Things beside the road: boxes and boards, which the graphics chip draws, and stacks of tyres, which are sprites at ten sizes.
Used by gen_car.py (pictures, sizes) and gen_game.py (where they stand, tyres). See disc/game/props.h and docs/how-it-works.md."""
import math

md = lambda r, g, b: b << 9 | g << 5 | r << 1
BLACK, GREY, WHITE, DARK, RED, YELLOW = range(10, 16)           # the backdrop's palette: 1-9 are the backdrop's own
PAL = [md(1, 1, 1), md(3, 3, 4), md(7, 7, 7), md(3, 0, 0), md(6, 1, 1), md(7, 6, 1)]

# ---- art/trackside.png: eight 32x32 pictures
LETTERS = {'R': ('110', '101', '110', '101', '101'), 'A': ('010', '101', '111', '101', '101'), 'L': ('100', '100', '100', '100', '111'), 'Y': ('101', '101', '010', '010', '010')}


def cell(k, x, y):
    if k == 0:                      # container: its side, 28 high. It repeats
        return DARK if y < 2 or y > 25 or x % 4 == 0 else RED
    if k == 1:                      # its end: two doors, 28x28
        if x > 27 or y > 27:
            return 0
        return BLACK if x in (0, 27, 13, 14) or y in (0, 27) else GREY if x in (9, 18) else DARK
    if k == 2:                      # its roof, 28 high, lightest
        return WHITE if y in (0, 27) else RED if x % 8 else DARK
    if k == 3:                      # hut: its side. It repeats
        return RED if y < 4 else BLACK if 9 < y < 19 and 7 < x < 24 and x not in (15, 16) else GREY if y > 28 else WHITE
    if k == 4:                      # its end
        return DARK if y < 4 else BLACK if 10 < x < 21 and y > 10 else GREY
    if k in (5, 6):                 # sign, 64x32: a board on two legs
        x += (k - 5) * 32
        if y > 20:
            return GREY if x in (8, 9, 54, 55) else 0
        if y < 3 or y > 17:
            return BLACK if (x // 3 + (y > 1)) & 1 else WHITE
        tx, ty = (x - 5) // 3, (y - 5) // 2
        if 0 <= tx < 20 and tx % 4 < 3 and 0 <= ty < 5 and x >= 5 and y >= 5 and LETTERS['RALLY'[tx // 4]][ty][tx % 4] == '1':
            return BLACK
        return YELLOW
    if y > 15:                      # hoarding, 32x16: arrows. It repeats
        return 0
    return BLACK if y > 13 else RED if (x - abs(y - 6.5)) % 16 < 8 else WHITE


def sheet():
    return [[cell(x // 32, x % 32, y) for x in range(256)] for y in range(32)]


# ---- what there is. Half its length along its own heading, half its width, its height, metres; then pictures for its ends, sides and roof: (cells, width, height) in the sheet.
# The box's long side is its length. A board has no length, and is seen from the front and back
KINDS = {
    'block': (1.25, 1.25, 2.5, ([1], 28, 28), ([0], 32, 28), ([2], 32, 28)),
    'container': (3, 1.25, 2.5, ([1], 28, 28), ([0, 0], 64, 28), ([2, 2], 64, 28)),
    'hut': (3.5, 2.5, 3.5, ([4], 32, 32), ([3, 3], 64, 32), ([2, 2], 64, 28)),
    'sign': (0, 2, 3, ([5, 6], 64, 32), None, None),
    'big sign': (0, 4, 5.5, ([5, 6], 64, 32), None, None),
    'hoarding': (0, 3, 1.1, ([7, 7, 7], 96, 16), None, None),
    'long hoarding': (0, 5, 1.6, ([7, 7, 7, 7, 7], 160, 16), None, None),
}
NAMES = list(KINDS)

# which piece of the course (4m each), which side (-1 left), metres from the middle of the road to its middle, how far it's turned from the road, degrees.
# Only the nearest is drawn, so they're at least 20 pieces apart, and none is near the line, where the banner needs the memory
PROPS = {
    'FLAT RING': [(14, 1, 8, 0, 'block'), (34, 1, 8.5, 0, 'sign'), (54, -1, 8, 0, 'container'), (75, 1, 7, 90, 'hoarding'), (97, -1, 10.5, 0, 'hut'),
                  (119, 1, 12, 0, 'big sign'), (140, 1, 9.5, 35, 'container'), (162, -1, 7.5, 90, 'long hoarding'), (184, 1, 10.5, 0, 'hut')],
    'NIGHT': [(18, 1, 8, 0, 'container'), (44, -1, 8.5, 0, 'sign'), (70, 1, 10.5, 0, 'hut'), (98, -1, 8, 0, 'block'), (126, 1, 12, 0, 'big sign'), (154, -1, 9.5, 35, 'container'), (182, 1, 7, 90, 'hoarding'), (210, -1, 10.5, 0, 'hut')],
    'CHANGING': [(18, 1, 8, 0, 'container'), (44, -1, 8.5, 0, 'sign'), (70, 1, 10.5, 0, 'hut'), (98, -1, 8, 0, 'block'), (126, 1, 12, 0, 'big sign'), (154, -1, 9.5, 35, 'container'), (182, 1, 7, 90, 'hoarding'), (210, -1, 10.5, 0, 'hut')],
    'CRESTS': [(14, 1, 8.5, 0, 'sign'), (45, -1, 8, 0, 'container'), (72, 1, 7, 90, 'hoarding'), (100, 1, 10.5, 0, 'hut'), (130, -1, 12, 0, 'big sign'), (160, 1, 8, 0, 'block'), (190, -1, 9, 25, 'container')],
}
TYRES = {'FLAT RING': (3, 5), 'CRESTS': (3, 5), 'CHANGING': (3, 3)}      # how many of the course's tightest bends get them, and how many rows of three: fewer in fog, which leaves less time. None at night
TYRE_OUT = 6.6                                                  # from the middle of the road

# ---- art/tyres.png: a stack at each size, 24x32 cells, standing on the bottom of the cell in the middle of its own tiles
TYRE_TALL = 1.1                                                 # metres
SIZES = [(3, 4), (3, 5), (4, 6), (5, 8), (7, 10), (9, 13), (11, 16), (14, 20), (17, 25), (21, 31)]
TILES = [((w + 7) // 8, (h + 7) // 8) for w, h in SIZES]


def stack(x, y):                    # x -1 to 1, y 0 (top) to 1
    lid = .11
    def inside(cy):
        return x * x + ((y - cy) / lid) ** 2
    if inside(lid) <= 1:
        return BLACK if inside(lid) > .3 else GREY if inside(lid) > .22 else BLACK
    if y < lid or y > 1 - lid and inside(1 - lid) > 1:
        return 0
    down = (y - lid - lid * math.sqrt(max(0, 1 - x * x))) / (1 - 2 * lid) * 4           # which tyre, and how far down it
    k, part = int(down), down % 1
    if part > .8:
        return BLACK
    return (WHITE if part < .6 else GREY) if k in (1, 3) else GREY if part < .35 and abs(x) < .8 else BLACK


def tyre_sheet():
    img = [[0] * 240 for _ in range(32)]
    for i, ((w, h), (tw, th)) in enumerate(zip(SIZES, TILES)):
        left = i * 24 + (tw * 8 - w) // 2
        for py in range(h):
            for px in range(w):
                c = [stack((px + (a + .5) / 4) / w * 2 - 1, (py + (b + .5) / 4) / h) for a in range(4) for b in range(4)]
                best = max(set(c), key=c.count)
                img[32 - h + py][left + px] = best
    return img


def tyre_tiles(img):
    at, out = [], b''
    for i, (tw, th) in enumerate(TILES):
        at.append(len(out) // 32)
        for cx in range(tw):
            for cy in range(th):
                out += bytes(img[32 - th * 8 + cy * 8 + y][i * 24 + cx * 8 + x] << 4 | img[32 - th * 8 + cy * 8 + y][i * 24 + cx * 8 + x + 1] for y in range(8) for x in range(0, 8, 2))
    return at, out


def in_fog(fog, thick):
    """Each size is seen at one distance, so it's drawn in the colours it has there. Backdrop colours 2-7: black to fog in five steps, and white; 9 is the fog.
    Returns C lists: for each size, what its black, grey and white become; and the colours"""
    mix = lambda a, b, t: sum(round((a >> k & 7) + ((b >> k & 7) - (a >> k & 7)) * t) << k for k in (1, 5, 9))
    out = []
    for w, h in SIZES:
        away = 256 * TYRE_TALL / h                                # metres; fog as set_weather() in weather.h has it
        full, clear = 145 - 9 * thick, 24 - 2 * thick
        f = min(1, max(0, (away - clear) / (full - clear)))
        step = lambda v: (2, 3, 4, 5, 6, 9)[round(v * 5)]
        out.append('{%d,%d,%d}' % (step(f), step(.4 + .6 * f), 7 if f < .8 else 9))
    return ','.join(out), ','.join(str(v) for v in [mix(PAL[0], fog, i / 5) for i in range(5)] + [PAL[2]])


# ---- where everything stands
def place(name, pts, head, turn):
    """C lines for one course: props, rows of tyres, and what's solid"""
    n = len(pts)
    u = lambda m: round(m * 128)
    a16 = lambda r: (round(r * 65536 / (2 * math.pi)) + 32768) % 65536 - 32768
    at = lambda i, out: (pts[i][0] + math.cos(head[i]) * out, pts[i][1] - math.sin(head[i]) * out)
    props, rows, solid = [], [], []
    for i, side, out, turned, kind in PROPS.get(name, []):
        assert 4 <= i < n - 34, 'too near the line for a %s' % kind
        x, z = at(i, side * out)
        h = a16(head[i] + math.radians(turned) * (1 if turned == 90 else side))
        l, w = KINDS[kind][:2]
        props.append((i, u(x), u(z), h, NAMES.index(kind)))
        solid.append((i, u(x), u(z), h, u(max(l, .15)), u(w), 0))
    assert all(b[0] - a[0] >= 19 for a, b in zip(props, props[1:])), 'too close together'
    used = set()
    bends, long = TYRES.get(name, (0, 0))
    for _ in range(bends):
        k = max((i for i in range(4, n - 6) if i not in used), key=lambda i: abs(turn[i]))
        used |= set(range(k - 16, k + 17))
        side = -1 if turn[k] > 0 else 1                           # outside the bend
        for i in range(k - long // 2, k + long // 2 + 1):
            (x0, z0), (x1, z1) = at(i, side * TYRE_OUT), at(i + 1, side * TYRE_OUT)
            c = 3                                                 # props.h counts on three, and on each row starting where the last one ended
            dx, dz = (x1 - x0) / c, (z1 - z0) / c
            rows.append((i, u(x0), u(z0), u(dx), u(dz), c))
            solid.append((i, u((x0 + x1) / 2), u((z0 + z1) / 2), a16(math.atan2(dx, dz)), u(math.hypot(x1 - x0, z1 - z0) / 2), 48, 1))
    return [sorted(v) for v in (props, rows, solid)]
