#!/usr/bin/env python3
"""Decodes every item of map.json from the player's file in original/, and writes pictures,
texts and the notes of the tune to build/map/. It stops at an item that is outside the file,
at two items with the same byte, and at a table that leads to nothing. Then it lists the
bytes that are in no item.

usage: tools/map/check.py"""
import json
import sys
from pathlib import Path

from PIL import Image

TOP = Path(__file__).resolve().parent.parent.parent
OUT = TOP / 'build' / 'map'
TAPE = next((TOP / 'original').glob('*.tzx')).read_bytes()
CODE, FIRST = 3455, 0xBB80


def at(address, n=1):
    return TAPE[CODE + address - FIRST:CODE + address - FIRST + n]


def stop(text):
    sys.exit(f'check.py: {text}')


def picture(d, w, h):
    im = Image.new('L', (w * 8, h))
    im.putdata([255 if d[y * w + x // 8] >> (7 - x % 8) & 1 else 0 for y in range(h) for x in range(w * 8)])
    return im


def text(d):
    """The letters, with the codes of PRINT as they are."""
    s, k = '', 0
    while k < len(d):
        c = d[k]
        if c == 0x16:
            s += f'\n{d[k + 1]},{d[k + 2]}: '
            k += 2
        elif 0x10 <= c <= 0x14:
            s += f'<{c:02X} {d[k + 1]}>'
            k += 1
        else:
            s += chr(c) if 32 <= c < 127 else f'<{c:02X}>'
        k += 1
    return s


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    items = json.loads((Path(__file__).parent / 'map.json').read_text())
    ids = {i['id']: i for i in items}
    owner, texts, pictures = [None] * len(TAPE), [], []
    for i in items:
        d = b''
        for p in i['pieces']:
            o, n = p['offset'], p['length']
            if o + n > len(TAPE):
                stop(f'{i["id"]} is outside the file')
            d += TAPE[o:o + n]
            for k in range(o, o + n):
                if owner[k] and i['id'] not in (owner[k], ids[owner[k]].get('shares')):
                    stop(f'{i["id"]} and {owner[k]} have the same byte at {k}')
                owner[k] = i['id']
        if 'address' in i and i['pieces'][0]['offset'] != CODE + int(i['address'], 0) - FIRST:
            stop(f'{i["id"]} has another place than its address')
        if i['kind'] in ('bitmap', 'font'):
            w, h = i['width_bytes'], i['height'] * i.get('count', 1)
            if len(d) != w * h:
                stop(f'{i["id"]} has {len(d)} bytes, not {w * h}')
            pictures.append((i['id'], picture(d, w, h)))
            pictures[-1][1].save(OUT / (i['id'].replace('/', '-') + '.png'))
        elif i['kind'] == 'text':
            texts.append(f'== {i["id"]}\n{text(d)}\n')
    # the tables
    places = {(at(0xEDD6 + 5 * n + 3)[0], at(0xEDD6 + 5 * n + 4)[0]): n + 1 for n in range(23)}
    ways = [(-3, -4), (3, -4), (6, 0), (3, 4), (-3, 4), (-6, 0)]
    for (x, y), n in places.items():
        for w, (dx, dy) in enumerate(ways):
            to = at(0xEB10 + 6 * n + w)[0]
            if to != places.get((x + dx, y + dy), 0):
                stop(f'disc {n}: its neighbour {w + 1} is {to}')
    for w, (dx, dy) in enumerate(ways):
        way = sum(int.from_bytes(at(0xEFC9 + 24 * w + 2 * k, 2), 'little') for k in range(12)) & 0xFFFF
        if way != (dy * 8 * 256 + dx * 8) & 0xFFFF:
            stop(f'the jump {w + 1} ends at another place')
    notes, a = [], 0xF8F7
    while True:
        low, high, n, m = at(a, 4)
        if not n + m:
            break
        turns = n + 256 * m
        notes.append(' '.join(f'{3500000 / 238 / v:6.1f} Hz' if v else '  rest   ' for v in (low, high)) + f' {turns * 119 / 3500:6.0f} ms')
        a += 4
    tune = ids['tune/notes']['pieces'][0]
    if a + 4 != FIRST + tune['offset'] + tune['length'] - CODE:
        stop(f'the tune ends at {a:04X}')
    (OUT / 'texts.txt').write_text('\n'.join(texts))
    (OUT / 'tune.txt').write_text('\n'.join(notes) + '\n')
    sheet, x, y = Image.new('RGB', (1000, 1100), (60, 40, 90)), 4, 4
    for name, im in pictures:
        im = im.resize((im.width * 4, im.height * 4), 0) if im.height < 200 else im
        if x + im.width > 996:
            x, y = 4, y + 132
        sheet.paste(im, (x, y))
        x += im.width + 6
    sheet.save(OUT / 'pictures.png')
    k = 0
    free = 0
    while k < len(TAPE):
        if owner[k] is None:
            e = k
            while e < len(TAPE) and owner[e] is None:
                e += 1
            print(f'in no item: {k}:{e - k}')
            free += e - k
            k = e
        k += 1
    print(f'{len(items)} items, {len(pictures)} pictures, {len(texts)} texts, {len(notes)} notes, {free} bytes in no item')


if __name__ == '__main__':
    main()
