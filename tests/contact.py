"""python tests/contact.py <out.png> <cell px> <pictures...> : see-through pictures side by side on a grey ground"""
import sys; from PIL import Image
o, n, f = sys.argv[1], int(sys.argv[2]), sys.argv[3:]; c = max(1, 1600 // n); s = Image.new("RGB", (n * c, n * ((len(f) + c - 1) // c)), (120, 110, 150))
for i, p in enumerate(f): im = Image.open(p).convert("RGBA"); im.thumbnail((n, n), Image.LANCZOS); s.paste(im, (i % c * n, i // c * n), im)
s.save(o)
