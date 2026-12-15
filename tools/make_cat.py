# Draws the sleeping cat for the table scene and writes src/game/cat_frames.inc.
# Usage: python3 tools/make_cat.py preview.png src/game/cat_frames.inc
import math, sys
from PIL import Image

W, H = 46, 26

def ellipse(cx, cy, rx, ry):
    return lambda x, y: ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0

def circle(cx, cy, r):
    return ellipse(cx, cy, r, r)

def tri(a, b, c):
    def f(x, y):
        def s(p, q, r):
            return (p[0] - r[0]) * (q[1] - r[1]) - (q[0] - r[0]) * (p[1] - r[1])
        d1 = s((x, y), a, b); d2 = s((x, y), b, c); d3 = s((x, y), c, a)
        neg = d1 < 0 or d2 < 0 or d3 < 0
        pos = d1 > 0 or d2 > 0 or d3 > 0
        return not (neg and pos)
    return f

def capsule_path(points, r):
    def f(x, y):
        for (x1, y1), (x2, y2) in zip(points, points[1:]):
            dx, dy = x2 - x1, y2 - y1
            t = max(0, min(1, ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)))
            px, py = x1 + t * dx, y1 + t * dy
            if (x - px) ** 2 + (y - py) ** 2 <= r * r:
                return True
        return False
    return f

def frame(breath=0.0, ear=False, tail=0):
    # Layers back to front. Body: a loaf seen from above the front.
    body = [ellipse(26.5, 16.4 - breath * 0.5, 15.2, 7.6 + breath * 0.55), ellipse(34.0, 14.6 - breath * 0.6, 8.4, 8.2 + breath * 0.3),
            ellipse(21.0, 15.6 - breath * 0.4, 9.0, 7.0 + breath * 0.4)]
    tailp = [(40.5, 18.5), (39, 22.2), (33, 23.6), (24, 23.8), (16, 23.2), (12.5 + tail * 0.6, 21.8 - tail * 0.9)]
    tailf = capsule_path(tailp, 2.1)
    head = [ellipse(11.4, 15.0, 8.7, 6.9)]
    lear = tri((3.2, 12.0), (4.6, 5.2), (9.6, 9.6)) if not ear else tri((2.6, 12.6), (2.4, 8.2), (8.8, 10.2))
    rear = tri((12.4, 9.2), (15.6, 5.0), (18.6, 11.0))
    labels = [[0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            px, py = x + 0.5, y + 0.5
            if any(f(px, py) for f in body): labels[y][x] = 1
            if tailf(px, py): labels[y][x] = 2
            if head[0](px, py) or lear(px, py) or rear(px, py): labels[y][x] = 3
    g = [['.'] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            L = labels[y][x]
            if not L: continue
            def lab(xx, yy):
                if 0 <= xx < W and 0 <= yy < H: return labels[yy][xx]
                return 0
            edge = False
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = lab(x + dx, y + dy)
                if n == 0: edge = True
                elif n < L and L != 1:  # a front part over a part behind it
                    edge = True
            if edge:
                g[y][x] = 'k'; continue
            px, py = x + 0.5, y + 0.5
            if L == 1:
                # Shading: light on top, darker underneath; stripes across the back.
                d = math.hypot(px - 41.0, py - 25.0)
                above = [lab(x, y - k) for k in (1, 2, 3)]
                top = any(a != 1 for a in above)
                stripe = math.sin(d * 1.25) > 0.78 and py < 18.5 and px > 20.5
                spine = abs(py - (9.8 - breath * 0.6 + (36 - px) * 0.03)) < 0.6 and 22 < px < 39
                if stripe or spine: g[y][x] = 'd'
                elif top: g[y][x] = 'l'
                elif py > 20: g[y][x] = 's'
                else: g[y][x] = 'o'
            elif L == 2:
                tipzone = px < 15.8
                stripe = int(px) % 5 == 2 and px < 37
                g[y][x] = 'w' if tipzone else ('d' if stripe else ('l' if py < 22.8 else 'o'))
            else:
                # Head: forehead stripes, white muzzle, pink inner ears.
                if lear(px, py) and not head[0](px, py):
                    g[y][x] = 'p' if (px > 4.6 and py > 8.3 and not ear) else 'o'
                    continue
                if rear(px, py) and not head[0](px, py):
                    g[y][x] = 'p' if (px > 14.0 and py > 7.9 and px < 17.2) else 'o'
                    continue
                muzzle = ellipse(9.6, 18.6, 4.3, 2.6)(px, py)
                if muzzle: g[y][x] = 'w'
                elif py < 12.4 and (int(px) in (9, 11, 13)): g[y][x] = 'd'
                elif py < 12.0: g[y][x] = 'l'
                else: g[y][x] = 'o'
    # Closed eyes: little arcs. Nose.
    for (x, y) in ((5, 16), (6, 17), (7, 17), (8, 16), (12, 16), (13, 17), (14, 17), (15, 16)):
        g[y][x] = 'k'
    g[18][9] = 'p'; g[18][10] = 'p'
    g[18][4] = 'p'; g[18][15] = 'p'
    # Front paw peeking out under the chin.
    for (x, y) in ((13, 21), (14, 21), (15, 21), (13, 22), (14, 22), (15, 22)):
        if labels[y][x]: g[y][x] = 'w'
    g[22][16] = 'k'; g[21][16] = 'k'
    return [''.join(r) for r in g]

PAL = {'.': (0, 0, 0, 0), 'k': (59, 36, 32, 255), 'o': (233, 151, 92, 255), 'l': (246, 178, 122, 255),
       'd': (196, 107, 53, 255), 's': (184, 97, 47, 255), 'w': (255, 242, 226, 255), 'p': (242, 160, 174, 255)}

frames = {'in': frame(1.0), 'out': frame(0.0), 'ear': frame(0.0, ear=True), 'tail': frame(0.5, tail=1)}
img = Image.new('RGBA', (W * 4 + 30, H + 4), (58, 49, 66, 255))
for i, (name, rows) in enumerate(frames.items()):
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.': img.putpixel((2 + i * (W + 8) + x, 2 + y), PAL[ch])
img = img.resize((img.width * 8, img.height * 8), Image.NEAREST)
img.save(sys.argv[1] if len(sys.argv) > 1 else 'cat.png')
if len(sys.argv) > 2:
    with open(sys.argv[2], 'w') as f:
        f.write('// Generated by tools/make_cat.py: the sleeping cat, four frames of %dx%d.\n' % (W, H))
        f.write('// k outline, o fur, l light fur, d stripes, s shade, w white, p pink.\n')
        f.write('constexpr int kCatSpriteW = %d, kCatSpriteH = %d;\n' % (W, H))
        f.write('const char* const kCatFrames[4][%d] = {\n' % H)
        for name in ('in', 'out', 'ear', 'tail'):
            f.write('    {  // %s\n' % name)
            for r in frames[name]: f.write('        "' + r + '",\n')
            f.write('    },\n')
        f.write('};\n')
