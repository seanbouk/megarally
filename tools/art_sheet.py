"""Every picture in art/, enlarged and labelled, to look at: private/art-sheet.png. Windows Python (needs Pillow)."""
import os
from PIL import Image, ImageDraw, ImageFont
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
F = lambda n: ImageFont.truetype('C:/Windows/Fonts/arial.ttf', n)
W, H = 2240, 6720
sheet = Image.new('RGB', (W, H), (38, 38, 46)); d = ImageDraw.Draw(sheet)


def put(name, x, y, k, note=''):
    im = Image.open('art/%s.png' % name).convert('RGBA'); w, h = im.size
    d.text((x, y), name.replace('cars/', '') + '.png', font=F(18), fill=(255, 255, 255))
    d.text((x, y + 28), '%d x %d%s' % (w, h, note and ', ' + note), font=F(17), fill=(170, 170, 185))
    back = Image.new('RGBA', (w * k, h * k), (255, 0, 255, 255))       # magenta: see-through
    back.alpha_composite(im.resize((w * k, h * k), 0)); sheet.paste(back.convert('RGB'), (x, y + 54))


put('road', 20, 20, 2, 'each row is one road width; four sets of 128 rows')
put('backdrop', 1110, 20, 2, 'the timers and road cover most of it')
put('car-colours', 20, 1130, 30, 'a row per car')
put('dirt', 420, 1130, 6, 'dirt, grass, snow; oldest on the right')
put('medals', 850, 1130, 8)
put('big-letters', 1650, 1130, 2)
put('banner', 1650, 1270, 2)
put('weather', 1900, 1420, 2)
put('trackside', 1900, 1270, 2)
put('tyres', 2450, 1270, 2)
put('car-wheel', 1400, 1130, 8)
for r, c in enumerate(sorted(c for c in os.listdir('art/cars') if os.path.isdir('art/cars/' + c))):
    x = 20
    for n in ('left', 'right', 'bonnet', 'boot', 'screen', 'rearwin', 'roof', 'nose', 'tail', 'under'):
        put('cars/%s/%s' % (c, n), x, 1520 + r * 370, 4)
        x += 330 if n in ('left', 'right') else 190
put('road-tarmac', 20, 4860, 2)
put('course-colours', 1100, 4860, 30, 'a row per course: road 1-15, backdrop 1-15; clear keeps the picture\'s own')
put('canopy', 20, 5960, 2, 'rows of trees, by size and gap; made by canopy.py')
put('canopy-pine', 1100, 5960, 2)
sheet.save('private/art-sheet.png')
