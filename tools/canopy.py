"""How the canopies are laid out: art/canopy.png and art/canopy-pine.png. gen_game.py reads the pictures; this file, run by itself,
draws them from one side-on tree each, in art/trees/:

  python tools/canopy.py          (Windows Python, needs Pillow and numpy; add a name from KINDS to do only that one)

It's a carpet of treetops seen from a low angle. Each strip is one row of overlapping crowns, already drawn the way they look
from the car (that's the reverse of the skew: a strip is never slanted, only stretched up and down), with a gap
in the middle for the road. There's a strip for every 4 pixels of gap (8 for the nearest), and the trees grow with it. The game lays the strips
one above the other, each covering the bottom of the one behind (roof.h).
"""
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
SHADE = {'side': ['2..12212', '1.212.12', '221.1222', '.122.221', '2.11.122', '122.221.', '.1221.12', '221.121.'],
         'pine': ['11211112', '21112111', '11121.11', '12111121', '11112111', '.1211121', '11111211', '12112111']}


class Kind:
    """One sort of tree.
    pitch: from one tree to the next, as a share of half the gap; biggest: the most that can be, in pixels
    lap: how wide a tree is, as a share of that: over 1, so they overlap
    row: along a row, in pitches from the road: B a big tree, S a small one, T a space where the trunk of a tree behind shows; every: when it repeats
    lean: how much of the first tree hangs over the gap; dome: how round the crowns are made (0: as drawn)
    part: how much of the tree shows above the row in front, or None to go by its size; tall: the most lines it's stretched over, for its width"""
    def __init__(k, picture, tree, pitch, lap, biggest, row, every, lean, dome, part, tall, trunk):
        k.picture, k.tree, k.pitch, k.lap, k.biggest, k.row, k.every, k.lean, k.dome, k.part, k.tall, k.trunk = picture, tree, pitch, lap, biggest, row, every, lean, dome, part, tall, trunk


KINDS = [Kind('canopy', 'side', .7, 1.35, 72,
              [(0, 'B'), (.82, 'T'), (1.5, 'S'), (2.4, 'B'), (3.3, 'S'), (4.2, 'B'), (5.02, 'T'), (5.7, 'S'), (6.6, 'B'), (7.5, 'S')], 8.4, .2, .55, None, None, 10),
         Kind('canopy-pine', 'pine', .5, 1.25, 48,
              [(0, 'B'), (.55, 'S'), (1.1, 'B'), (1.9, 'S'), (2.5, 'B'), (3.2, 'B'), (3.75, 'S'), (4.6, 'B'), (5.2, 'S')], 5.8, 0, 0, .6, 1.15, 6)]


def row_of_trees(w, k=KINDS[0]):            # -> trees' width, and [(which: B, S or T, left edge, width)], the ones at the back first
    p = min(k.biggest, w * k.pitch)
    size = max(8, int(p * k.lap / 8 + .5) * 8)
    if size > 40:
        size = int(size / 16 + .5) * 16
    p = max(p, 8)
    small = max(8, int(size * .8 / 8 + .5) * 8)
    x0 = w - int(size * k.lean) // 4 * 4                                       # the first leans over the gap a little. The rest are on the 8-pixel grid, to share tiles
    out = []
    for n in range(8):                                                # a far row needs more than one lot
        for at, which in k.row:
            wide = small if which == 'S' else size
            x = x0 if n == at == 0 else int(round((x0 + (at + n * k.every) * p + (size - wide) / 2) / 8)) * 8
            if x >= 256 - 8 or out and out[-1][0] == 'end':
                break
            if x > 256 - wide // 2:                                   # where the two sides meet: a whole tree at the back, not a sliver
                if which != 'T':
                    out.append(('end', 256 - wide // 2, wide))
                break
            if which != 'T' or size >= 40:
                out.append((which, x, wide))
    return size, sorted(out, key=lambda t: 'T end S B'.index(t[0]))


def share(w, k=KINDS[0]):       # how much of a tree shows above the row in front
    return k.part or round(min(.6, max(.36, .006 * row_of_trees(w, k)[0] / k.lap / k.pitch)) * 8) / 8


def height(w, k=KINDS[0]):      # and so the most lines a strip should be stretched over
    return round(row_of_trees(w, k)[0] * (k.tall or share(w, k) * .95))


def draw(kind):
    import numpy as np
    from PIL import Image, ImageFilter
    BARK = 10
    PAL = [(109, 73, 36), (0, 36, 36), (0, 73, 73), (36, 109, 73), (146, 182, 219), (255, 255, 255)] if kind.tree == 'pine' else \
          [(109, 73, 36), (0, 36, 36), (0, 73, 36), (36, 109, 36), (109, 146, 36), (182, 219, 73)]        # colours 10-15

    # the tree, side on: how green or brown, how light, and how much of each pixel is tree
    a = np.asarray(Image.open('art/trees/%s.png' % kind.tree).convert('RGB')).astype(float) / 255
    tree = 1 - np.clip((a.min(-1) - .55) / .25, 0, 1)
    ys, xs = np.where(tree > .5)
    a, tree = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1], tree[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    light = a @ (.35, .55, .1)
    bark = ((a[..., 0] > a[..., 1] * 1.04) & (tree > .5)).astype(float)
    if not kind.dome:                                                 # pointed: just the part that shows, as wide as it is there
        n = int(a.shape[0] * kind.part)
        xs = np.where((tree[:n] > .5).any(0))[0]
        light, tree, bark = (m[:, xs.min():xs.max() + 1] for m in (light, tree, bark))
    H, W = light.shape
    thick = np.asarray(Image.fromarray((bark * 255).astype('u1')).filter(ImageFilter.MedianFilter(5)).filter(ImageFilter.MaxFilter(5))) / 255.        # branches that survive being shrunk
    edge = np.array([np.argmax(tree[:, x] > .5) for x in range(W)]) / H         # its outline from above
    dome = (1 - np.sqrt(np.clip(1 - (np.arange(W) / W * 2 - 1) ** 2, 0, 1))) * .45
    want = edge * (1 - kind.dome) + dome * kind.dome                                    # halfway to round, or it's all spikes once it's stretched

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
        size, row = row_of_trees(w, kind)
        for y in range(h):
            for x in range(int(w + size * (.62 - .32 * y / h)), 256):
                c = SHADE[kind.tree][(y + y0) % 8][x % 8]
                img[y0 + y, 256 + x] = 0 if c == '.' else 10 + int(c)
        for which, x, wide in row:
            if which == 'T':
                c = trunk(wide, h)
            else:
                c = crown(wide, max(1, int(h * .8 + .5)) if which == 'S' else h, share(w, kind), x < w, which == 'S')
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
                    for i in range(-kind.trunk // 2, kind.trunk // 2):
                        if mid + i < 256:
                            img[STEMS[w], 256 + mid + i] = BARK if i < 1 else 11
    img[:, :256] = img[:, :255:-1]                                    # both sides the same: tiles can be flipped
    im = Image.fromarray(img, 'P')
    back = Image.open('art/backdrop.png').getpalette()[:30]
    im.putpalette(back + [v for c in PAL for v in c]); im.save('art/%s.png' % kind.picture, transparency=0)
    tiles = set()
    for y in range(0, 384, 8):
        for x in range(0, 512, 8):
            t = img[y:y + 8, x:x + 8]; tiles.add(min(t.tobytes(), t[:, ::-1].tobytes(), t[::-1].tobytes(), t[::-1, ::-1].tobytes()))
    print('art/%s.png: %d different tiles, %d rows of 384' % (kind.picture, len(tiles), CLEAR_ROW))


if __name__ == '__main__':
    import os, sys
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    for kind in KINDS:
        if len(sys.argv) < 2 or kind.picture in sys.argv[1:]:
            draw(kind)
