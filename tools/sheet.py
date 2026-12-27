"""Tile screenshots from private/shots into private/shots/sheet.png:  python tools/sheet.py a b c d"""
import sys
from PIL import Image
im = [Image.open('private/shots/%s.png' % n).convert('RGB') for n in sys.argv[1:]]
o = Image.new('RGB', (1288, 456 * ((len(im) + 1) // 2)))
for i, m in enumerate(im):
    o.paste(m.resize((640, 448), 0), (i % 2 * 648, i // 2 * 456))
o.save('private/shots/sheet.png')
