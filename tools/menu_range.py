#!/usr/bin/env python3
"""Menu value ranges by CAT EX (set every value of the answer's width, read back).  usage: tools/menu_range.py IMAGE.bin [-hx] [first last]
Prints per menu: default, width, the accepted values (as ranges) and whether a refused set answered '?;'."""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
args = [a for a in sys.argv[1:] if not a.startswith('-')]; opt = [a for a in sys.argv[1:] if a.startswith('-')]
img = args[0]; lo, hi = (int(args[1]), int(args[2])) if len(args) > 2 else (0, 60)

def cat(script):
    o = subprocess.run(['nice', '-n', '5', eng, img] + opt, input='alive 1\nrun 2.5\ntrace sci 2\n' + script, capture_output=True, text=True, timeout=600).stdout
    return ''.join(l.split('|')[1] for l in o.splitlines() if 'SCI1>' in l)

def ranges(v):
    out, s = [], None
    for i, x in enumerate(v):
        if s is None: s = x
        if i + 1 == len(v) or v[i + 1] != x + 1: out.append(f'{s}' if s == x else f'{s}-{x}'); s = None
    return ','.join(out)

def menu(n):
    d = cat(f'tx 1 EX{n:03d}0000;\nrun .15\n')
    if not d.startswith('EX'): return n, d, 0, [], ''
    val = d[9:-1]; w = len(val)
    sc = ''.join(f'tx 1 EX{n:03d}0000{v:0{w}d};\nrun .08\ntx 1 EX{n:03d}0000;\nrun .08\n' for v in range(10 ** w))
    r = cat(sc).split(';')
    ok, q = [], 0
    rs = [x for x in r if x]
    for x in rs:
        if x == '?': q += 1
    reads = [x for x in rs if x.startswith('EX')]
    for v, x in zip(range(10 ** w), reads):
        if x[9:] == f'{v:0{w}d}': ok.append(v)
    return n, val, w, ok, f'{q} refused with ?;' if q else ''

with ThreadPoolExecutor(4) as ex:
    for n, val, w, ok, note in ex.map(menu, range(lo, hi + 1)):
        print(f'menu {n:02d} default {val} width {w} accepted {ranges(ok)} {note}', flush=True)
