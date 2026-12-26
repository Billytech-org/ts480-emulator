#!/usr/bin/env python3
"""For each panel key command: press+release (short) and press+held+release (long); print the display fields that changed.
   usage: tools/key_sweep.py IMAGE [CMDS]"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
def disp(script):
    o = subprocess.run(['nice', '-n', '5', eng, sys.argv[1]], input='run 1.0\n' + script + 'run 0.6\ndisplay\n', capture_output=True, text=True, timeout=120).stdout
    return dict(l[6:].split(':', 1) for l in o.splitlines() if l.startswith('field '))
base = disp('')
cmds = sys.argv[2] if len(sys.argv) > 2 else ''.join(chr(i) for i in range(48, 92) if chr(i) not in 'SU')
def one(c):
    r = []
    for kind, sc in (('short', f'key {c} 1\nrun 0.1\nkey {c} 0\n'), ('long', f'key {c} 1\nrun 0.1\nkey {c} 3\nrun 0.1\nkey {c} 0\n')):
        d = disp(sc); ch = {k: d.get(k) for k in set(d) | set(base) if d.get(k) != base.get(k)}
        r.append(f'{kind}: ' + ' '.join(f'{k}={base.get(k)!s}->{v!s}' for k, v in sorted(ch.items())))
    return c, r
with ThreadPoolExecutor(4) as ex:
    for c, r in ex.map(one, cmds): print(c, ' || '.join(r))
