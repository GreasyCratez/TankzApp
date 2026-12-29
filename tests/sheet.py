"""python tests/sheet.py <out.png> <columns> <names...> : a few of build/shots side by side"""
import sys; from PIL import Image
o, c, n = sys.argv[1], int(sys.argv[2]), sys.argv[3:]; W, H = 1600 // c, 1000 // c; s = Image.new("RGB", (W * c, H * ((len(n) + c - 1) // c)))
for i, x in enumerate(n): s.paste(Image.open("build/shots/%s.ppm" % x).resize((W, H), Image.LANCZOS), (i % c * W, i // c * H))
s.save(o)
