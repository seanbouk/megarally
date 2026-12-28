"""Every picture in art/, enlarged and labelled, to look at: private/art-sheet.png. Windows Python (needs Pillow)."""
import os
from PIL import Image, ImageDraw, ImageFont
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
F = lambda n: ImageFont.truetype('C:/Windows/Fonts/arial.ttf', n)
W, H = 2180, 2060
sheet = Image.new('RGB', (W, H), (38, 38, 46)); d = ImageDraw.Draw(sheet)


def put(name, x, y, k, note=''):
    im = Image.open('art/%s.png' % name).convert('RGBA'); w, h = im.size
    d.text((x, y), name + '.png', font=F(24), fill=(255, 255, 255))
    d.text((x, y + 28), '%d x %d%s' % (w, h, note and ', ' + note), font=F(17), fill=(170, 170, 185))
    back = Image.new('RGBA', (w * k, h * k), (255, 0, 255, 255))       # magenta: see-through
    back.alpha_composite(im.resize((w * k, h * k), 0)); sheet.paste(back.convert('RGB'), (x, y + 54))


put('road', 20, 20, 2, 'each row is one road width; four sets of 128 rows')
put('backdrop', 1110, 20, 2, 'the timers and road cover most of it')
put('car-left', 20, 1130, 10); put('car-right', 710, 1130, 10)
put('car-colours', 1400, 1130, 40, 'a row per car')
put('dirt', 1400, 1330, 6, 'dirt, grass, snow; oldest on the right')
put('car-under', 1830, 1330, 10)
for i, n in enumerate(('bonnet', 'boot', 'screen', 'rearwin')):
    put('car-' + n, 20 + i * 345, 1400, 10)
for i, n in enumerate(('roof', 'nose', 'tail', 'wheel')):
    put('car-' + n, 20 + i * 345, 1720, 10)
sheet.save('private/art-sheet.png')
