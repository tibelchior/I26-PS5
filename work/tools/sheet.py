# sheet.py OUT.png DIR...: one row per picture of the first folder; the first column enlarged without smoothing, then
# the same picture from each further folder (four times the first's size), over grey.
import sys, pathlib
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import png

out, first, others = sys.argv[1], pathlib.Path(sys.argv[2]), [pathlib.Path(p) for p in sys.argv[3:]]
rows = []
for p in sorted(first.glob("*.png")):
    w, h, a = png.read(p)
    big = bytearray()
    for y in range(h * 4):
        for x in range(w * 4): big += a[(y // 4 * w + x // 4) * 4:(y // 4 * w + x // 4) * 4 + 4]
    rows.append([(w * 4, h * 4, big)] + [png.read(d / p.name) for d in others])
gap = 8
width = max(sum(c[0] + gap for c in r) for r in rows)
height = sum(r[0][1] + gap for r in rows)
canvas = bytearray(bytes((60, 60, 70, 255)) * (width * height))
top = 0
for r in rows:
    left = 0
    for w, h, a in r:
        for y in range(h):
            for x in range(w):
                i = (y * w + x) * 4
                if a[i + 3] >= 128:
                    j = ((top + y) * width + left + x) * 4
                    canvas[j:j + 3] = a[i:i + 3]
        left += w + gap
    top += r[0][1] + gap
png.write(out, width, height, canvas)
print(width, height)
