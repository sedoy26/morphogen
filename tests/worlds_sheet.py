# tests/worlds_sheet.py OUT.png IN.ppm...: a contact sheet of rendered worlds
import sys
from PIL import Image
ims = [Image.open(p).convert("RGB") for p in sys.argv[2:]]
W = min(len(ims), 6)
H = (len(ims) + W - 1) // W
s = Image.new("RGB", (W * 244, H * 244), (40, 40, 40))
for i, im in enumerate(ims):
    s.paste(im, ((i % W) * 244, (i // W) * 244))
s.save(sys.argv[1])
