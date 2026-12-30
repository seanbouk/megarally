"""How art/canopy.png is laid out. gen_game.py reads the picture; this file, run by itself, draws it from art/trees/side.png:

  python tools/canopy.py          (Windows Python, needs Pillow and numpy) -> art/canopy.png

It's a carpet of treetops seen from a low angle. Each strip is one row of overlapping crowns, already drawn the way they look
from the car (that's the reverse of the skew: a strip is never slanted, only stretched up and down), with a gap
in the middle for the road. There's a strip for every 4 pixels of gap (8 for the nearest), and the trees grow with it. The game lays the strips
one above the other, each covering the bottom of the one behind (roof.h).
"""
PITCH = .7                      # from one tree to the next, as a share of half the gap
LAP = 1.35                      # how wide a tree is, as a share of that: over 1, so they overlap
BIGGEST = 72                    # and the most the pitch can be, pixels
STRIPS = []                     # (half the gap, how many rows, first row)
_y, _w = 0, 8
while _w <= 176:
    _h = 4 if _w < 24 else 8 if _w < 88 else 16                  # (lined up with the 8x8 tiles, to share them)
    STRIPS.append((_w, _h, _y))
    _y += _h
    _w += 4 if _w < 104 else 8
STEMS = {}                      # half the gap: a row of just trunks, for under the nearest trees, where nothing's in front
for _w, _h, _ in STRIPS:
    if _w >= 96:
        STEMS[_w] = _y
        _y += 1
CLEAR_ROW = _y                  # from here down it's all clear
assert CLEAR_ROW < 384, _y
# the shade between crowns: 8x8 so it costs next to no tiles. '.' is see-through, 1-2 colours 11-12
SHADE = ['2..12212', '1.212.12', '221.1222', '.122.221', '2.11.122', '122.221.', '.1221.12', '221.121.']


# along a row, in pitches from the road: B a big tree, S a small one, T a space where the trunk of a tree behind shows
ROW = [(0, 'B'), (.82, 'T'), (1.5, 'S'), (2.4, 'B'), (3.3, 'S'), (4.2, 'B'), (5.02, 'T'), (5.7, 'S'), (6.6, 'B'), (7.5, 'S')]


def row_of_trees(w):            # -> trees' width, and [(which: B, S or T, left edge, width)], the ones at the back first
    p = min(BIGGEST, w * PITCH)
    size = max(8, int(p * LAP / 8 + .5) * 8)
    if size > 40:
        size = int(size / 16 + .5) * 16
    p = max(p, 8)
    small = max(8, int(size * .8 / 8 + .5) * 8)
    x0 = w - size // 5 // 4 * 4                                       # the first leans over the gap a little. The rest are on the 8-pixel grid, to share tiles
    out = []
    for n in range(4):                                                # a far row needs more than one lot
        for at, which in ROW:
            wide = small if which == 'S' else size
            x = x0 if n == at == 0 else int(round((x0 + (at + n * 8.4) * p + (size - wide) / 2) / 8)) * 8
            if x >= 256 - 8 or out and out[-1][0] == 'end':
                break
            if x > 256 - wide // 2:                                   # where the two sides meet: a whole tree at the back, not a sliver
                if which != 'T':
                    out.append(('end', 256 - wide // 2, wide))
                break
            if which != 'T' or size >= 40:
                out.append((which, x, wide))
    return size, sorted(out, key=lambda t: 'T end S B'.index(t[0]))


def share(w):                   # how much of a tree shows above the row in front
    return round(min(.6, max(.36, .006 * row_of_trees(w)[0] / LAP / PITCH)) * 8) / 8


def height(w):                  # and so the most lines a strip should be stretched over
    return round(row_of_trees(w)[0] * share(w) * .95)


if __name__ == '__main__':
    import os
    import numpy as np
    from PIL import Image, ImageFilter
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    BARK = 10
    PAL = [(109, 73, 36), (0, 36, 36), (0, 73, 36), (36, 109, 36), (109, 146, 36), (182, 219, 73)]        # colours 10-15

    # the tree, side on: how green or brown, how light, and how much of each pixel is tree
    a = np.asarray(Image.open('art/trees/side.png').convert('RGB')).astype(float) / 255
    tree = 1 - np.clip((a.min(-1) - .55) / .25, 0, 1)
    ys, xs = np.where(tree > .5)
    a, tree = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1], tree[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    light = a @ (.35, .55, .1)
    bark = ((a[..., 0] > a[..., 1] * 1.04) & (tree > .5)).astype(float)
    H, W = light.shape
    thick = np.asarray(Image.fromarray((bark * 255).astype('u1')).filter(ImageFilter.MedianFilter(5)).filter(ImageFilter.MaxFilter(5))) / 255.        # branches that survive being shrunk
    edge = np.array([np.argmax(tree[:, x] > .5) for x in range(W)]) / H         # its outline from above
    dome = (1 - np.sqrt(np.clip(1 - (np.arange(W) / W * 2 - 1) ** 2, 0, 1))) * .45
    want = edge * .45 + dome * .55                                    # halfway to round, or it's all spikes once it's stretched

    def small(m, w, h):
        return np.asarray(Image.fromarray(m.astype('f4')).resize((w, h), Image.BOX))

    def crown(w, h, part, first, flip):                               # the top of the tree, in h rows
        n = int(H * part)
        rows = np.arange(n)[:, None] / H
        src = np.clip(((rows - want) / (1 - want) * (1 - edge) + edge) * H, 0, H - 1).astype(int)
        cols = np.arange(W)[None].repeat(n, 0)
        g, on, br = light[src, cols], tree[src, cols] * (rows >= want), bark[src, cols]
        if flip:
            g, on, br = g[:, ::-1], on[:, ::-1], br[:, ::-1]
        cover = small(on, w, h); g = small(g * on, w, h) / np.maximum(cover, .01); br = small(br * on, w, h) / np.maximum(cover, .01)
        solid = cover > .45
        leaf = np.clip((g - g[solid].mean()) / (g[solid].std() + 1e-6), -2, 2)
        yy, xx = np.mgrid[0:h, 0:w]
        dx, dy = (xx + .5) / w * 2 - 1, (yy + .5) / h
        top = np.array([np.argmax(solid[:, x]) if solid[:, x].any() else h for x in range(w)]) / h
        if first:                                                     # by the road it curves back in underneath
            solid = solid & (dx > -1 + np.clip(dy - .62, 0, 1) * 1.1 * (h > 4))
        v = .95 + leaf * .16 - np.clip(dy - top * .8, 0, 1) * .85 - dx * .1        # lit from above
        out = np.digitize(v, [.22, .44, .68, .90]) + 11
        out[(br > .38) & (w >= 32)] = BARK
        out[~solid] = 0
        return out

    def trunk(w, h):                                                  # its lower half, in the shade: leaves dark, daylight between
        box = slice(int(H * .46), int(H * .96)), slice(int(W * .26), int(W * .78))
        on, g, br = (small(m[box], w, h) for m in (tree, light, thick))
        out = np.where(g > .42, 12, 11)
        out[on < .55] = 0
        out[br > .5] = BARK
        return out

    img = np.zeros((384, 512), 'u1')
    for w, h, y0 in STRIPS:
        size, row = row_of_trees(w)
        for y in range(h):
            for x in range(int(w + size * (.62 - .32 * y / h)), 256):
                c = SHADE[(y + y0) % 8][x % 8]
                img[y0 + y, 256 + x] = 0 if c == '.' else 10 + int(c)
        for which, x, wide in row:
            if which == 'T':
                c = trunk(wide, h)
            else:
                c = crown(wide, max(1, int(h * .8 + .5)) if which == 'S' else h, share(w), x < w, which == 'S')
            for i in range(wide):
                if 0 <= x + i < 256:
                    col = img[y0 + h - len(c):y0 + h, 256 + x + i]
                    if which == 'T':
                        col[:] = c[:, i]
                    else:
                        col[c[:, i] > 0] = c[c[:, i] > 0, i]
        if w in STEMS:
            for which, x, wide in row:
                if which in 'BS':
                    mid = x + wide // 2 + 2
                    for i in range(-5, 5):
                        if mid + i < 256:
                            img[STEMS[w], 256 + mid + i] = BARK if i < 1 else 11
    img[:, :256] = img[:, :255:-1]                                    # both sides the same: tiles can be flipped
    im = Image.fromarray(img, 'P')
    back = Image.open('art/backdrop.png').getpalette()[:30]
    im.putpalette(back + [v for c in PAL for v in c]); im.save('art/canopy.png', transparency=0)
    tiles = set()
    for y in range(0, 384, 8):
        for x in range(0, 512, 8):
            t = img[y:y + 8, x:x + 8]; tiles.add(min(t.tobytes(), t[:, ::-1].tobytes(), t[::-1].tobytes(), t[::-1, ::-1].tobytes()))
    print('art/canopy.png: %d different tiles, %d rows of 384' % (len(tiles), CLEAR_ROW))
