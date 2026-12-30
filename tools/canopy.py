"""How art/canopy.png is laid out. gen_game.py reads the picture; this file, run by itself, draws it from the trees in art/trees/:

  python tools/canopy.py          (Windows Python, needs Pillow and numpy) -> art/canopy.png

It's a carpet of treetops seen from a low angle. Each strip is one row of overlapping crowns, already drawn the way they look
from the car (that's the reverse of the skew: a strip is never slanted, only stretched up and down), with a gap
in the middle for the road. There's a strip for every 4 pixels of gap (8 for the nearest), and the trees grow with it. The game lays the strips
one above the other, each covering the bottom of the one behind (roof.h).
"""
PITCH = .7                      # from one tree to the next, as a share of half the gap
LAP = 1.35                      # how wide a tree is, as a share of that: over 1, so they overlap
BIGGEST = 84                    # and the most the pitch can be, pixels
STRIPS = []                     # (half the gap, how many rows, first row)
_y, _w = 0, 8
while _w <= 176:
    _h = 4 if _w < 24 else 8 if _w < 72 else 12 if _w < 104 else 16
    STRIPS.append((_w, _h, _y))
    _y += _h
    _w += 4 if _w < 104 else 8
CLEAR_ROW = _y                  # from here down it's all clear
assert CLEAR_ROW < 384, _y
# the shade between crowns: 8x8 so it costs next to no tiles. '.' is see-through, 1-2 colours 11-12
SHADE = ['2..12212', '1.212.12', '221.1222', '.122.221', '2.11.122', '122.221.', '.1221.12', '221.121.']


def row_of_trees(w):            # -> trees' width, and [(which: 0 big, 1 small, 2 where the sides meet; left edge, width)], the ones at the back first
    p = min(BIGGEST, w * PITCH)
    size = max(8, int(p * LAP / 8 + .5) * 8)
    if size > 40:
        size = int(size / 16 + .5) * 16
    p = max(p, 8)
    small = max(8, int(size * .8 / 8 + .5) * 8)
    x0 = w - size // 5 // 4 * 4                                       # the first leans over the gap a little. The rest are on the 8-pixel grid, to share tiles
    out = []
    for k in range(int(260 / p) + 1):
        x = x0 if k == 0 else int(round((x0 + k * p + (size - small) / 2 * (k % 2)) / 8)) * 8
        wide = small if k % 2 else size
        if x >= 256 - 8:
            break
        if x > 256 - wide // 2:                                       # where the two sides meet: a whole tree at the back, not a sliver
            out.append((2, 256 - wide // 2, wide))
            break
        out.append((k % 2, x, wide))
    return size, sorted(out, key=lambda t: -t[0])


def share(w):                   # how much of a tree shows above the row in front
    return round(min(.6, max(.36, .006 * row_of_trees(w)[0] / LAP / PITCH)) * 8) / 8


def height(w):                  # and so the most lines a strip should be stretched over
    return round(row_of_trees(w)[0] * share(w) * .95)


if __name__ == '__main__':
    import os
    import numpy as np
    from PIL import Image
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    PAL = [(0, 36, 36), (0, 73, 36), (36, 109, 36), (109, 146, 36), (182, 219, 73)]        # colours 11-15

    def cut(path):                                                    # a tree on white, or cut out -> grey, how much of each pixel is tree
        a = np.asarray(Image.open(path).convert('RGBA')).astype(float) / 255
        rgb, alpha = a[..., :3], a[..., 3]
        tree = 1 - np.clip((rgb.min(-1) - .5) / .2, 0, 1) if alpha.min() == 1 else alpha
        ys, xs = np.where(tree > .5)
        box = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)
        return (rgb @ (.35, .55, .1))[box], tree[box]

    trees = [cut('art/trees/' + f) for f in sorted(os.listdir('art/trees'))]

    def crown(t, w, h, part, first):                                 # the top of a tree, in h rows
        g, a = trees[t % len(trees)]
        n = int(g.shape[0] * part); g, a = g[:n], a[:n]
        small = lambda m: np.asarray(Image.fromarray(m.astype('f4')).resize((w, h), Image.BOX))
        cover = small(a); g = small(g * a) / np.maximum(cover, .01)
        g = np.where(cover > .3, g, g[cover > .3].mean())
        leaf = np.clip((g - g.mean()) / (g.std() + 1e-6), -2, 2)
        yy, xx = np.mgrid[0:h, 0:w]
        dx, dy = (xx + .5) / w * 2 - 1, (yy + .5) / h
        clump = np.random.RandomState(t * 7 + 1).uniform(-1, 1, w // 4 + 2)
        rag = np.interp(np.arange(w) / 4, np.arange(len(clump)), clump) if w > 12 else np.zeros(w)
        dome = (1 - np.sqrt(np.clip(1 - dx * dx, 0, 1))) / 2 / part
        on = dy > dome + (rag * .07 + .05 + leaf * .025) * (w > 12)   # leafy
        if first:                                                     # by the road it curves back in underneath
            on &= dx > -1 + np.clip(dy - .62, 0, 1) * 1.1 * (h > 4)
        v = .97 + leaf * .13 + rag * .06 - np.clip(dy - dome * .8, 0, 1) * .92 - dx * .16      # lit from above and the left
        out = np.digitize(v, [.22, .44, .68, .90]) + 11
        out[~on] = 0
        return out

    img = np.zeros((384, 512), 'u1')
    for w, h, y0 in STRIPS:
        size, row = row_of_trees(w)
        for y in range(h):
            for x in range(int(w + size * (.62 - .32 * y / h)), 256):
                c = SHADE[(y + y0) % 8][x % 8]
                img[y0 + y, 256 + x] = 0 if c == '.' else 10 + int(c)
        for n, (which, x, wide) in enumerate(row):
            c = crown(which % 2 * 2, wide, max(1, int(h * .8 + .5)) if which else h, share(w), x < w)
            for i in range(wide):
                if 0 <= x + i < 256:
                    col = img[y0 + h - len(c):y0 + h, 256 + x + i]
                    col[c[:, i] > 0] = c[c[:, i] > 0, i]
    img[:, :256] = img[:, :255:-1]                                    # both sides the same: tiles can be flipped
    im = Image.fromarray(img, 'P')
    back = Image.open('art/backdrop.png').getpalette()[:33]
    im.putpalette(back + [v for c in PAL for v in c]); im.save('art/canopy.png', transparency=0)
    tiles = set()
    for y in range(0, 384, 8):
        for x in range(0, 512, 8):
            t = img[y:y + 8, x:x + 8]; tiles.add(min(t.tobytes(), t[:, ::-1].tobytes(), t[::-1].tobytes(), t[::-1, ::-1].tobytes()))
    print('art/canopy.png: %d different tiles, %d rows of 384' % (len(tiles), CLEAR_ROW))
