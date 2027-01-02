"""The headlights' beam, for plane A at night: see disc/game/night.h. A row of cells for each width, and for each step of its fading away; only its right half, as the left's
the same flipped. Cells it lights are high priority; dithering with black brings them down to half brightness, which is what everything outside is at."""
REACH, STEP, FADES = 29, 6, 5                                   # metres from the wedge's point: where it starts to fade, each step of that, how many
NARROW = [4, 7, 10, 13, 16, 20, 24, 29, 35, 42]                 # half widths, pixels: these never fade
WIDE = [50, 58, 68, 84, 110, 176]
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]


def dark(x, w, level):                                          # how much is black, 0-8 of 16
    end = (level - .5 + (2.5 * (x / w) ** 2 if w < 100 else 0)) / FADES if level else 0         # sooner at the sides
    edge = (x - w + min(7, w / 2)) / min(12, w)
    return max(0, min(8, 8 * max(end, edge)))


def cells():
    """the tiles, a byte a line, bit 7 on the left, four lines, as they repeat; for each row: how many cells all the same, their tile, then those after, with
    bit 7 on the last; 127 is nothing;
    and where the row for each width (half, in fours) at each step of fading is"""
    tiles, rows, where = [], [], {}
    for level in range(FADES + 1):
        for w in (WIDE if level else NARROW + WIDE):
            row = []
            for c in range(32):
                if all(dark(c * 8 + x + .5, w, level) >= 6.5 for x in range(8)):
                    row.append(255); continue
                t = bytes(sum((BAYER[(y & 3) * 4 + (x & 3)] < round(dark(c * 8 + (x | 1), w, level))) << (7 - x) for x in range(8)) for y in range(4))
                if t not in tiles:
                    tiles.append(t)
                row.append(tiles.index(t))
            n = 0
            while n < 31 and row[n] == row[0] and row[0] != 255:
                n += 1
            rest = [v for v in row[n:] if v != 255]
            assert row[n:n + len(rest)] == rest and len(tiles) < 127
            rows.append([n, row[0]] + rest)
            at = len(rows)                                      # row 0 is nothing; the sky's are 24-39
            where[level, w] = (at + (16 if at >= 24 else 0)) * 8
    assert len(rows) <= 47
    table = [[where[level, min(WIDE if level else NARROW + WIDE, key=lambda w: abs(w - (i * 4 + 2)))] for i in range(WIDE[-1] // 4 + 1)] for level in range(FADES + 1)]
    rows = [[0, 127]] + rows + [[0, 127]] * (47 - len(rows))
    return tiles, [r[:-1] + [r[-1] | 128] for r in rows], table


def halo():                                                     # the glare, 32x32, a bit a pixel, in the order of a sprite's tiles
    b = lambda x, y: BAYER[(y & 3) * 4 + (x & 3)] < 15 * (1 - ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** .5 / 16)
    return bytes(sum(b(tx * 8 + x, ty * 8 + y) << (7 - x) for x in range(8)) for tx in range(4) for ty in range(4) for y in range(8))
