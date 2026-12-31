"""The app's icon: three finger marks in a frame. tools/make-icon.py <out.png>"""
import sys
from PIL import Image, ImageDraw
S = 4 * 144
i = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(i)
d.rounded_rectangle((16, 16, S - 16, S - 16), 100, fill=(0, 118, 168, 255))
w, L, a, b = 26, 90, 104, S - 104
for x, sx in ((a, 1), (b, -1)):
    for y, sy in ((a, 1), (b, -1)):
        for box in ((x, y, x + sx * L, y + sy * w), (x, y, x + sx * w, y + sy * L)):
            d.rectangle((min(box[0], box[2]), min(box[1], box[3]), max(box[0], box[2]), max(box[1], box[3])), fill='white')
for x, y in ((198, 320), (288, 262), (378, 320)):
    d.ellipse((x - 38, y - 38, x + 38, y + 38), fill='white')
i.resize((144, 144), Image.LANCZOS).save(sys.argv[1])
