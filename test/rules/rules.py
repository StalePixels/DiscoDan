#!/usr/bin/env python3
"""Plays the rules and the original side by side, with the same keys, and compares the
state at each pass of the original's loops.

usage: test/rules/rules.py [-t] MODE:SEED ...     MODE is keys, kempston, cursor or demo
Keys come at random from SEED, and so do the scenes: early and late levels. From seed 100
on, the game starts in the reactor. -t writes the time that
each part of a pass takes in both."""
import ctypes as C, random, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'spectrum'))
from original import *

MODES = ['keys', 'kempston', 'cursor', 'demo']
U8, U16 = C.c_uint8, C.c_uint16


def struct(name, fields):
    return type(name, (C.Structure,), {'_fields_': fields})


Disc = struct('Disc', [(n, U8) for n in ('state', 'timer', 'count')])
Atom = struct('Atom', [(n, U8) for n in ('x', 'y', 'disc', 'frame', 'wait', 'dir')])
Hole = struct('Hole', [(n, U8) for n in ('stage', 'col', 'y', 'way')])

GAME = '''mode BD0E lives C97F score C9B7*5 seed CB31 disc_time C97D robot_odds BD75 pac_odds DB17
holes D824 atoms C932 energy CA37'''
REACTOR_ = '''atom_turn C931 done C97C breath C97B dead C980 over - x CCA8 y CCA9 dir CE59
disc_at CFA7 jump CF79 jump_path CF7A! jump_note CE5A shown - shot C247 shot_disc C248 shot_x C245 shot_y C246 shot_x0 C243
shot_y0 C244 shot_way C241! shot_note CE21 robot_disc BFA9 robot_frame BFAB robot_x BFAD robot_y BFAE robot_note BFAA
robot_gone BFAC robot_stay BFAF robot_beat BFB0 robot_down BFB1 robot_up BFB2 robot_hit BFB5 beam CC0B beam_top -
beam_end - beam_note - beam_beat - blast - plan_turn C408 plan_left C40A plan_robot C40B'''
TUNNEL_ = '''demo_steps D86A demo_way D869 col D5C9 y D5CA leg D5CB jump D36D exit D2F6 step D5CC pass D5CD length D2F4! steps - busy - hole D88E#
holes_out D72A hole_turn D940 laser D983 pac DB14 pac_col DB15 pac_y DB16 pac_ink DBE6 dead D984 energy DE25
fall - dark - edge -'''


def layout(name, text, first=()):
    words, fields, places = text.split(), list(first), []
    for f, a in zip(words[::2], words[1::2]):
        t = U16 if a[-1] == '!' else C.c_ubyte * 5 if '*' in a else Hole * 4 if '#' in a else U8
        fields.append((f, t))
        if a != '-':
            places.append((f, int(a[:4], 16), a[4:5]))
    return struct(name, fields), places


Game, GAME = layout('Game', GAME)
Reactor, REACTOR_ = layout('Reactor', REACTOR_, [('disc', Disc * 24), ('atom', Atom * 11)])
Tunnel, TUNNEL_ = layout('Tunnel', TUNNEL_)


def compare(o, s, places):
    bad = []
    for f, a, kind in places:
        v = getattr(s, f)
        if kind == '!':
            w = o.word(a)
        elif kind == '*':
            v, w = bytes(v), bytes(o.m[a:a + 5])
        elif kind == '#':
            v = [(h.stage, h.col, h.y, h.way) if h.stage else 0 for h in v]
            w = [tuple(o.m[a + 4 * k:a + 4 * k + 4]) if o.m[a + 4 * k] else 0 for k in range(4)]
        else:
            w = o.m[a]
        if v != w:
            bad.append(f'{f} {v} not {w}')
    return bad


def play(mode, seed, timing=False):
    rnd = random.Random(seed)
    o = Original()
    h = library('host.so', [Path(__file__).resolve().parent / 'host.c'])
    (C.c_ubyte * 16100).in_dll(h, 'orig_bytes')[:] = list(o.block)
    game, reactor, tunnel = Game.in_dll(h, 'game'), Reactor.in_dll(h, 'reactor'), Tunnel.in_dll(h, 'tunnel')
    playing, clock = U8.in_dll(h, 'playing'), C.c_longlong.in_dll(h, 'host_time')
    key, fire, joy = (U8.in_dll(h, 'host_' + n) for n in ('key', 'fire', 'joy'))
    o.to_menu()
    o.m[0xC72C] = {'keys': 0, 'kempston': 1, 'cursor': 2, 'demo': 0}[mode]
    o.m[0xBD0E] = MODES.index(mode)
    o.press('6' if mode == 'demo' else '0')
    ok = o.run(200, 0xC55F)
    o.press()
    if not ok or not o.run(200, START):
        sys.exit('the original does not start')
    h.rules_new()
    game.mode = MODES.index(mode)
    if o.m[0xBD0E] != game.mode:
        o.m[0xBD0E] = game.mode
    scene = seed % 4
    atoms = [0, 2, 4, 3][scene]
    o.m[0xC932] = game.atoms = atoms
    o.m[0xC97D] = game.disc_time = [60, 40, 10, 20][scene]
    o.m[0xBD75] = game.robot_odds = [250, 40, 100, 20][scene]
    o.m[0xDB17] = game.pac_odds = [50, 20, 10, 10][scene]
    o.m[0xD824] = game.holes = [0, 2, 4, 3][scene]
    o.m[0xCB31] = game.seed = seed * 37 & 255
    o.m[0xCB32] = 0
    n = {'passes': 0, 'since': 0}
    problems, times = [], {}
    last = [None]

    def on_pass():
        if problems:
            return
        now = playing.value
        want = TUNNEL if now == 1 else REACTOR
        if n['passes'] == 0 or last[0] is not None:
            if not o.run(20000, want):
                problems.append(f'the original does not come to {want:04X}, it is at {o.r.rig_pc():04X}')
                return
        bad = compare(o, game, [g for g in GAME if now == 2 or g[0] != 'energy'])
        if now == 1:
            bad += compare(o, tunnel, TUNNEL_)
        else:
            bad += compare(o, reactor, REACTOR_)
            for k in range(1, 24):
                d, a = reactor.disc[k], 0xEDD1 + 5 * k
                if (d.state, d.timer, d.count) != tuple(o.m[a:a + 3]):
                    bad.append(f'disc {k} {(d.state, d.timer, d.count)} not {tuple(o.m[a:a + 3])}')
            for k in range(1, game.atoms + 1):
                t, a = reactor.atom[k], 0xC939 + 6 * k
                mine = (t.x, t.y, t.disc, t.frame, t.wait, t.dir)
                if mine[:5] != (o.m[a], o.m[a + 1], o.m[a + 2], o.m[a + 3], o.m[a + 4]) or t.wait > 0xF8 and t.dir != o.m[a + 5]:
                    bad.append(f'atom {k} {mine} not {tuple(o.m[a:a + 6])}')
        # These have no meaning at this moment, and the original leaves other values in them.
        idle = []
        if not reactor.shot: idle += ['shot_disc', 'shot_x', 'shot_y', 'shot_x0', 'shot_y0', 'shot_way', 'shot_note']
        if not reactor.jump: idle += ['jump_path', 'jump_note']
        if not reactor.robot_frame: idle += ['robot_']
        if not tunnel.pac: idle += ['pac_col', 'pac_y', 'pac_ink']
        if game.mode != 3: idle += ['demo_', 'plan_']
        bad = [b for b in bad if not any(b.startswith(i) for i in idle)]
        t = (o.r.rig_time(), clock.value)
        if last[0]:
            q = times.setdefault((now, last[0][2]), [0, 0, 0])
            q[0] += 1
            q[1] += t[0] - last[0][0]
            q[2] += t[1] - last[0][1]
        last[0] = (*t, now)
        n['passes'] += 1
        if bad:
            problems.append(f'pass {n["passes"]}, {MODES[game.mode]}, {"tunnel" if now == 1 else "reactor"}: ' + '; '.join(bad[:8]))
            game.lives = 1
            return
        # the keys of the next pass
        if n['since'] <= 0:
            n['since'] = rnd.choice([1, 2, 3, 5, 8])
            o.press()
            key.value = fire.value = joy.value = o.kempston.value = 0
            what = rnd.choice(['left', 'right', 'jump', 'fire', '', 'fire' if now == 2 else 'jump'])
            if what and mode in ('keys', 'cursor'):
                k = dict(zip(('left', 'right', 'jump', 'fire'), 'QWP ' if mode == 'keys' else '5870'))[what]
                o.press(k)
                key.value = ord(k)
                fire.value = k == ' '
            elif what and mode == 'kempston':
                joy.value = o.kempston.value = {'left': 2, 'right': 1, 'jump': 8, 'fire': 16}[what]
        n['since'] -= 1

    back = C.CFUNCTYPE(None)(on_pass)
    C.c_void_p.in_dll(h, 'host_pass').value = C.cast(back, C.c_void_p).value
    levels, end = 0, 0
    skip = seed >= 100
    if skip:
        o.r.rig_go(0xBC05, o.r.rig_sp())
        o.m[0x5C8D] = 0x46
        o.m[0xC97F] = game.lives = 9
    while not problems and n['passes'] < 6000 and levels < 5:
        if not skip:
            end = h.rules_tunnel()
            if end or problems:
                break
        skip = False
        end = h.rules_reactor()
        if end or problems:
            break
        levels += 1
    if not problems and end == 2:       # both are at the end of the game
        if not o.run(4000, 0xBD0F):
            problems.append('the original does not end the game')
        problems += compare(o, game, [g for g in GAME if g[0] in ('score', 'lives', 'seed')])
    o.image().resize((768, 576), 0).save(BUILD / f'{mode}{seed}.png')
    print(f'{mode}:{seed}: {"DIFFERENT " + problems[0] if problems else "equal"}, {n["passes"]} passes, {levels} levels, score {bytes(game.score).decode()}, end {end}')
    if timing:
        for k, (c, a, b) in sorted(times.items()):
            print(f'  {["", "tunnel", "reactor"][k[1]]} to {["", "tunnel", "reactor"][k[0]]}: {c} passes, original {a / c:.0f} T, here {b / c:.0f} T, {100 * b / a - 100:+.1f}%')
    return not problems


if __name__ == '__main__':
    args = sys.argv[1:]
    timing = '-t' in args
    ok = [play(a.split(':')[0], int(a.split(':')[1]), timing) for a in args if a != '-t']
    sys.exit(not all(ok))
