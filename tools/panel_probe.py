#!/usr/bin/env python3
"""Probe the panel->main link: boot, send one '<cmd><value>\\r' message, list the main->panel messages that are new.
   usage: tools/panel_probe.py IMAGE CMDS VALUES   e.g. tools/panel_probe.py img.bin 'SU0123' '0123'"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
def msgs(out, t0):
    s = set()
    for l in out.splitlines():
        if 'SCI0>' in l and float(l[1:l.index(']')]) >= t0: s.add(l.split('>', 1)[1].split('|')[0].strip())
    return s
def run(script):
    return subprocess.run(['nice', '-n', '5', eng, sys.argv[1]], input=script, capture_output=True, text=True, timeout=120).stdout
base = msgs(run('run 1.0\ntrace sci 1\nrun 1.5\n'), 1.0)
def probe(cv):
    c, v = cv
    h = '%02x %02x 0d' % (ord(c), ord(v))
    o = run('run 1.0\ntrace sci 1\ntxh 0 %s\nrun 0.15\ntxh 0 %02x 30 0d\nrun 1.35\n' % (h, ord(c)))
    new = sorted(msgs(o, 1.0) - base)
    return c, v, new
jobs = [(c, v) for c in sys.argv[2] for v in sys.argv[3]]
from collections import Counter
with ThreadPoolExecutor(4) as ex: res = list(ex.map(probe, jobs))
seen = Counter(m for _, _, new in res for m in new)
for c, v, new in res:
    new = [m for m in new if seen[m] <= max(2, len(res) // 4)]
    if new: print(c + v, ' | '.join(bytes.fromhex(m.replace(' ', '')).decode('latin1').replace('\r', '\\r') for m in new)[:300])
