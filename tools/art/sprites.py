#!/usr/bin/env python3
"""Paints the cast over the original's pictures. It reads their shapes from original/, writes
art/cast/*.png, and the masks come from those: tools/masks.py make cast.

usage: python3 tools/art/sprites.py"""
import json
import sys

from PIL import Image

from common import *

p = Colours(1, 128)
INK = p.ramp('ink', (0, 0, 1), (1, 1, 3))
GLASS = p.ramp('glass', (0, 1, 3), (1, 2, 4), (2, 5, 7), (5, 7, 7))
HAIR = p.ramp('hair', (1, 0, 0), (2, 1, 0), (4, 2, 1), (5, 3, 1))
SKIN = p.ramp('skin', (4, 2, 1), (6, 3, 2), (7, 5, 3), (7, 6, 4))
SUIT = p.ramp('suit', (2, 2, 5), (4, 4, 6), (6, 6, 7), (7, 7, 7))
GOLD = p.ramp('gold', (4, 2, 0), (6, 3, 0), (7, 5, 0), (7, 7, 3))
PINK = p.ramp('pink', (3, 0, 2), (5, 0, 4), (7, 1, 5), (7, 4, 6))
GUN = p.ramp('gun', (1, 2, 2), (2, 5, 4), (4, 7, 5))
RED = p.ramp('red', (2, 0, 0), (4, 0, 0), (6, 1, 0), (7, 3, 1), (7, 6, 4))
STEEL = p.ramp('steel', (2, 2, 3), (4, 4, 5), (7, 7, 7))
ATOM = p.ramp('atom', (0, 1, 3), (0, 3, 5), (0, 5, 7), (3, 7, 7), (7, 7, 7))
SPARK = p.ramp('spark', (6, 1, 0), (7, 4, 0), (7, 7, 0), (7, 7, 5))
HOLE = p.ramp('hole', (0, 0, 0), (1, 0, 1), (2, 1, 3), (5, 3, 7))
BOLT = p.ramp('bolt', (0, 3, 1), (0, 5, 1), (2, 7, 2), (6, 7, 6))
BEAM = p.ramp('beam', (1, 1, 5), (1, 3, 7), (3, 5, 7), (6, 7, 7))
LASER = p.ramp('laser', (3, 0, 0), (6, 0, 0), (7, 2, 1), (7, 6, 5))
# The pacmen: 6 colours of 16 indexes each. The sprite's palette offset takes one.
PAC = 128
for n, ramp in enumerate([
        [(1, 0, 2), (2, 1, 3), (3, 2, 4), (4, 3, 6), (6, 5, 7)],        # the original's black
        [(0, 0, 3), (0, 1, 5), (0, 3, 7), (2, 5, 7), (5, 7, 7)],
        [(3, 0, 0), (5, 0, 0), (7, 1, 0), (7, 3, 2), (7, 6, 5)],
        [(0, 2, 0), (0, 4, 0), (0, 6, 1), (3, 7, 2), (6, 7, 5)],
        [(4, 2, 0), (6, 4, 0), (7, 6, 0), (7, 7, 2), (7, 7, 6)],
        [(2, 2, 4), (4, 4, 5), (5, 5, 6), (6, 6, 7), (7, 7, 7)]]):
    p.put(PAC + 16 * n, [(0, 0, 1)] + ramp)
    p.put(PAC + 16 * n + 6, [(7, 7, 7), (0, 0, 0)])
p.put(TRANSPARENT, [(7, 0, 5)])

T = TRANSPARENT


def tape():
    """gfx/pictures.json, the original's code block, and its first address."""
    with open(TOP / 'gfx' / 'pictures.json') as f:
        tables = json.load(f)
    piece = tables['regions'][0]['pieces'][0]
    data = next((TOP / 'original').glob('*.tzx')).read_bytes()
    return tables, data[piece['offset']:piece['offset'] + piece['length']], int(tables['regions'][0]['first'], 0)


def discs():
    """The 23 records of the discs, 5 bytes each."""
    _, code, first = tape()
    return [code[0xEDD6 - first + 5 * n:][:5] for n in range(23)]


def original():
    """The pictures of gfx/pictures.json, as arrays of 0 and 1."""
    tables, code, first = tape()
    pics = {}
    for t in tables['pictures']:
        at, w, h = int(t['address'], 0) - first, t['width_bytes'], t['height']
        pics[t['id'].split('/')[1]] = np.unpackbits(np.frombuffer(code[at:at + w * h], np.uint8)).reshape(h, w * 8)
    return pics


def outside(b):
    """The empty pixels that are connected with the edge."""
    h, w = b.shape
    big = np.zeros((h + 2, w + 2), bool)
    big[0, 0] = True
    free = np.ones_like(big)
    free[1:-1, 1:-1] = b == 0
    while True:
        n = big.copy()
        n[1:] |= big[:-1]
        n[:-1] |= big[1:]
        n[:, 1:] |= big[:, :-1]
        n[:, :-1] |= big[:, 1:]
        n &= free
        if (n == big).all():
            return big[1:-1, 1:-1]
        big = n


def across(b, y, x):
    """0 at the left end of a run of pixels, 1 at its right end."""
    l = r = x
    while l and b[y, l - 1]:
        l -= 1
    while r + 1 < b.shape[1] and b[y, r + 1]:
        r += 1
    return (x - l + 0.5) / (r - l + 1)


def shade(b, y, x, ramp):
    n = len(ramp)
    return ramp[max(0, min(n - 1, int((1 - across(b, y, x)) * n)))]


def base(b, rim=True):
    """Holes in a figure are dark lines, and it has a dark edge."""
    a = np.full(b.shape, T)
    a[(b == 0) & ~outside(b)] = INK[1]
    if rim:
        m = b == 1
        o = np.zeros_like(m)
        o[1:] |= m[:-1]; o[:-1] |= m[1:]; o[:, 1:] |= m[:, :-1]; o[:, :-1] |= m[:, 1:]
        a[o & ~m & (a == T)] = INK[0]
    return a


def dan(b, way):
    a = base(b)
    back, side, left = way in (1, 2), way in (3, 6), way in (1, 5, 6)
    # the glass of the helmet
    for y in range(1, 7):
        lit = np.flatnonzero(b[y])
        for x in range(lit[0], lit[-1] + 1):
            if not b[y, x]:
                a[y, x] = GLASS[0] if x < 9 else GLASS[1]
    for y in range(31):
        lit = np.flatnonzero(b[y])
        for x in lit:
            ring = y == 0 or y < 6 and x in (lit[0], lit[-1])
            if ring:
                a[y, x] = GLASS[3] if x < 9 and y < 4 else GLASS[2]
            elif y < 8 and 4 <= x <= 11:
                front = x >= 8 if way == 3 else x <= 7
                if y < 3 or back or side and not front:
                    a[y, x] = shade(b, y, x, HAIR)
                else:
                    a[y, x] = shade(b, y, x, SKIN)
            elif y == 8 and 4 <= x <= 11:
                a[y, x] = shade(b, y, x, GOLD)
            elif y < 27:
                a[y, x] = shade(b, y, x, SUIT)
            else:
                a[y, x] = shade(b, y, x, PINK)
    # his gun, his glove and his belt
    guns = {1: [(7, 0), (8, 1), (9, 2)], 3: [(14, x) for x in range(10, 16)], 4: [(16, 14), (17, 15), (15, 13)]}
    mirror = {2: 1, 6: 3, 5: 4}
    for y, x in guns[mirror.get(way, way)]:
        x = 15 - x if way in mirror else x
        if b[y, x]:
            a[y, x] = GUN[2] if way not in (3, 6) or x in (11, 13, 4, 2) else GUN[1]
    for y, x in {1: [(10, 2), (10, 3)], 3: [(14, 7), (14, 8), (14, 9)], 4: [(14, 11), (14, 12), (15, 12)]}[mirror.get(way, way)]:
        x = 15 - x if way in mirror else x
        if b[y, x]:
            a[y, x] = PINK[2]
    for y in (15, 16):
        for x in range(5, 11):
            if b[y, x] and not (side and y == 15):
                a[y, x] = shade(b, y, x, GOLD) if y == 15 else a[y, x]
    return a


def run(b):
    a = base(b)
    for y in range(25):
        for x in np.flatnonzero(b[y]):
            ramp = HAIR if y < 4 else SKIN if y == 4 else SUIT if y < 21 else PINK
            if 6 < y < 11 and (x < 3 or x > 13):
                ramp = SKIN
            a[y, x] = shade(b, y, x, ramp)
        if y == 12:
            for x in range(4, 12):
                if a[y, x] in INK:
                    a[y, x] = GOLD[2] if x < 8 else GOLD[1]
        if y == 5:
            for x in np.flatnonzero(b[y]):
                a[y, x] = PINK[2] if x < 8 else PINK[1]
    return a


def ron(b):
    a = base(b)
    rows = np.flatnonzero(b.sum(1) >= 4)
    top = rows[0]
    for y in range(24):
        for x in np.flatnonzero(b[y]):
            a[y, x] = shade(b, y, x, RED[1:])
    # antennas, eyes, and the flames under him
    for y in range(top + 1):
        for x in np.flatnonzero(b[y]):
            if not (y and b[y, max(x - 1, 0)] or b[y, min(x + 1, 15)]):
                a[y, x] = STEEL[1]
                if not y or not b[y - 1, x]:
                    a[y, x] = SPARK[2]
    face = [(y, x) for y in range(top, top + 6) for x in range(5, 11) if not b[y, x] and not outside(b)[y, x]]
    for y, x in face:
        a[y, x] = SPARK[3]
    for y in range(12, 24):
        for x in np.flatnonzero(b[y]):
            near = b[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2].sum()
            if near <= 2 and y > 17:
                a[y, x] = SPARK[1 + (x + y) % 3]
    return a


def atom(b):
    a = base(b)
    for y in range(10):
        for x in range(16):
            if 5 <= x <= 10 and 2 <= y <= 7 and (b[y, x] or not outside(b)[y, x]):
                d = ((x - 6.5) ** 2 + (y - 3.2) ** 2) ** 0.5
                a[y, x] = ATOM[max(0, 4 - int(d * 1.05))] if b[y, x] else INK[0]
            elif b[y, x]:
                a[y, x] = SPARK[3] if (x + y) % 2 else SPARK[2]
    return a


def pac(b, n):
    a = np.full(b.shape, T)
    ys, xs = np.nonzero(b)
    cx, cy, r = (xs.min() + xs.max()) / 2, (ys.min() + ys.max()) / 2, (xs.max() - xs.min() + 1) / 2
    empty = outside(b)
    for y in range(16):
        for x in range(16):
            if b[y, x]:
                d = (((x - cx + r * .35) ** 2 + (y - cy + r * .4) ** 2) ** 0.5) / r
                a[y, x] = PAC + 1 + max(0, 4 - int(d * 3.4)) if n > 2 else PAC + 4
            elif not empty[y, x]:
                a[y, x] = PAC + 7                       # its eyes and mouth
    return a


def hole(b):
    a = np.full(b.shape, T)
    h = b.shape[0]
    for y, x in zip(*np.nonzero(b)):
        up = y == 0 or not b[y - 1, x]
        down = y == h - 1 or not b[y + 1, x]
        side = not b[y, max(x - 1, 0)] or not b[y, min(x + 1, 15)] or x in (0, 15)
        a[y, x] = HOLE[3] if down else HOLE[2] if side else HOLE[1] if up else HOLE[0]
    if b.sum() <= 4:
        a[b == 1] = HOLE[0]
    return a


def blast(b, n):
    a = np.full(b.shape, T)
    for y, x in zip(*np.nonzero(b)):
        heat = (x * 7 + y * 5) % 3
        a[y, x] = [SPARK[3], SPARK[2], SUIT[3]][heat] if n == 1 else [SPARK[2], SPARK[1], GOLD[3]][heat] if n == 2 else [SPARK[1], SPARK[0], RED[1]][heat]
    return a


def own():
    """Sprites that the original does not have, 16x16 each: the shot in two sizes, the beam, the
    laser near and far, and a shadow."""
    out = []
    for r in (2.6, 1.7):
        a = np.full((16, 16), T)
        ball(a, 7.5, 7.5, r + 1.4, r + 1.4, BOLT[:2])
        ball(a, 7.5, 7.5, r, r, BOLT[2:])
        out.append(a)
    a = np.full((16, 16), T)
    for x, k in ((0, 0), (2, 1), (4, 2), (6, 3), (7, 3), (8, 3), (9, 3), (11, 2), (13, 1), (15, 0)):
        a[:, x] = BEAM[k]
    for y in range(0, 16, 4):
        a[y, 2:14] = np.where(a[y, 2:14] == T, BEAM[1], np.minimum(a[y, 2:14] + 1, BEAM[3]))
        a[y + 2, 5:11] = BEAM[3]
    out.append(a)
    for rows in ([3], [1, 3, 1], [1, 2, 3, 3, 2, 1]):
        a = np.full((16, 16), T)
        top = 8 - (len(rows) + 1) // 2
        for k, c in enumerate(rows):
            a[top + k] = LASER[c]
        out.append(a)
    a = np.full((16, 16), T)
    ball(a, 7.5, 7.5, 8, 3, INK[:1])
    out.append(a)
    return out


def paint():
    pics = {}
    for name, b in original().items():
        n = int(name[-1])
        pics[name] = (dan(b, n) if name.startswith('dan') else run(b) if name.startswith('run') else ron(b) if name.startswith('ron')
                      else atom(b) if name.startswith('atom') else pac(b, n) if name.startswith('pac')
                      else hole(b) if name.startswith('hole') else blast(b, n))
    return pics


def main():
    pics = paint()
    out = TOP / 'art' / 'cast'
    out.mkdir(parents=True, exist_ok=True)
    for name, a in pics.items():
        im = Image.fromarray(a.astype(np.uint8), 'P')
        im.putpalette(p.pil())
        im.save(out / f'{name}.png')
    (TOP / 'gfx' / 'palettes').mkdir(exist_ok=True)
    # the sheet: on the grey of the discs and on the dark
    o = original()
    sheet = np.full((230, 330), INK[1])
    x, y, tall = 2, 2, 0
    for a in [*pics.values(), *own()]:
        if x + 18 > 330:
            x, y, tall = 2, y + tall + 2, 0
        sheet[y:y + a.shape[0], x:x + 16] = np.where(a == T, sheet[y:y + a.shape[0], x:x + 16], a)
        x += 18
        tall = max(tall, a.shape[0])
    show(sheet, p, 'cast.png', 4)


if __name__ == '__main__':
    main()
