"""How art/canopy.png is laid out. gen_game.py reads the picture; this file, run by itself, draws it from the trees in art/trees/:

  python tools/canopy.py          (Windows Python, needs Pillow and numpy) -> art/canopy.png

Each strip is one row of trees standing up facing us, at one size, with a gap for the road in the middle. The game
picks a strip for each row of trees along the course: the nearest size, then the nearest gap (roof.h).
"""
# a tree's width in pixels, how tall it is, and half the gap in each strip of that size. Widths and gaps are multiples of 8, so the strips share
# their tiles. The further ones are flatter, as less of each row shows above the one in front
SIZES = [(80, 56, (64, 128)), (56, 40, (40, 88, 144)), (40, 24, (32, 72, 128)), (32, 16, (24, 64)), (24, 8, (16, 56)), (16, 5, (16, 40)), (8, 3, (16,))]
TREE = 2.8                      # metres wide
STRIPS = []                     # (tree, height, half gap, first row)
_y = 0
for _w, _h, _gaps in SIZES:
    for _g in _gaps:
        STRIPS.append((_w, _h, _g, _y))
        _y += (_h + 7) // 8 * 8
CLEAR_ROW = _y                  # from here down it's all clear
assert CLEAR_ROW < 384, _y


def row_of_trees(n, w, gap):    # -> (which tree, left edge, width): from the gap outwards, with holes. Which: 0 or 1
    big, small, hole = w, max(8, w * 3 // 4 // 8 * 8), max(8, w * 2 // 5 // 8 * 8)
    lap = 8 if w > 24 else 0                                          # how far they overlap
    out = []
    for side in (1, -1):
        x, i = gap, n + (side < 0)
        while True:
            which = i & 1
            size = small if which else big
            if x + size > 256:
                which, size = 1, small
            if x + size > 256:
                break
            out.append((which, x if side > 0 else -x - size, size))
            x += size + (hole if i % 4 == 1 else -lap)
            i += 1
    return sorted(out)[::-1]                                          # the small ones first, behind


if __name__ == '__main__':
    import os
    import numpy as np
    from PIL import Image
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    PAL = [(0, 36, 36), (0, 73, 36), (36, 109, 36), (109, 146, 36), (182, 219, 73)]        # colours 11-15
    LEVELS = (.10, .32, .55, .80)                                     # shares of the tree darker than each step up
    HOLES = .20                                                       # the darkest shade in a tree is see-through: this much of it

    def cut(path):                                                    # a tree on white -> grey, how much of each pixel is tree
        a = np.asarray(Image.open(path).convert('RGBA')).astype(float) / 255
        rgb, alpha = a[..., :3], a[..., 3]
        white = np.clip((rgb.min(-1) - .5) / .2, 0, 1) if alpha.min() == 1 else 1 - alpha
        return rgb @ (.35, .55, .1), 1 - white

    trees = []
    for f in sorted(os.listdir('art/trees')):
        g, a = cut('art/trees/' + f)
        ys, xs = np.where(a > .5)
        box = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)
        trees.append((g[box], a[box]))

    def draw(t, w, h):
        g, a = trees[t]
        small = lambda m: np.asarray(Image.fromarray(m.astype('f4')).resize((w, h), Image.BOX))
        cover = small(a); grey = small(g * a) / np.maximum(cover, .01)
        size = lambda m, wh: Image.fromarray(m.astype('f4')).resize(wh, Image.BICUBIC)
        blur = np.asarray(size(np.asarray(size(grey, (6, 4))), (w, h))) if w >= 24 else grey.mean()
        grey = grey + (grey - blur) * .9                              # crisper leaves
        yy, xx = np.mgrid[0:h, 0:w]
        dy, dx = (yy + .5) / h * 2 - 1, (xx + .5) / w * 2 - 1
        round_ = np.sqrt(np.clip(1 - dx * dx - dy * dy, 0, 1))
        grey = grey * .55 + .30 * (round_ * .45 - dy * .75 - dx * .25)         # a ball lit from above and the left, as it's standing up now
        on = cover > .6
        v = np.sort(grey[on]); at = lambda q: v[int(q * (len(v) - 1))]
        out = np.digitize(grey, [at(q) for q in LEVELS]) + 11
        if w > 16:                                                    # clumps, not specks, and not at the lit top
            soft = np.asarray(size(np.asarray(size(small(g * a) / np.maximum(cover, .01), (max(4, w // 4), max(4, h // 4)))), (w, h)))
            sv = np.sort(soft[on]); out[(soft < sv[int(HOLES * len(sv))]) & (yy > h * .2) & (grey < at(.6))] = 0
        out[~on] = 0
        for y in range(h):                                            # a dark rim underneath, so one tree stands off the next
            for x in range(w):
                if out[y, x] and y > h * .55 and (y + 1 == h or not on[y + 1, x]):
                    out[y, x] = 11
        return out

    img = np.zeros((384, 512), 'u1')
    for n, (w, h, gap, y0) in enumerate(STRIPS):
        pair = (n % 2 * 2, n % 2 * 2 + 1) if w > 24 else (2, 3)
        for which, x, size in row_of_trees(0, w, gap):
            tall = h if not which else max(3, h * 3 // 4)
            t = draw(pair[which] % len(trees), size, tall); on = img[y0 + h - tall:y0 + h, 256 + x:256 + x + size]
            on[t > 0] = t[t > 0]
    im = Image.fromarray(img, 'P')
    back = Image.open('art/backdrop.png').getpalette()[:33]
    im.putpalette(back + [v for c in PAL for v in c]); im.save('art/canopy.png', transparency=0)
    tiles = set()
    for y in range(0, 384, 8):
        for x in range(0, 512, 8):
            t = img[y:y + 8, x:x + 8]; tiles.add(min(t.tobytes(), t[:, ::-1].tobytes(), t[::-1].tobytes(), t[::-1, ::-1].tobytes()))
    print('art/canopy.png: %d different tiles, %d rows of 384' % (len(tiles), CLEAR_ROW))
