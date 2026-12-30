#!/usr/bin/env python3
"""Paints the scenes, from nothing, and writes data/scenes.bin and src/scenes.h. Only the
places of the discs come from the original, in original/.

usage: python3 tools/art/scenes.py [NAME ...]     only looks: build/art/NAME.png"""
import sys

from common import *
import sprites

rng = np.random.default_rng(1986)


def stars(a, n, colours):
    for _ in range(n):
        x, y = rng.integers(0, W), rng.integers(0, H)
        a[y, x] = colours[int(rng.integers(0, len(colours)))]


def bulb(a, x, y, index, dark):
    """A lamp of 6 pixels."""
    a[y:y + 6, x + 1:x + 5] = dark
    a[y + 1:y + 5, x:x + 6] = dark
    a[y + 1:y + 5, x + 1:x + 5] = index + 2
    a[y + 1:y + 4, x + 1:x + 4] = index + 1
    a[y + 1:y + 3, x + 1:x + 3] = index


def mirror_ball(a, cx, cy, r, rows, ramps, seam, seed=4):
    """A ball of flat mirrors. Each has one colour, from its light and from chance."""
    g = np.random.default_rng(seed)
    yy, xx = grid(a)
    dx, dy = (xx - cx) / r, (yy - cy) / r
    m = dx * dx + dy * dy <= 1
    lat = np.arcsin(np.clip(dy, -1, 1))
    band = np.floor((lat / np.pi + 0.5) * rows).astype(int)
    for b in range(rows):
        mid = ((b + 0.5) / rows - 0.5) * np.pi
        n = max(3, int(round(2 * rows * np.cos(mid))))
        c = np.sqrt(np.clip(1 - dy * dy, 1e-6, 1))
        lon = np.arcsin(np.clip(dx / c, -1, 1))
        cell = np.floor((lon / np.pi + 0.5) * n).astype(int)
        for k in range(n):
            q = m & (band == b) & (cell == k)
            if not q.any():
                continue
            l = ((k + 0.5) / n - 0.5) * np.pi
            nx, ny, nz = np.sin(l) * np.cos(mid), np.sin(mid), np.cos(l) * np.cos(mid)
            light = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2]
            ramp = ramps[int(g.integers(0, len(ramps)))] if g.random() < 0.6 else ramps[0]
            v = light * 0.5 + 0.38 + g.random() * 0.34 - 0.17
            a[q] = step(np.array(np.clip(v, 0, 0.999)), ramp)
    edge = np.zeros_like(m)
    edge[1:] |= band[1:] != band[:-1]
    a[m & edge] = seam
    for b in range(rows):
        mid = ((b + 0.5) / rows - 0.5) * np.pi
        n = max(3, int(round(2 * rows * np.cos(mid))))
        c = np.sqrt(np.clip(1 - dy * dy, 1e-6, 1))
        cell = np.floor((np.arcsin(np.clip(dx / c, -1, 1)) / np.pi + 0.5) * n).astype(int)
        e = np.zeros_like(m)
        e[:, 1:] |= cell[:, 1:] != cell[:, :-1]
        a[m & e & (band == b)] = seam
    outline(a, m, seam)
    return m


def bezel(a, metal, x0, y0, x1, y1):
    """The metal around a screen from x0, y0 to x1, y1, with a lamp every 16 pixels."""
    for k, shade in enumerate((0, 3, 2, 2, 2, 1, 1, 0)):
        t = 7 - k
        a[y0 - t - 1, x0 - t - 1:x1 + t + 1] = metal[shade]
        a[y1 + t, x0 - t - 1:x1 + t + 1] = metal[min(shade, 1) if k else 0]
        a[y0 - t - 1:y1 + t + 1, x0 - t - 1] = metal[shade]
        a[y0 - t - 1:y1 + t + 1, x1 + t] = metal[min(shade, 1) if k else 0]


def lamps(a, x0, y0, x1, y1, dark, gap=16):
    """Lamps round a box. Their hues take turns."""
    way = [(x, y0) for x in range(x0, x1 + 1, gap)] + [(x1, y) for y in range(y0 + gap, y1 + 1, gap)] \
        + [(x, y1) for x in range(x1 - gap, x0 - 1, -gap)] + [(x0, y) for y in range(y1 - gap, y0, -gap)]
    for k, (x, y) in enumerate(way):
        bulb(a, x, y, TURNING + 4 * (k % 6), dark)


# --- letters of the title: 5 x 7 blocks, with their corners cut ------------------------------
BLOCKS = {
    'D': ['####.', '##.##', '##.##', '##.##', '##.##', '##.##', '####.'],
    'I': ['####', '.##.', '.##.', '.##.', '.##.', '.##.', '####'],
    'S': ['.####', '##...', '##...', '.###.', '...##', '...##', '####.'],
    'C': ['.####', '##...', '##...', '##...', '##...', '##...', '.####'],
    'O': ['.###.', '##.##', '##.##', '##.##', '##.##', '##.##', '.###.'],
    'A': ['.###.', '##.##', '##.##', '#####', '##.##', '##.##', '##.##'],
    'N': ['##...##', '###..##', '####.##', '##.#.##', '##.####', '##..###', '##...##'],
}


def big_letter(a, c, x, y, s, ramp, side, seam):
    """A letter of mirrors: s pixels for a block, with a thick side at its right and below."""
    rows = BLOCKS[c]
    m = np.zeros(a.shape, bool)
    for j, r in enumerate(rows):
        for i, v in enumerate(r):
            if v == '#':
                m[y + j * s:y + j * s + s, x + i * s:x + i * s + s] = True
    # cut the outer corners
    n = m.copy()
    cut = s // 2
    for j in range(len(rows) + 1):
        for i in range(len(rows[0]) + 1):
            f = lambda q, p: 0 <= q < len(rows) and 0 <= p < len(rows[0]) and rows[q][p] == '#'
            four = f(j - 1, i - 1), f(j - 1, i), f(j, i - 1), f(j, i)
            if sum(four) == 1:
                k = four.index(True)
                for u in range(cut):
                    for v in range(cut - u):
                        px = x + i * s + (-1 - u if k in (0, 2) else u)
                        py = y + j * s + (-1 - v if k in (0, 1) else v)
                        n[py, px] = False
    m = n
    for d in range(6, 0, -1):
        t = np.zeros_like(m)
        t[d:, d:] = m[:-d, :-d]
        a[t] = side[0] if d > 4 else side[1]
    t = np.zeros_like(m)
    outline(a, m, side[0])
    yy, xx = grid(a)
    h = len(rows) * s
    tone = np.clip(1 - (yy - y) / h, 0, 0.999)
    cell = ((xx - x) // (s // 2) + (yy - y) // (s // 2)).astype(int)
    tone = np.clip(np.floor(tone * h / (s // 2)) / (h / (s // 2)) * 0.8 + 0.14 + (cell % 3 == 0) * 0.13, 0, 0.999)
    a[m] = step(tone, ramp)[m]
    a[m & (((xx - x) % (s // 2) == 0) | ((yy - y) % (s // 2) == 0))] = seam
    up = m.copy()
    up[1:] &= ~m[:-1]
    a[up] = ramp[-1]


def big_dan(a, x, y, c):
    """Dan, 170 pixels tall, with his feet at x, y."""
    def P(px, py):
        return x + px, y + py
    e = c['ink']
    suit, pink, gold, skin, hair, glass = c['suit'], c['pink'], c['gold'], c['skin'], c['hair'], c['glass']
    # the arm at his hip, behind
    limb(a, P(-15, -118), P(-37, -102), 8, 7, suit, edge=e)
    limb(a, P(-37, -102), P(-17, -82), 7, 5.5, suit, edge=e)
    # legs: flares, then the boots
    for side in (-1, 1):
        poly(a, [P(side * 19 - 9, -9), P(side * 19 + 9, -9), P(side * 26 + 11, 0), P(side * 26 - 11, 0)], pink[2])
        m = inside(a.shape, [P(side * 26 - 12, -5), P(side * 26 + 13, -5), P(side * 26 + 13, 1), P(side * 26 - 12, 1)])
        a[m] = pink[1]
        outline(a, m, e)
        a[y - 5, int(x + side * 26 - 11):int(x + side * 26 + 12)] = pink[3]
        limb(a, P(side * 8, -74), P(side * 16, -40), 11, 9, suit, edge=e)
        limb(a, P(side * 16, -40), P(side * 24, -14), 8.5, 12.5, suit, edge=e)
    # body
    m = inside(a.shape, [P(-21, -122), P(-12, -128), P(12, -128), P(21, -122), P(15, -86), P(17, -72), P(-17, -72), P(-15, -86)])
    yy, xx = grid(a)
    a[m] = step(np.clip(0.95 - (xx - x + 21) / 46 - np.abs(yy - y + 108) / 160, 0, 0.999), suit)[m]
    outline(a, m, e)
    # the open collar, and a medal
    poly(a, [P(-9, -128), P(9, -128), P(0, -106)], skin[1])
    poly(a, [P(-15, -128), P(-7, -129), P(0, -106), P(-3, -102)], pink[2])
    poly(a, [P(15, -128), P(7, -129), P(0, -106), P(3, -102)], pink[1])
    ball(a, x, y - 110, 3, 3, gold)
    line(a, x, y - 102, x, y - 82, suit[0])
    # belt
    m = inside(a.shape, [P(-16, -83), P(16, -83), P(16, -76), P(-16, -76)])
    a[m] = np.where(xx < x - 4, gold[2], np.where(xx < x + 6, gold[1], gold[0]))[m]
    plate(a, x - 5, y - 84, 10, 9, gold, gold[2])
    # the arm that points up
    limb(a, P(17, -118), P(37, -138), 8, 7, suit, edge=e)
    limb(a, P(37, -138), P(52, -166), 7, 5.5, suit, edge=e)
    limb(a, P(52, -168), P(54, -172), 5.5, 4.5, gold, edge=e)
    limb(a, P(55, -176), P(56, -179), 5, 4.5, skin, edge=e)
    limb(a, P(57, -181), P(62, -192), 2, 1.6, skin, edge=e)
    limb(a, P(-18, -82), P(-14, -80), 5, 4.5, skin, edge=e)
    # helmet: glass behind, the head, then the rim
    hx, hy = x, y - 146
    ball(a, hx, hy, 24, 24, glass[:3])
    ball(a, hx, hy - 3, 17, 16, hair, edge=hair[0])
    ball(a, hx, hy + 2, 11, 13, skin)
    poly(a, [(hx - 12, hy - 5), (hx + 12, hy - 5), (hx + 11, hy + 1), (hx + 3, hy + 1), (hx, hy - 2), (hx - 3, hy + 1), (hx - 11, hy + 1)], e)
    line(a, hx - 9, hy - 3, hx - 5, hy - 3, glass[-1])
    line(a, hx + 4, hy - 3, hx + 7, hy - 3, glass[-2])
    line(a, hx - 1, hy + 4, hx + 1, hy + 4, skin[0])
    line(a, hx - 4, hy + 8, hx + 4, hy + 8, skin[0])
    line(a, hx - 3, hy + 9, hx + 3, hy + 9, glass[-1])
    d = np.hypot(xx - hx, yy - hy)
    a[(d > 22.5) & (d <= 25)] = glass[-2]
    a[(d > 25) & (d <= 26)] = e
    angle = np.arctan2(yy - hy, xx - hx)
    a[(d > 22.5) & (d <= 25) & (angle > -2.9) & (angle < -1.2)] = glass[-1]
    a[(d > 18) & (d <= 20.5) & (angle > -2.7) & (angle < -2.0)] = glass[-1]
    m = inside(a.shape, [P(-15, -127), P(15, -127), P(17, -121), P(-17, -121)])
    a[m] = np.where(xx < x - 5, gold[3], np.where(xx < x + 7, gold[2], gold[1]))[m]
    outline(a, m & (yy > y - 122), e)


def title():
    p = common(Colours())
    a = np.zeros((H, W), int)
    sky = p.ramp('sky', (0, 0, 1), (0, 0, 2), (1, 0, 2), (1, 0, 3), (2, 0, 3), (2, 0, 4), (3, 0, 4))
    beams = p.ramp('beams', (1, 1, 4), (2, 1, 5), (1, 2, 5), (3, 2, 6), (2, 4, 6))
    star = p.ramp('star', (2, 2, 4), (4, 4, 6), (7, 7, 7))
    c = {'ink': p.ramp('ink', (0, 0, 1))[0], 'suit': p.ramp('suit', (2, 2, 4), (3, 3, 6), (4, 5, 6), (6, 6, 7), (7, 7, 7)),
         'pink': p.ramp('pink', (3, 0, 2), (5, 0, 4), (7, 1, 5), (7, 4, 6)), 'gold': p.ramp('gold', (3, 1, 0), (5, 3, 0), (7, 5, 0), (7, 7, 3)),
         'skin': p.ramp('skin', (4, 2, 1), (6, 3, 2), (7, 5, 3), (7, 6, 4)), 'hair': p.ramp('hair', (1, 0, 0), (2, 1, 0), (3, 1, 1), (4, 2, 1)),
         'glass': p.ramp('glass', (0, 1, 3), (0, 2, 4), (1, 3, 5), (3, 6, 7), (7, 7, 7))}
    silver = p.ramp('silver', (0, 0, 2), (1, 1, 3), (2, 2, 5), (3, 4, 6), (5, 6, 7), (7, 7, 7))
    rose = p.ramp('rose', (2, 0, 2), (3, 0, 3), (5, 0, 4), (6, 2, 5), (7, 4, 7), (7, 7, 7))
    aqua = p.ramp('aqua', (0, 1, 2), (0, 2, 4), (0, 4, 5), (1, 6, 7), (4, 7, 7), (7, 7, 7))
    yy, xx = grid(a)
    a[:] = sky[0]
    # flat clouds of light, one inside the other
    for k, (r, s) in enumerate(((1.0, 1), (0.84, 2), (0.68, 3), (0.53, 4), (0.39, 5), (0.26, 6))):
        wave = 9 * np.sin(xx / 23 + k) + 6 * np.sin(xx / 11 + 2 * k)
        a[(np.abs(yy - 150 + (xx - 160) * 0.28 + wave) < 105 * r)] = sky[s]
    stars(a, 170, star[[0, 0, 1, 2]])
    # beams from the mirror ball
    bx, by = 92, 62
    for k, (t, w) in enumerate(((0.10, 0.05), (0.42, 0.06), (0.78, 0.05), (1.15, 0.06), (1.62, 0.05), (2.05, 0.07), (2.5, 0.05), (2.95, 0.05))):
        ang = np.arctan2(yy - by, xx - bx)
        m = np.abs(ang - t) < w
        a[m] = beams[k % 5]
        a[np.abs(ang - t) < w / 3] = beams[(k % 5 + 1) % 5]
    # the floor of lit tiles
    floor = 206
    hues = [TURNING + 4 * k for k in range(6)]
    for y in range(floor, H):
        z = 46 / (y - floor + 14)
        for x in range(W):
            u, v = (x - 160) * z / 17, z * 9
            i, j = int(np.floor(u)), int(np.floor(v))
            fu, fv = u - i, v - j
            grout = fu < 0.06 * z + 0.02 or fv < 0.10
            a[y, x] = c['ink'] if grout else hues[(i * 2 + j * 3) % 6] + (3 if (i + j) % 2 else 2)
    a[floor - 1] = beams[3]
    a[floor - 2] = c['ink']
    line(a, bx, 0, bx, 24, silver[4])
    line(a, bx + 1, 0, bx + 1, 24, silver[2])
    mirror_ball(a, bx, by, 38, 13, [silver, rose, aqua, silver], silver[0])
    for sx, sy in ((bx - 17, by - 21), (bx + 14, by - 9), (bx - 3, by + 16)):
        for d in range(1, 8):
            for ux, uy in ((d, 0), (-d, 0), (0, d), (0, -d)):
                a[sy + uy, sx + ux] = star[2] if d < 5 else star[1]
        a[sy - 1:sy + 2, sx - 1:sx + 2] = star[2]
    # the name
    inks = []
    for name, top, mid, low in (('m', (7, 5, 7), (7, 1, 5), (4, 0, 3)), ('g', (5, 7, 5), (1, 7, 2), (0, 3, 1)), ('r', (7, 5, 4), (7, 1, 0), (3, 0, 0)),
                                ('y', (7, 7, 5), (7, 6, 0), (5, 2, 0)), ('c', (5, 7, 7), (0, 6, 7), (0, 2, 4))):
        r = [tuple(round(l + (t - l) * k / 2) for l, t in zip(low, mid)) for k in range(3)]
        r += [tuple(round(l + (t - l) * k / 2) for l, t in zip(mid, top)) for k in (1, 2)]
        inks.append(p.ramp('ink_' + name, *r))
    seam = p.ramp('seam', (1, 0, 2))[0]
    x = 10
    for k, ch in enumerate('DISCO'):
        big_letter(a, ch, x, 101, 7, inks[k], (c['ink'], inks[k][0]), seam)
        x += len(BLOCKS[ch][0]) * 7 + 6
    x = 24
    for k, ch in enumerate('DAN'):
        big_letter(a, ch, x, 156, 7, inks[(k + 3) % 5], (c['ink'], inks[(k + 3) % 5][0]), seam)
        x += len(BLOCKS[ch][0]) * 7 + 6
    # Dan on a disc
    m = ball(a, 250, 229, 56, 12, silver, edge=c['ink'])
    m = ball(a, 250, 224, 56, 12, aqua[[3, 3, 3]], edge=c['ink'])
    ball(a, 250, 224, 50, 9.6, aqua[[4, 4, 4]])
    ball(a, 250, 224, 42, 7.2, aqua[[3, 3, 3]])
    big_dan(a, 250, 222, c)
    # the plate for the credits
    metal = np.array([METAL, METAL + 1, METAL + 2])
    plate(a, 28, 241, 264, 13, metal, NIGHT)
    return a, p


def console():
    """The ship's screen: the menu and the briefing are on it."""
    p = common(Colours())
    a = np.zeros((H, W), int)
    hull = p.ramp('hull', (0, 0, 1), (1, 1, 2), (1, 1, 3), (2, 2, 4), (3, 3, 5))
    metal = p.ramp('metal', (1, 1, 2), (2, 2, 4), (4, 4, 5), (6, 6, 7))
    screen = p.ramp('screen', (0, 0, 1), (0, 0, 2), (0, 1, 2))
    glow = p.ramp('glow', (0, 2, 3), (0, 4, 4), (2, 7, 6))
    # plates of the hull
    a[:] = hull[2]
    for y in range(0, H, 32):
        for x in range(-16 * (y // 32 % 2), W, 40):
            x0, w = max(x, 0), min(x + 40, W) - max(x, 0)
            if w > 2:
                plate(a, x0, y, w, min(32, H - y), hull[1:4], hull[2])
                for px, py in ((x0 + 3, y + 3), (x0 + w - 5, y + 3), (x0 + 3, y + 27), (x0 + w - 5, y + 27)):
                    if px > 0:
                        a[py:py + 2, px:px + 2] = hull[0]
                        a[py, px] = hull[4]
    bezel(a, metal, 26, 26, 294, 230)
    rect(a, 26, 26, 268, 204, screen[0])
    # the reactor, faint on the glass
    for r, k in ((92.5, 1), (90.5, 0), (70.5, 1), (68.5, 0), (44.5, 2), (42.5, 0)):
        yy, xx = grid(a)
        m = (np.hypot(xx - 160, yy - 128) <= r) & (xx >= 26) & (xx < 294) & (yy >= 26) & (yy < 230)
        a[m] = screen[k]
    for t in range(6):
        c_, s_ = np.cos(t * np.pi / 3), np.sin(t * np.pi / 3)
        for w in (-1, 0, 1):
            line(a, 160 + 44 * c_ - w * s_, 128 + 44 * s_ + w * c_, 160 + 92 * c_ - w * s_, 128 + 92 * s_ + w * c_, screen[1])
    for x, y, dx, dy in ((26, 26, 1, 1), (293, 26, -1, 1), (26, 229, 1, -1), (293, 229, -1, -1)):
        for k in range(12):
            a[y, x + dx * k] = glow[1]
            a[y + dy * k, x] = glow[1]
        a[y, x] = glow[2]
    lamps(a, 5, 5, 309, 245, hull[0])
    return a, p


def fame():
    """The dance floor behind the best scores."""
    p = common(Colours())
    a = np.zeros((H, W), int)
    wall = p.ramp('wall', (0, 0, 1), (1, 0, 2), (1, 0, 3), (2, 0, 3), (2, 0, 4))
    cone = p.ramp('cone', (2, 1, 4), (3, 1, 5), (1, 2, 4), (1, 3, 5), (3, 0, 3), (4, 1, 4))
    ink = p.ramp('ink', (0, 0, 1))[0]
    silver = p.ramp('silver', (0, 0, 2), (1, 1, 3), (2, 2, 5), (3, 4, 6), (5, 6, 7), (7, 7, 7))
    rose = p.ramp('rose', (2, 0, 2), (3, 0, 3), (5, 0, 4), (6, 2, 5), (7, 4, 7), (7, 7, 7))
    aqua = p.ramp('aqua', (0, 1, 2), (0, 2, 4), (0, 4, 5), (1, 6, 7), (4, 7, 7), (7, 7, 7))
    metal = p.ramp('metal', (1, 1, 2), (2, 2, 4), (4, 4, 5), (6, 6, 7))
    yy, xx = grid(a)
    a[:] = wall[1]
    for x in range(0, W, 20):               # curtains
        for k, s in enumerate((0, 1, 1, 2, 2, 3, 3, 4, 3, 3, 2, 2, 2, 1, 1, 1, 0, 0, 0, 0)):
            if x + k < W:
                a[:, x + k] = wall[s]
    for lx, hx, k in ((40, 120, 0), (280, 200, 2), (12, 40, 4), (308, 280, 4)):
        for w, s in ((34, 0), (18, 1)):
            poly(a, [(lx - 3, 0), (lx + 3, 0), (hx + w, 206), (hx - w, 206)], cone[k + s])
    floor = 206
    for y in range(floor, H):
        z = 46 / (y - floor + 14)
        for x in range(W):
            u, v = (x - 160) * z / 17, z * 9
            i, j = int(np.floor(u)), int(np.floor(v))
            grout = u - i < 0.06 * z + 0.02 or v - j < 0.10
            a[y, x] = ink if grout else TURNING + 4 * ((i * 2 + j * 3) % 6) + (3 if (i + j) % 2 else 2)
    a[floor - 2:floor] = ink
    for sx in (30, 290):                    # two small mirror balls
        line(a, sx, 0, sx, 40, silver[4])
        mirror_ball(a, sx, 58, 20, 9, [silver, rose, aqua], silver[0], seed=sx)
    rect(a, 60, 28, 200, 16, ink)
    plate(a, 60, 28, 200, 16, metal, ink)
    bezel(a, metal, 68, 60, 252, 156)
    rect(a, 68, 60, 184, 96, ink)
    plate(a, 56, 165, 208, 38, metal, ink)
    return a, p


# --- the reactor ----------------------------------------------------------------------------------
PLACES = [(d[3], d[4]) for d in sprites.discs()]      # column and row of each disc
ROWS = [(y, tuple(c for c, r in PLACES if r == y)) for y in sorted({r for _, r in PLACES})]
DISC_COLOURS = 128                              # 8 for each state: 0 to 6, then a disc that is gone


def disc_hues(p):
    hot = [((0, 2, 0), (0, 4, 1), (1, 6, 1), (4, 7, 3)), ((0, 2, 3), (0, 4, 5), (0, 6, 7), (4, 7, 7)), ((0, 0, 3), (0, 1, 5), (0, 2, 7), (3, 5, 7)),
           ((2, 0, 2), (4, 0, 4), (6, 1, 6), (7, 4, 7)), ((3, 2, 0), (5, 3, 0), (7, 6, 0), (7, 7, 4)), ((2, 2, 3), (4, 4, 5), (6, 6, 7), (7, 7, 7)),
           ((2, 0, 0), (4, 0, 0), (7, 1, 0), (7, 4, 3)), ((0, 0, 0), (1, 0, 0), (1, 1, 1), (2, 2, 2))]
    for n, (deep, low, mid, top) in enumerate(hot):
        half = tuple((x + y + 1) // 2 for x, y in zip(low, mid))
        p.put(DISC_COLOURS + 8 * n, [(0, 0, 1), deep, low, half, mid, top, (7, 7, 7) if n != 7 else (5, 2, 0), (0, 0, 0)])


def disc():
    """32 x 28: a lit plate on a thick ring. A pixel is 0 to 7, or transparent."""
    a = np.full((28, 32), TRANSPARENT)
    ball(a, 15.5, 16, 16.4, 11.4, np.array([0]))
    ball(a, 15.5, 15, 15.8, 10.8, np.array([1, 1, 2, 2]))
    for x in range(3, 30, 4):                   # lamps in the ring
        dy = 10.8 * np.sqrt(max(0, 1 - ((x - 15.5) / 15.8) ** 2))
        y = int(15 + dy) - 2
        if y > 16:
            a[y:y + 2, x:x + 2] = 5
    ball(a, 15.5, 10.5, 16, 10.6, np.array([0]))
    ball(a, 15.5, 10, 15.6, 10, np.array([5]))
    ball(a, 15.5, 10.6, 15.4, 9.8, np.array([3]))
    ball(a, 15.5, 10.4, 12.6, 7.8, np.array([2]))
    ball(a, 15.5, 10.8, 12.4, 7.6, np.array([4]))
    yy, xx = grid(a)
    a[(a == 4) & (xx - 15.5 + (yy - 10) * 1.6 < -9)] = 5
    return a


def disc_gone():
    """The same place when it has blown up: the ring, broken, and embers."""
    a = np.full((28, 32), TRANSPARENT)
    ball(a, 15.5, 16, 16.4, 11.4, np.array([0]))
    ball(a, 15.5, 15, 15.8, 10.8, np.array([2, 2, 3, 3]))
    ball(a, 15.5, 10.5, 16, 10.6, np.array([5]))
    ball(a, 15.5, 11.2, 15, 9.8, np.array([1]))
    ball(a, 15.5, 12.4, 13, 8, np.array([7]))
    for x, y in ((6, 9), (11, 15), (20, 17), (25, 11), (15, 6), (9, 12), (22, 7)):
        a[y, x] = 6
    for pts in ([(2, 4), (9, 8), (4, 10)], [(28, 5), (22, 8), (27, 12)], [(12, 22), (15, 14), (19, 22)]):
        poly(a, pts, 0)
        line(a, *pts[0], *pts[1], 3)
    return a


def reactor():
    p = common(Colours(0, 128))
    disc_hues(p)
    a = np.zeros((H, W), int)
    void = p.ramp('void', (0, 0, 1), (0, 0, 2), (1, 0, 2), (1, 0, 3), (2, 0, 3), (2, 1, 4))
    pipe = p.ramp('pipe', (0, 0, 1), (1, 1, 2), (1, 2, 3), (2, 3, 4), (3, 5, 6))
    hull = p.ramp('hull', (0, 0, 1), (1, 1, 2), (1, 1, 3), (2, 2, 4), (3, 3, 5), (4, 4, 6))
    warm = p.ramp('warm', (2, 1, 0), (5, 2, 0), (7, 5, 0), (7, 7, 4))
    cool = p.ramp('cool', (0, 1, 2), (0, 3, 4), (0, 5, 6), (4, 7, 7))
    yy, xx = grid(a)
    a[:] = void[0]
    # the core, deep under the discs: rings of light, one inside the other
    cx, cy = 160, 146
    for k, r in enumerate((150, 122, 96, 70, 44)):
        a[(xx - cx) ** 2 + ((yy - cy) * 1.25) ** 2 <= r * r] = void[k + 1]
        d = np.sqrt((xx - cx) ** 2 + ((yy - cy) * 1.25) ** 2)
        a[(d > r - 2) & (d <= r)] = void[min(k + 2, 5)]
    for t in range(12):
        ang = t * np.pi / 6 + 0.26
        line(a, cx + 44 * np.cos(ang), cy + 35 * np.sin(ang), cx + 150 * np.cos(ang), cy + 120 * np.sin(ang), void[4])
    # pipes from disc to disc, for each jump that Dan can make
    centre = [(32 + c * 8 + 16, 32 + r * 8 + 13, n) for n, (r, cols) in enumerate(ROWS) for c in cols]
    for i, (x1, y1, r1) in enumerate(centre):
        for x2, y2, r2 in centre[i + 1:]:
            if (r1 == r2 and x2 - x1 == 48) or (r2 == r1 + 1 and abs(x2 - x1) == 24):
                for w, s in ((4, 0), (3, 1), (2, 2), (1, 3)):
                    for d in range(-w, w + 1):
                        if r1 == r2:
                            line(a, x1, y1 + d, x2, y2 + d, pipe[s] if s != 3 or d < 1 else pipe[2])
                        else:
                            line(a, x1 + d, y1, x2 + d, y2, pipe[s] if s != 3 or d < 1 else pipe[2])
    for i, (x1, y1, r1) in enumerate(centre):       # joints
        for x2, y2, r2 in centre[i + 1:]:
            if r1 == r2 and x2 - x1 == 48:
                mx = (x1 + x2) // 2
                rect(a, mx - 3, y1 - 5, 7, 11, pipe[0])
                rect(a, mx - 2, y1 - 4, 5, 9, pipe[3])
                rect(a, mx - 2, y1 - 4, 1, 9, pipe[4])
                rect(a, mx - 1, y1 - 1, 3, 3, warm[2])
    # the walls
    for side in (0, 1):
        x0 = 0 if side == 0 else 286
        rect(a, x0, 0, 34, H, hull[1])
        edge = 33 if side == 0 else 286
        a[:, edge] = hull[0]
        a[:, edge - 1 if side == 0 else edge + 1] = hull[4]
        for y in range(4, H, 42):
            plate(a, x0 + 4, y, 24, 38, hull[[0, 2, 4]], hull[2])
            plate(a, x0 + 8, y + 4, 16, 14, hull[[4, 0, 0]], hull[0])
            k = y // 42
            if (k + side) % 3 == 0:                 # a gauge
                for j in range(5):
                    rect(a, x0 + 10, y + 6 + 2 * j, 12, 1, cool[3 if j > 1 else 1])
            elif (k + side) % 3 == 1:               # a window with a warm light
                rect(a, x0 + 10, y + 6, 12, 10, warm[1])
                rect(a, x0 + 10, y + 6, 12, 5, warm[2])
                rect(a, x0 + 12, y + 7, 4, 2, warm[3])
            else:
                for j in range(3):
                    bulb(a, x0 + 9 + 5 * j, y + 8, TURNING + 4 * (j * 2 + side), hull[0])
            for j in range(4):                      # grilles
                rect(a, x0 + 8, y + 22 + 4 * j, 16, 2, hull[0])
                rect(a, x0 + 8, y + 23 + 4 * j, 16, 1, hull[1])
    # beams over the top, and the panel
    rect(a, 34, 0, 252, 22, hull[1])
    for x in range(34, 286, 28):
        plate(a, x, 2, 26, 17, hull[[0, 2, 4]], hull[2])
        poly(a, [(x + 4, 16), (x + 12, 5), (x + 14, 5), (x + 22, 16)], hull[1])
        rect(a, x + 11, 9, 4, 4, cool[2])
        rect(a, x + 11, 9, 2, 2, cool[3])
    a[21, 34:286] = hull[4]
    a[22, 34:286] = hull[0]
    panel(a, 40, 28, 240, 32, 47)
    # the floor
    rect(a, 34, 240, 252, 16, hull[1])
    a[240, 34:286] = hull[5]
    for x in range(36, 284, 10):
        poly(a, [(x, 255), (x + 5, 244), (x + 9, 244), (x + 4, 255)], warm[1] if x // 10 % 2 else hull[0])
    return a, p


def panel(a, x, y, w, h, bar):
    """The plate behind the score, the lives and the energy. bar is the first row of the bar's slot."""
    plate(a, x, y, w, h, np.array([METAL, METAL + 1, METAL + 2]), NIGHT)
    rect(a, 46, bar, 228, 10, SHADOW)
    a[bar + 9, 46:274] = METAL + 1
    a[bar:bar + 10, 273] = METAL + 1


# --- the tunnel ------------------------------------------------------------------------------------
GROW, NEAR, FACE, FINE = 1.35, 7.4, 62, 6       # as in src/view/view.c
CX, CY, HALF_W, HALF_H = 160, 120, 138, 60


def tunnel():
    """An index here is a place in depth, on one of three faces. The program gives it a colour."""
    p = common(Colours())
    for face in range(3):
        for k in range(FACE):
            v = k * 7 // FACE
            ring = k // FINE % 3 == 0
            p.rgb[face * FACE + k] = (v if ring else 0, 0 if ring else v, v if face else (v + 1) // 2)
    p.put(186, [(0, 0, 0), (0, 0, 1), (0, 1, 2), (0, 3, 4), (2, 6, 6), (6, 7, 7)])
    yy, xx = grid(np.zeros((H, W)))
    ax, ay = np.abs(xx - CX + 0.5) / HALF_W, (yy - CY + 0.5) / HALF_H
    rho = np.maximum(ax, np.abs(ay))
    u = NEAR + np.log(np.maximum(rho, 1e-6)) / np.log(GROW)
    face = np.where(ax >= np.abs(ay), 1, np.where(ay > 0, 0, 2))
    a = face * FACE + np.clip((u * FINE).astype(int), 0, FACE - 1)
    a[u < 0] = 186
    # the edges between the faces, and strips of light on the floor and the walls
    for sx in (-1, 1):
        for sy in (-1, 1):
            for r in np.linspace(0.115, 2.4, 900):
                x, y = CX + sx * HALF_W * r - 0.5, CY + sy * HALF_H * r - 0.5
                for d in range(-1, 2) if r > 0.6 else (0,):
                    if 0 <= round(x) + d < W and 0 <= round(y) < H:
                        a[round(y), round(x) + d] = 187 if d else 188
    for lane in (-0.46, 0.46):
        for r in np.linspace(0.13, 2.4, 900):
            x, y = CX + HALF_W * lane * r - 0.5, CY + HALF_H * r - 0.5
            w = int(r * 1.6)
            for d in range(-w, w + 1):
                if 0 <= round(x) + d < W and 0 <= round(y) < H:
                    a[round(y), round(x) + d] = 189 if r < 0.4 else 190 if r < 0.8 or abs(d) == w else 191
    for sx in (-1, 1):
        for r in np.linspace(0.13, 1.3, 700):
            x, y = CX + sx * HALF_W * r - 0.5, CY - HALF_H * 0.34 * r - 0.5
            w = int(r * 1.5)
            for d in range(-w, w + 1):
                if 0 <= round(x) < W and 0 <= round(y) + d < H:
                    a[round(y) + d, round(x)] = 189 if r < 0.4 else 190 if r < 0.8 or abs(d) == w else 191
    panel(a, 40, 26, 240, 18, 60)
    # only the text is up there; the energy has a plate of its own, below
    a2 = face * FACE + np.clip((u * FINE).astype(int), 0, FACE - 1)
    a[60:70, 46:274] = np.where(u[60:70, 46:274] < 0, 186, a2[60:70, 46:274])
    plate(a, 40, 186, 240, 20, np.array([METAL, METAL + 1, METAL + 2]), NIGHT)
    rect(a, 46, 191, 228, 10, SHADOW)
    a[200, 46:274] = METAL + 1
    a[191:201, 273] = METAL + 1
    return a, p


SCENES = [('title', title), ('console', console), ('fame', fame), ('reactor', reactor), ('tunnel', tunnel)]


def main():
    names = sys.argv[1:]
    parts, sheets = [], []
    for name, f in SCENES:
        if names and name not in names:
            continue
        a, p = f()
        if name == 'reactor':
            look = a.copy()
            for n, (r, cols) in enumerate(ROWS):
                for k, c in enumerate(cols):
                    s = (n * 5 + k) % 8
                    d = disc_gone() if s == 7 else disc()
                    y, x = 32 + r * 8, 32 + c * 8
                    look[y:y + 28, x:x + 32] = np.where(d == TRANSPARENT, look[y:y + 28, x:x + 32], d + DISC_COLOURS + 8 * s)
            show(look, p, name + '.png')
        else:
            show(a, p, name + '.png')
        parts += [pack(a), p.bytes()]
        print(name, len(parts[-2]), 'bytes,', p.next, 'colours')
    if names:
        return
    parts.append(b''.join(d.T.astype(np.uint8).tobytes() for d in (disc(), disc_gone())))
    parts.append(b''.join(s.astype(np.uint8).tobytes() for s in sprites.own()))
    at, head = 4 * len(parts), b''
    for x in parts:
        head += struct.pack('<I', at)
        at += len(x)
    data = head + b''.join(parts)
    (TOP / 'data' / 'scenes.bin').write_bytes(data)
    lines = ['/* Written by tools/art/scenes.py. */', '#ifndef SCENES_H', '#define SCENES_H', '', f'#define SCENES_SIZE   {len(data)}UL']
    lines += [f'#define SCENE_{n.upper():<10} {k}' for k, (n, _) in enumerate(SCENES)]
    lines += [f'#define PART_DISCS       {2 * len(SCENES)}', f'#define PART_SPRITES     {2 * len(SCENES) + 1}', '', '#endif', '']
    (TOP / 'src' / 'scenes.h').write_text('\n'.join(lines))
    print(len(data), 'bytes')


if __name__ == '__main__':
    main()
