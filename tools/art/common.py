"""The colours, and what the painters share. A colour is three levels from 0 to 7. A picture
is a numpy array of indexes, [y, x]. All shapes have hard edges, and shades are steps of a ramp."""
import struct
from pathlib import Path

import numpy as np

TOP = Path(__file__).resolve().parent.parent.parent
TRANSPARENT = 227
W, H = 320, 256


class Colours:
    """A palette of 256, filled from index 0 up. A ramp goes from dark to light."""

    def __init__(self, first=0, limit=192):
        self.rgb = [(0, 0, 0)] * 256
        self.next, self.limit = first, limit
        self.names = {}

    def put(self, index, colours):
        for k, c in enumerate(colours):
            assert not (c[0] == 7 and c[1] == 0 and c[2] >= 6), 'this colour is transparent on Layer 2'
            self.rgb[index + k] = tuple(c)

    def ramp(self, name, *colours):
        at = self.next
        assert at + len(colours) <= self.limit, f'no room for {name}'
        self.put(at, colours)
        self.next += len(colours)
        r = self.names[name] = np.arange(at, at + len(colours))
        return r

    def bytes(self):
        """Two bytes for each colour: RRRGGGBB, then the low bit of blue."""
        return b''.join(bytes([r << 5 | g << 2 | b >> 1, b & 1]) for r, g, b in self.rgb)

    def pil(self):
        return [v * 255 // 7 for c in self.rgb for v in c]


# --- indexes 192 to 255 are the same in every scene ---------------------------------------
# Letters: 8 hues of 4 shades, from the top rows of a letter to its last.
HUES = [
    [(7, 7, 7), (6, 7, 7), (5, 6, 7), (4, 4, 6)],       # 0 white
    [(7, 7, 4), (7, 7, 0), (7, 5, 0), (6, 4, 0)],       # 1 yellow
    [(5, 7, 7), (2, 7, 7), (0, 6, 7), (0, 4, 6)],       # 2 cyan
    [(7, 5, 7), (7, 3, 7), (6, 1, 6), (5, 0, 5)],       # 3 magenta
    [(5, 7, 5), (2, 7, 2), (0, 6, 1), (0, 4, 1)],       # 4 green
    [(7, 5, 4), (7, 3, 2), (6, 1, 1), (5, 0, 0)],       # 5 red
    [(4, 6, 7), (2, 4, 7), (1, 2, 7), (1, 1, 5)],       # 6 blue
    [(3, 3, 4), (3, 3, 4), (2, 2, 4), (2, 2, 3)],       # 7 grey
]
TEXT = 192
SHADOW, NIGHT, DUSK = 224, 225, 226
TURNING = 228                                           # 6 hues that change places
METAL = 252
TURN_ORDER = [5, 3, 4, 2, 1, 0]                         # the original's colours 2 to 7


def common(p):
    for n, h in enumerate(HUES):
        p.put(TEXT + 4 * n, h)
    p.put(SHADOW, [(0, 0, 0), (0, 0, 1), (0, 0, 2)])
    p.put(TRANSPARENT, [(7, 0, 5)])
    for n, h in enumerate(TURN_ORDER):
        p.put(TURNING + 4 * n, HUES[h])
    p.put(METAL, [(1, 1, 2), (2, 2, 4), (4, 4, 5), (7, 7, 7)])
    return p


# --- shapes ---------------------------------------------------------------------------------
YY, XX = np.mgrid[0:H, 0:W].astype(float)


def step(light, ramp):
    """The shade of a ramp for light from 0 to 1."""
    n = len(ramp)
    return np.asarray(ramp)[np.clip((light * n).astype(int), 0, n - 1)]


LIGHT = np.array([-0.5, -0.65, 0.57])


def grid(a):
    return np.mgrid[0:a.shape[0], 0:a.shape[1]].astype(float)


def ball(a, cx, cy, rx, ry, ramp, light=LIGHT, edge=None):
    yy, xx = grid(a)
    dx, dy = (xx - cx) / rx, (yy - cy) / ry
    d = dx * dx + dy * dy
    m = d <= 1
    nz = np.sqrt(np.clip(1 - d, 0, 1))
    l = dx * light[0] + dy * light[1] + nz * light[2]
    a[m] = step(np.clip(l * 0.55 + 0.45, 0, 0.999), ramp)[m]
    if edge is not None:
        outline(a, m, edge)
    return m


def limb(a, p, q, r1, r2, ramp, light=LIGHT, edge=None):
    """A round limb from p to q."""
    yy, xx = grid(a)
    (x1, y1), (x2, y2) = p, q
    vx, vy = x2 - x1, y2 - y1
    n = vx * vx + vy * vy or 1
    t = np.clip(((xx - x1) * vx + (yy - y1) * vy) / n, 0, 1)
    r = r1 + (r2 - r1) * t
    dx, dy = (xx - x1 - t * vx) / r, (yy - y1 - t * vy) / r
    d = dx * dx + dy * dy
    m = d <= 1
    nz = np.sqrt(np.clip(1 - d, 0, 1))
    l = dx * light[0] + dy * light[1] + nz * light[2]
    a[m] = step(np.clip(l * 0.55 + 0.45, 0, 0.999), ramp)[m]
    if edge is not None:
        outline(a, m, edge)
    return m


def outline(a, m, index):
    """One pixel around a shape."""
    o = np.zeros_like(m)
    o[1:] |= m[:-1]
    o[:-1] |= m[1:]
    o[:, 1:] |= m[:, :-1]
    o[:, :-1] |= m[:, 1:]
    a[o & ~m] = index


def inside(shape, points):
    """The pixels of a polygon."""
    yy, xx = np.mgrid[0:shape[0], 0:shape[1]].astype(float)
    m = np.zeros(shape, bool)
    j = len(points) - 1
    for i in range(len(points)):
        (xi, yi), (xj, yj) = points[i], points[j]
        if yi != yj:
            m ^= ((yi > yy) != (yj > yy)) & (xx < (xj - xi) * (yy - yi) / (yj - yi) + xi)
        j = i
    return m


def poly(a, points, index):
    m = inside(a.shape, points)
    a[m] = index[m] if isinstance(index, np.ndarray) and index.shape == a.shape else index
    return m


def rect(a, x, y, w, h, index):
    a[max(y, 0):y + h, max(x, 0):x + w] = index


def plate(a, x, y, w, h, ramp, face=None):
    """A metal plate with light on its top and left edges."""
    rect(a, x, y, w, h, ramp[len(ramp) // 2] if face is None else face)
    a[y, x:x + w] = ramp[-1]
    a[y:y + h, x] = ramp[-1]
    a[y + h - 1, x:x + w] = ramp[0]
    a[y:y + h, x + w - 1] = ramp[0]


def line(a, x1, y1, x2, y2, index):
    n = int(max(abs(x2 - x1), abs(y2 - y1))) or 1
    for k in range(n + 1):
        x, y = round(x1 + (x2 - x1) * k / n), round(y1 + (y2 - y1) * k / n)
        if 0 <= y < a.shape[0] and 0 <= x < a.shape[1]:
            a[y, x] = index


def show(a, colours, name, scale=3):
    from PIL import Image
    im = Image.fromarray(a.astype(np.uint8), 'P')
    im.putpalette(colours.pil())
    out = TOP / 'build' / 'art'
    out.mkdir(parents=True, exist_ok=True)
    im.convert('RGB').resize((a.shape[1] * scale, a.shape[0] * scale), 0).save(out / name)


# --- packing ----------------------------------------------------------------------------------
def pack(a):
    """A picture by columns. A byte n: with bit 7 a run of n - 125 pixels, else n + 1 pixels as
    they are. No run goes on into the next column."""
    out = bytearray()
    for x in range(a.shape[1]):
        col = bytes(a[:, x].astype(np.uint8))
        k, plain = 0, bytearray()

        def flush():
            while plain:
                part = plain[:128]
                out.append(len(part) - 1)
                out.extend(part)
                del plain[:128]
        while k < len(col):
            n = 1
            while k + n < len(col) and col[k + n] == col[k] and n < 130:
                n += 1
            if n >= 3:
                flush()
                out.append(n + 125)
                out.append(col[k])
            else:
                plain.extend(col[k:k + n])
            k += n
        flush()
    return bytes(out)
