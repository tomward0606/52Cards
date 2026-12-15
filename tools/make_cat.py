# Draws Mochi, the cat on the table, and writes src/game/cat_frames.inc.
# Usage: python3 tools/make_cat.py preview.png src/game/cat_frames.inc
#
# Every frame is 46x34 with the cat standing on the bottom row. The sleeping
# loaf uses the bottom 26 rows; the head lifts and the cat sits up into the
# rows above. The face is drawn by one function, so it matches in every pose.
import math, sys
from PIL import Image

W, H = 46, 34
OY = 8  # the loaf was drawn on a 26-row canvas; this drops it to the bottom

def ellipse(cx, cy, rx, ry):
    return lambda x, y: ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0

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

def path_pos(points, x, y):
    # How far along a path (0 at the start, 1 at the end) a point lies.
    lens = [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(points, points[1:])]
    total, best, bestd, acc = sum(lens), 0.0, 1e9, 0.0
    for (x1, y1), (x2, y2), L in zip(points, points[1:], lens):
        dx, dy = x2 - x1, y2 - y1
        t = max(0, min(1, ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)))
        d = math.hypot(x - (x1 + t * dx), y - (y1 + t * dy))
        if d < bestd: bestd, best = d, (acc + t * L) / total
        acc += L
    return best

# Labels, back to front. A part in front of another gets an outline where
# they meet; the body never outlines itself.
BODY, TAIL, LEGS, HEAD = 1, 2, 3, 4

def rasterize(parts):
    labels = [[0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            px, py = x + 0.5, y + 0.5
            for label, f in parts:
                if f(px, py): labels[y][x] = max(labels[y][x], label)
    return labels

def outline(labels):
    g = [['.'] * W for _ in range(H)]
    def lab(xx, yy):
        if 0 <= xx < W and 0 <= yy < H: return labels[yy][xx]
        return 0
    for y in range(H):
        for x in range(W):
            L = labels[y][x]
            if not L: continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = lab(x + dx, y + dy)
                if n == 0 or (n < L and L != BODY):
                    g[y][x] = 'k'
                    break
            else:
                g[y][x] = '?'
    return g, lab

class Head:
    # The head of the sleeping loaf, moved by (dx, dy) whole pixels.
    def __init__(self, dx=0, dy=0, ear=False):
        self.dx, self.dy, self.ear = dx, dy, ear
        ox, oy = dx, dy + OY
        self.skull = ellipse(11.4 + ox, 15.0 + oy, 8.7, 6.9)
        if not ear:
            self.lear = tri((3.2 + ox, 12.0 + oy), (4.6 + ox, 5.2 + oy), (9.6 + ox, 9.6 + oy))
        else:
            self.lear = tri((2.6 + ox, 12.6 + oy), (2.4 + ox, 8.2 + oy), (8.8 + ox, 10.2 + oy))
        self.rear = tri((12.4 + ox, 9.2 + oy), (15.6 + ox, 5.0 + oy), (18.6 + ox, 11.0 + oy))
        self.muzzle = ellipse(9.6 + ox, 18.6 + oy, 4.3, 2.6)

    def part(self):
        return lambda x, y: self.skull(x, y) or self.lear(x, y) or self.rear(x, y)

    def fur(self, px, py):
        # Forehead stripes, white muzzle, pink inner ears.
        ox, oy = self.dx, self.dy + OY
        if self.lear(px, py) and not self.skull(px, py):
            return 'p' if (px > 4.6 + ox and py > 8.3 + oy and not self.ear) else 'o'
        if self.rear(px, py) and not self.skull(px, py):
            return 'p' if (px > 14.0 + ox and py > 7.9 + oy and px < 17.2 + ox) else 'o'
        if self.muzzle(px, py): return 'w'
        if py < 12.4 + oy and (int(px - ox) in (9, 11, 13)): return 'd'
        if py < 12.0 + oy: return 'l'
        return 'o'

    def face(self, g, eyes='closed', mouth=False):
        ox, oy = self.dx, self.dy + OY
        def put(x, y, c): g[y + oy][x + ox] = c
        if eyes == 'closed':  # asleep: soft downward arcs
            for (x, y) in ((5, 16), (6, 17), (7, 17), (8, 16), (12, 16), (13, 17), (14, 17), (15, 16)): put(x, y, 'k')
        elif eyes == 'happy':  # delighted: upward arcs
            for (x, y) in ((5, 16), (6, 15), (7, 15), (8, 16), (12, 16), (13, 15), (14, 15), (15, 16)): put(x, y, 'k')
        elif eyes == 'open':  # round eyes with a glint
            for ex in (6, 13):
                for y in (15, 16, 17):
                    for x in (ex, ex + 1): put(x, y, 'k')
                put(ex + 1, 15, 'w')
        elif eyes == 'look':  # the same, glancing at you
            for ex in (6, 13):
                for y in (15, 16, 17):
                    for x in (ex, ex + 1): put(x, y, 'k')
                put(ex, 15, 'w')
        elif eyes == 'half':  # a slow, sleepy blink
            for ex in (5, 12):
                for x in range(ex, ex + 4): put(x, 16, 'k')
                put(ex + 1, 17, 'k'); put(ex + 2, 17, 'k')
        put(9, 18, 'p'); put(10, 18, 'p')  # nose
        put(4, 18, 'p'); put(15, 18, 'p')  # cheeks
        if mouth:  # a little open "mrrp"
            put(9, 19, 'k'); put(10, 19, 'k')
            put(9, 20, 'p'); put(10, 20, 'p')
            put(8, 20, 'k'); put(11, 20, 'k')
            put(9, 21, 'k'); put(10, 21, 'k')

def loaf(breath=0.0, ear=False, tail=0, head_up=0, eyes='closed', mouth=False):
    b = breath
    body = [ellipse(26.5, 16.4 - b * 0.5 + OY, 15.2, 7.6 + b * 0.55),
            ellipse(34.0, 14.6 - b * 0.6 + OY, 8.4, 8.2 + b * 0.3),
            ellipse(21.0, 15.6 - b * 0.4 + OY, 9.0, 7.0 + b * 0.4)]
    if head_up:
        body.append(ellipse(13.0, 20.4 + OY, 8.0, 4.4))  # the chest, under the lifted head
    tailp = [(40.5, 18.5 + OY), (39, 22.2 + OY), (33, 23.6 + OY), (24, 23.8 + OY), (16, 23.2 + OY),
             (12.5 + tail * 0.6, 21.8 - tail * 0.9 + OY)]
    tailf = capsule_path(tailp, 2.1)
    head = Head(dx=1 if head_up else 0, dy=-head_up, ear=ear)
    anybody = lambda x, y: any(f(x, y) for f in body)
    labels = rasterize([(BODY, anybody), (TAIL, tailf), (HEAD, head.part())])
    g, lab = outline(labels)
    for y in range(H):
        for x in range(W):
            if g[y][x] != '?': continue
            px, py = x + 0.5, y + 0.5
            L = labels[y][x]
            if L == BODY:
                # Light on top, darker underneath; stripes across the back.
                d = math.hypot(px - 41.0, py - 25.0 - OY)
                top = any(lab(x, y - k) != BODY for k in (1, 2, 3))
                stripe = math.sin(d * 1.25) > 0.78 and py < 18.5 + OY and px > 20.5
                spine = abs(py - (9.8 - b * 0.6 + (36 - px) * 0.03) - OY) < 0.6 and 22 < px < 39
                if stripe or spine: g[y][x] = 'd'
                elif top: g[y][x] = 'l'
                elif py > 20 + OY: g[y][x] = 's'
                else: g[y][x] = 'o'
            elif L == TAIL:
                tipzone = px < 15.8
                stripe = int(px) % 5 == 2 and px < 37
                g[y][x] = 'w' if tipzone else ('d' if stripe else ('l' if py < 22.8 + OY else 'o'))
            else:
                g[y][x] = head.fur(px, py)
    head.face(g, eyes, mouth)
    if not head_up:
        # A front paw peeking out under the chin.
        for (x, y) in ((13, 21), (14, 21), (15, 21), (13, 22), (14, 22), (15, 22)):
            if labels[y + OY][x]: g[y + OY][x] = 'w'
        g[22 + OY][16] = 'k'; g[21 + OY][16] = 'k'
    else:
        # Both front paws tucked in under the chest.
        for (x0, x1) in ((6, 9), (11, 14)):
            for x in range(x0, x1 + 1):
                for y in (H - 3, H - 2):
                    if labels[y][x] and g[y][x] != 'k': g[y][x] = 'w'
            g[H - 3][x1 + 1] = 'k'; g[H - 2][x1 + 1] = 'k'
    return [''.join(r) for r in g]

def sit(wag=0, eyes='happy', mouth=True):
    # Sitting up, three-quarters on, the tail up behind and swishing.
    haunch = ellipse(27.5, 27.8, 9.0, 6.0)
    torso = ellipse(20.5, 22.5, 8.2, 9.4)
    tip = [(40.2, 15.6), (37.6, 13.6)] if wag == 0 else [(43.0, 15.6), (43.4, 12.4)]
    tailp = [(34.0, 31.2), (39.0, 29.6), (41.6, 25.0), (41.8, 19.5)] + tip
    tailf = capsule_path(tailp, 2.1)
    legs = [capsule_path([(15.6, 27.0), (15.6, 31.8)], 2.0), capsule_path([(20.4, 27.6), (20.4, 32.0)], 2.0)]
    head = Head(dx=6, dy=-12)
    labels = rasterize([(BODY, lambda x, y: haunch(x, y) or torso(x, y)), (TAIL, tailf),
                        (LEGS, lambda x, y: any(f(x, y) for f in legs)), (HEAD, head.part())])
    g, lab = outline(labels)
    chest = ellipse(17.8, 21.5, 3.4, 4.6)
    for y in range(H):
        for x in range(W):
            if g[y][x] != '?': continue
            px, py = x + 0.5, y + 0.5
            L = labels[y][x]
            if L == BODY:
                top = any(lab(x, y - k) != BODY for k in (1, 2))
                d = math.hypot(px - 33.0, py - 33.5)
                stripe = math.sin(d * 1.3) > 0.8 and px > 23.5 and py < 31
                if chest(px, py): g[y][x] = 'w'
                elif stripe: g[y][x] = 'd'
                elif top: g[y][x] = 'l'
                elif py > 29.5: g[y][x] = 's'
                else: g[y][x] = 'o'
            elif L == TAIL:
                k = path_pos(tailp, px, py)
                stripe = int(k * 14) % 3 == 1 and k < 0.82
                g[y][x] = 'w' if k > 0.88 else ('d' if stripe else 'o')
            elif L == LEGS:
                g[y][x] = 'w' if py > 31.0 else ('l' if px < 15.0 or 19.5 < px < 20.4 else 'o')
            else:
                g[y][x] = head.fur(px, py)
    head.face(g, eyes, mouth)
    return [''.join(r) for r in g]

PAL = {'.': (0, 0, 0, 0), 'k': (59, 36, 32, 255), 'o': (233, 151, 92, 255), 'l': (246, 178, 122, 255),
       'd': (196, 107, 53, 255), 's': (184, 97, 47, 255), 'w': (255, 242, 226, 255), 'p': (242, 160, 174, 255)}

# The order is the frame index the game uses (see scene.cpp).
FRAMES = [
    ('in', loaf(1.0)),                                       # 0 asleep, breathing in
    ('out', loaf(0.0)),                                      # 1 asleep, breathing out
    ('ear', loaf(0.0, ear=True)),                            # 2 an ear twitches
    ('tail', loaf(0.5, tail=1)),                             # 3 the tail tip curls
    ('peek', loaf(0.0, head_up=5, eyes='open')),             # 4 head up, watching the cards
    ('look', loaf(0.0, head_up=5, eyes='look')),             # 5 glancing at you
    ('blink', loaf(0.0, head_up=5, eyes='half')),            # 6 a slow blink
    ('happy', loaf(0.0, head_up=5, eyes='happy', mouth=True)),  # 7 pleased
    ('sit', sit(0)),                                         # 8 sitting up, delighted
    ('sit2', sit(1)),                                        # 9 the tail swishes
]

img = Image.new('RGBA', (len(FRAMES) * (W + 8) + 8, H + 8), (58, 49, 66, 255))
for i, (name, rows) in enumerate(FRAMES):
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.': img.putpixel((4 + i * (W + 8) + x, 4 + y), PAL[ch])
img = img.resize((img.width * 6, img.height * 6), Image.NEAREST)
img.save(sys.argv[1] if len(sys.argv) > 1 else 'cat.png')
if len(sys.argv) > 2:
    with open(sys.argv[2], 'w') as f:
        f.write('// Generated by tools/make_cat.py: Mochi the cat, %d frames of %dx%d.\n' % (len(FRAMES), W, H))
        f.write('// k outline, o fur, l light fur, d stripes, s shade, w white, p pink.\n')
        f.write('constexpr int kCatSpriteW = %d, kCatSpriteH = %d, kCatFrameCount = %d;\n' % (W, H, len(FRAMES)))
        f.write('const char* const kCatFrames[kCatFrameCount][%d] = {\n' % H)
        for name, rows in FRAMES:
            f.write('    {  // %s\n' % name)
            for r in rows: f.write('        "' + r + '",\n')
            f.write('    },\n')
        f.write('};\n')
