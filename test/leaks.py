#!/usr/bin/env python3
"""Looks for the original in what other people get: the NEX, and each file that git would
take. The player's file is in original/. usage: test/leaks.py [NEX]

It takes all items of tools/map/map.json, in runs of 12 bytes, and of 20 letters for a text. Bytes with little in them, such as rows of zeros, prove nothing and
are left out."""
import json
import os
import subprocess
import sys

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUN, TEXT = 12, 20


def main():
    path = os.path.join(TOP, 'original', 'Disco Dan (Sinclair).tzx')
    with open(path, 'rb') as f:
        data = f.read()
    with open(os.path.join(TOP, 'tools', 'map', 'map.json')) as f:
        items = json.load(f)
    runs = {RUN: {}, TEXT: {}}
    for it in items:
        # A tone is the ROM's beeper, which the libraries of z88dk have too.
        if it['kind'] in ('container', 'state') or it['id'] == 'code_sound/tone':
            continue
        p = it['pieces'][0]
        d = data[p['offset']:p['offset'] + p['length']]
        size = TEXT if it['kind'] in ('text', 'basic') else RUN
        for k in range(len(d) - size + 1):
            r = d[k:k + size]
            if len(set(r)) >= 6:
                runs[size].setdefault(r, it['id'])
    nex = sys.argv[1] if len(sys.argv) > 1 else os.path.join(TOP, 'build', 'release', 'DiscoDan.nex')
    files = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard'], cwd=TOP, capture_output=True, text=True, check=True).stdout.splitlines()
    files = [os.path.join(TOP, f) for f in files if os.path.isfile(os.path.join(TOP, f))]
    if os.path.exists(nex):
        files.append(nex)
    else:
        print('no NEX')
    found = 0
    for name in files:
        with open(name, 'rb') as f:
            d = f.read()
        hits = {}
        for size, those in runs.items():
            for k in range(len(d) - size + 1):
                i = those.get(d[k:k + size])
                if i:
                    hits.setdefault(i, k)
        for i, k in hits.items():
            print(f'{os.path.relpath(name, TOP)} at {k}: {i}')
        found += len(hits)
    print(f'{len(files)} files, {sum(map(len, runs.values()))} runs of the original: {found} found')
    sys.exit(bool(found))


if __name__ == '__main__':
    main()
