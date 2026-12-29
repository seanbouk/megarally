"""The game's pictures are the PNGs in art/: edit those. If one is missing, the build draws the
placeholder again and puts it there. Standard library only. See docs/art.md.

PNGs can be indexed (16 colours, used as they are) or plain RGB/RGBA (matched to the palette, adding
new colours where the old ones aren't used). Clear pixels are colour 0. The Mega Drive has 8 levels
each of red, green and blue, so colours are rounded to those.
"""
import os, struct, sys, zlib

ART = os.environ.get('ART', '')          # the art folder; without it, just the placeholders
rgb = lambda c: tuple(round((c >> s & 7) * 255 / 7) for s in (1, 5, 9))          # Mega Drive colour -> 0-255 each
md3 = lambda r, g, b: round(b * 7 / 255) << 9 | round(g * 7 / 255) << 5 | round(r * 7 / 255) << 1


def write_png(path, img, pal):
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    pal = (list(pal) + [0] * 16)[:16]
    raw = b''.join(b'\0' + bytes(r) for r in img)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(img[0]), len(img), 8, 3, 0, 0, 0))
                           + chunk(b'PLTE', bytes(v for c in pal for v in rgb(c))) + chunk(b'tRNS', b'\0') + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


def read_png(path):
    """-> rows of indexes and a palette of (r, g, b), or rows of (r, g, b, a) and None"""
    d = open(path, 'rb').read()
    if d[:8] != b'\x89PNG\r\n\x1a\n':
        sys.exit('%s is not a PNG' % path)
    at, data, pal, clear = 8, b'', None, b''
    while at < len(d):
        n, t = struct.unpack('>I4s', d[at:at + 8]); body = d[at + 8:at + 8 + n]; at += n + 12
        if t == b'IHDR':
            w, h, depth, kind, _, _, lace = struct.unpack('>IIBBBBB', body)
        elif t == b'PLTE':
            pal = [tuple(body[i:i + 3]) for i in range(0, n, 3)]
        elif t == b'tRNS':
            clear = body
        elif t == b'IDAT':
            data += body
    if lace or kind not in (2, 3, 6) or (depth != 8 and kind != 3):
        sys.exit('%s: save it as an 8-bit RGB, RGBA or indexed PNG, not interlaced' % path)
    bpp = {2: 3, 3: 1, 6: 4}[kind]
    stride = (w * bpp * depth + 7) // 8
    raw, prev, rows = zlib.decompress(data), bytearray(stride), []
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a, b, c = line[i - bpp] if i >= bpp else 0, prev[i], prev[i - bpp] if i >= bpp else 0
            if f == 4:
                p = a + b - c
                q = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            line[i] = (line[i] + (0, a, b, (a + b) // 2, q if f == 4 else 0)[f]) & 255
        prev = line
        if kind == 3:
            px = [line[x * depth // 8] >> (8 - depth - x * depth % 8) & ((1 << depth) - 1) for x in range(w)]
            rows.append(px)
        else:
            rows.append([tuple(line[x * bpp:x * bpp + 3]) + ((line[x * 4 + 3],) if bpp == 4 else (255,)) for x in range(w)])
    if kind == 3 and max(map(max, rows)) > 15:          # more than 16 colours in its palette: go by colour instead
        rows, pal = [[pal[v] + (clear[v] if v < len(clear) else 255,) for v in r] for r in rows], None
    return rows, pal


def nearest(c, pal):
    return min(range(1, len(pal)), key=lambda i: sum((a - b) ** 2 for a, b in zip(c, rgb(pal[i]))))


def swap(name, img, pal, new_colours=True, slots=range(1, 16)):
    """The picture to use for 'name', and its palette: art/name.png, or img if it isn't there (which is then saved there)."""
    pal = (list(pal) + [0] * 16)[:16]
    path = os.path.join(ART, name + '.png')
    if ART and os.path.exists(path):
        rows, own = read_png(path)
        if (len(rows[0]), len(rows)) != (len(img[0]), len(img)):
            sys.exit('art/%s.png is %dx%d, but it has to be %dx%d' % (name, len(rows[0]), len(rows), len(img[0]), len(img)))
        if own and new_colours:
            pal = ([md3(*c) for c in own] + [0] * 16)[:16]
            img = rows
        else:
            if own:
                rows = [[own[v] + (255 if v else 0,) for v in r] for r in rows]
            seen = {}
            for r in rows:
                for c in r:
                    if c[3] >= 128:
                        seen[md3(*c[:3])] = seen.get(md3(*c[:3]), 0) + 1
            if new_colours:
                if len(seen) > len(slots):
                    sys.exit('art/%s.png has %d colours after rounding to the Mega Drive\'s; the most is %d' % (name, len(seen), len(slots)))
                spare = [i for i in slots if pal[i] not in seen]
                for c in sorted(seen, key=lambda c: -seen[c]):
                    if c not in [pal[i] for i in slots]:
                        pal[spare.pop(0)] = c
            limited = [0] + [pal[i] for i in slots]
            to = {c: slots[nearest(rgb(c), limited) - 1] for c in seen}
            img = [[to[md3(*c[:3])] if c[3] >= 128 else 0 for c in r] for r in rows]
    elif ART:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        write_png(path, img, pal)
        print('art/%s.png was missing: placeholder put there' % name)
    return img, pal


# ---- the cars' colours: a picture 12 wide, one row for each car, one pixel for each of colours 2-13
md = lambda r, g, b: b << 9 | g << 5 | r << 1
FIXED = {5: md(1, 2, 3), 6: md(1, 1, 1), 7: md(5, 5, 5), 8: md(7, 1, 1), 10: md(0, 0, 0), 11: md(7, 7, 5)}     # glass, tyre, hub, tail light, shade, lamp


# ---- the cars. Sizes in metres: length, width, height and wheelbase from published figures (docs/cars.md); the front
# overhang and the outline are by eye. Outline, z measured from the tail: tail's top edge; bottom of the rear
# window (y, z); back and front of the roof (z); bottom of the windscreen (y, z); nose's top edge.
class Car:
    def __init__(c, name, code, folder, size, front, outline, paint):
        c.name, c.code, c.folder, c.paint = name, code, folder, paint
        c.length, c.width, c.height, c.base = size
        c.L, c.W, h = c.length / 2, c.width / 2, c.height
        tail, (wy, wz), rear, fore, (sy, sz), nose = outline
        c.front = c.L - front; c.rear = c.front - c.base              # the axles, from the middle of the body
        # clockwise from the bottom of the tail: tail, boot, rear window, roof, windscreen, bonnet, nose
        c.P = [(.2, -c.L), (tail, -c.L), (wy, wz - c.L), (h, rear - c.L), (h, fore - c.L), (sy, sz - c.L), (nose, c.L), (.2, c.L)]


# paint: body, side, dark, pale, two stripes
CARS = [
    Car('037', '37', '037', (3.915, 1.85, 1.245, 2.44), .80, (.85, (.88, .55), 1.3, 2.05, (.80, 2.75), .60),
        [md(7, 7, 7), md(6, 6, 6), md(4, 4, 5), md(7, 7, 6), md(6, 3, 0), md(0, 3, 3)]),
    Car('S1', 'S1', 's1', (4.24, 1.86, 1.344, 2.204), 1.0, (.92, (.94, .40), 1.05, 1.95, (.90, 2.6), .72),
        [md(6, 5, 1), md(5, 4, 1), md(4, 2, 0), md(7, 7, 6), md(1, 1, 1), md(6, 1, 0)]),
    Car('METRO', 'MG', 'metro', (3.657, 1.87, 1.5, 2.391), .66, (.95, (.98, .12), .45, 1.85, (.95, 2.5), .68),
        [md(2, 3, 7), md(1, 2, 6), md(1, 1, 4), md(6, 6, 7), md(7, 7, 7), md(6, 1, 1)]),
    Car('R5 TURBO', 'R5', 'renault5', (3.664, 1.752, 1.323, 2.43), .68, (.88, (.90, .12), .52, 1.75, (.86, 2.4), .66),
        [md(6, 1, 1), md(5, 0, 1), md(3, 0, 1), md(7, 7, 6), md(7, 7, 7), md(7, 5, 1)]),
    Car('RS2000', 'RS', 'rs2000', (4.14, 1.595, 1.385, 2.405), .82, (.88, (.90, .80), 1.3, 2.25, (.88, 2.8), .64),
        [md(7, 3, 0), md(6, 2, 0), md(4, 1, 0), md(7, 7, 6), md(1, 1, 1), md(7, 7, 7)]),
    Car('M3', 'M3', 'm3', (4.345, 1.68, 1.37, 2.565), .78, (.92, (.93, .88), 1.4, 2.4, (.90, 3.0), .72),
        [md(4, 2, 6), md(3, 1, 5), md(2, 1, 3), md(7, 7, 6), md(7, 7, 7), md(6, 5, 1)]),
    Car('190E', '19', '190e', (4.43, 1.706, 1.361, 2.665), .80, (.90, (.93, .95), 1.5, 2.55, (.90, 3.15), .72),
        [md(3, 3, 4), md(2, 2, 3), md(1, 1, 2), md(7, 7, 6), md(6, 1, 1), md(6, 6, 6)]),
    Car('CELICA', 'GT', 'celica', (4.42, 1.745, 1.305, 2.525), .98, (.92, (.94, .42), 1.35, 2.2, (.84, 3.0), .58),
        [md(1, 5, 5), md(1, 4, 4), md(0, 2, 3), md(7, 7, 6), md(7, 7, 7), md(6, 3, 0)]),
    Car('SAAB 99', '99', 'saab99', (4.45, 1.69, 1.435, 2.473), .98, (.86, (.90, .65), 1.45, 2.4, (.92, 2.9), .74),
        [md(1, 4, 2), md(1, 3, 2), md(0, 2, 1), md(7, 7, 6), md(6, 5, 1), md(7, 7, 7)]),
]


def car_palettes():
    pals = []
    for paint in [c.paint for c in CARS]:
        p = [0] * 16
        for i, c in FIXED.items():
            p[i] = c
        p[2], p[3], p[4], p[9], p[12], p[13] = paint
        pals.append(p)
    path = os.path.join(ART, 'car-colours.png')
    if ART and os.path.exists(path):
        rows, own = read_png(path)
        if (len(rows[0]), len(rows)) != (12, len(pals)):
            sys.exit('art/car-colours.png has to be 12x%d' % len(pals))
        pals = [[0, 0] + [md3(*(own[v] if own else v[:3])) for v in r] + [0, 0] for r in rows]
    elif ART:
        os.makedirs(ART, exist_ok=True)
        chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
        raw = b''.join(b'\0' + bytes(v for c in p[2:14] for v in rgb(c)) for p in pals)
        open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 12, len(pals), 8, 2, 0, 0, 0))
                                                             + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
    return pals
