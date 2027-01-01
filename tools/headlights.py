"""The headlights' beam, for plane A at night: see disc/game/night.h. A row of cells for each distance; only its right half, as the left's the same flipped.
Cells it lights are high priority; dithering with black brings them down to half brightness, which is what everything outside is at."""
FROM, BEAMS = 13, 46                                            # the first row's scale, in quarter pixels a metre: 79m from the camera, 63 from the car. Up to 17m
EDGE = 6                                                        # cells that can differ, to the right of those
LAMP = 17.8                                                     # the lamps, metres from the camera
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]


def half_width(z):                                              # pixels
    return (.8 + .3 * max(0, z - LAMP)) * 256 / z


def dark(x, z):                                                 # how much is black, 0-8 of 16
    end = (z + 16 * (x / half_width(z)) ** 2 - 44) / 32         # it gives out from 44m to 74m in the middle, sooner at the sides
    edge = (x - half_width(z) + 7) / 12
    return max(0, min(8, 8 * max(end, edge)))


def cells():
    """the tiles, a byte a line, bit 7 on the left, four lines, as they repeat; and for each row: how many cells all the same, their tile, then the EDGE after; 255 is nothing"""
    tiles, rows = [], []
    for i in range(BEAMS):
        z = 256 / ((FROM + i + .5) / 4)
        row = []
        for c in range(32):
            if all(dark(c * 8 + x + .5, z) >= 6.5 for x in range(8)):
                row.append(255); continue
            t = bytes(sum((BAYER[(y & 3) * 4 + (x & 3)] < round(dark(c * 8 + (x | 1), z))) << (7 - x) for x in range(8)) for y in range(4))
            if t not in tiles:
                tiles.append(t)
            row.append(tiles.index(t))
        n = 0
        while n < 31 and row[n] == row[0] and row[0] != 255:
            n += 1
        assert all(v == 255 for v in row[n + EDGE:]), 'raise EDGE'
        rows.append([n, row[0]] + row[n:n + EDGE])
    off = [0, 255] + [255] * EDGE
    return tiles, [off] + rows + [off] * (48 - 1 - BEAMS)       # 48 rows of cells: 24, the sky's 16, 24 more
