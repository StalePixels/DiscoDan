#!/usr/bin/env python3
"""The rules in the NEX come from another compiler than those of test/rules. This plays the
demo from a seed in both, and compares score, lives, energy, seed and the rest of game_t.

usage: test/next/same.py [--debug] SEED [SECONDS]"""
import ctypes as C
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'spectrum'), os.path.join(HERE, '..', 'rules')]
import run
from original import TAPE, OFFSET, LENGTH, TOP, library
from pathlib import Path

args = [a for a in sys.argv[1:] if a[0] != '-']
seed, seconds = int(args[0]), int(args[1]) if len(args) > 1 else 200
build = 'debug' if '--debug' in sys.argv else 'release'
SIZE = 17
START = '1 until print_basic 1\n2 until light 8\n10 press _\n12 release\n13 until light 0\n14 until print_from 0x2D\n15 until light 8\n'

h = library('host.so', [Path(HERE).parent / 'rules' / 'host.c'])
(C.c_ubyte * LENGTH).in_dll(h, 'orig_bytes')[:] = list(TAPE.read_bytes()[OFFSET:OFFSET + LENGTH])
game = (C.c_ubyte * SIZE).in_dll(h, 'game')
clock = C.c_longlong.in_dll(h, 'host_time')
states, times = [], []


def look(*_):
    s = bytes(game)
    if not states or states[-1] != s:
        states.append(s)
        times.append(clock.value)


step = C.CFUNCTYPE(None)(look)
C.c_void_p.in_dll(h, 'host_spend').value = C.cast(step, C.c_void_p).value
C.c_void_p.in_dll(h, 'host_pass').value = C.cast(step, C.c_void_p).value
h.rules_new()
game[0], game[7] = 3, seed
h.rules_play()

steps = TOP / 'build' / 'test' / f'same{seed}.steps'
steps.write_text(START + f'18 poke game 7 {seed:02x}\n20 press 6\n26 release\n27 until playing 1\n28 log game {SIZE}\n{(seconds - 14) * 50} end\n')
seen, when = [], []
for l in run.run(steps, seconds, build).splitlines():
    f = l.split()
    if f[0] == 'L':
        s = bytes.fromhex(f[3])
        if not seen or seen[-1] != s:
            seen.append(s)
            when.append(int(f[1]))
at = 0
for n, s in enumerate(seen):
    k = at
    while k < len(states) and states[k] != s:
        k += 1
    if k == len(states):
        if at + 1 >= len(states):
            break                       # the game is over, and the menu is back
        print(f'seed {seed}: DIFFERENT at tick {when[n]}, state {n}: {s.hex(" ")} after {states[at].hex(" ")}')
        sys.exit(1)
    at = k
    last = n
took, due = (when[last] - when[0]) / 50, (times[at] - times[0]) / 3500000
print(f'seed {seed}: equal, {last + 1} states of {at + 1}, score {seen[last][2:7].decode()}, {took:.1f} s, and {due:.1f} s by the rules')
sys.exit(last < 50)
