#!/usr/bin/env python3
"""CAT command table: which commands read, which take a parameter to read, which accept a set.
   usage: tools/cat_table.py IMAGE [-hx]   (about 2 minutes; prints one line per command, then a markdown table on stderr with -md)

   1. read sweep 'XX;' for AA..ZZ (as cat_sweep.py)
   2. for every 'XX;' that answered '?;': 'XX0;' and 'XX1;' (reads that need a first parameter, e.g. AG0, SM0)
   3. for every answering read, in a fresh emulator: send the answer back as a set (identity), then a set with the last digit changed,
      then read again: 'rw' = the changed value reads back, 'set-ok' = its own answer is accepted as a set (no '?;') but the changed value
      does not read back, 'no-set' = its own answer sent back gives '?;'."""
import os, string, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
args = [a for a in sys.argv[1:] if a != '-md']
SKIP_SET = {'TX', 'RX', 'SR', 'PS', 'TY', 'ID'}     # keying, reset, power off; TY/ID are read-only on every Kenwood list
def run(script, t=300):
    return subprocess.run(['nice', '-n', '5', eng] + args, input=script, capture_output=True, text=True, timeout=t).stdout
def answers(cmds, pre='run 1.2\ntrace sci 2\n', gap=0.06):
    o = run(pre + ''.join(f'echo @{i}\ntx 1 {c}\nrun {gap}\n' for i, c in enumerate(cmds)))
    a = {}; cur = None
    for l in o.splitlines():
        if l.startswith('@'): cur = int(l[1:])
        elif 'SCI1>' in l and cur is not None: a[cur] = a.get(cur, '') + l.split('|')[1]
    return [a.get(i, '') for i in range(len(cmds))]
two = [a + b for a in string.ascii_uppercase for b in string.ascii_uppercase]
r1 = dict(zip(two, answers([c + ';' for c in two])))
reads = {c: v for c, v in r1.items() if v.replace('?;', '')}
q = [c for c, v in r1.items() if v == '?;' and c not in ('SR',)]
p = [c + d + ';' for c in q for d in '01']
r2 = dict(zip(p, answers(p)))
preads = {}
for k, v in r2.items():                  # keep 'XX0' and 'XX1' only when they answer differently (e.g. SU0/SU1); AG1 answers like AG0
    if v.replace('?;', '') and v.startswith(k[:2]) and v not in preads.values(): preads[k[:-1]] = v
def bump(v):
    body = v[:-1]
    for i in range(len(body) - 1, 1, -1):
        if body[i].isdigit():
            return body[:i] + ('1' if body[i] == '0' else '0') + body[i + 1:] + ';'
    return None
def settest(item):
    key, val = item                       # key 'AG' or 'AG0' (read command without ';'), val = its answer
    if key[:2] in SKIP_SET: return key, val, 'not tried', ''
    b = bump(val)
    seq = [val, key + ';'] + ([b, key + ';'] if b else [])
    a = answers(seq)
    ident = a[0]; after = a[3] if b else ''
    if b and after.split(';')[0] + ';' == b: kind = 'rw'         # the changed value reads back
    elif ident == '?;': kind = 'no-set'                           # its own answer sent back is refused
    else: kind = 'set-ok'                                         # accepted, the changed value did not read back (range, mode, or ignored)
    return key, val, kind, f'[{ident or "-"}] {b or ""} [{a[2] if b else ""}] -> {after}'
items = sorted(list(reads.items()) + list(preads.items()))
with ThreadPoolExecutor(4) as ex:
    res = list(ex.map(settest, items))
silent = [c for c in two if r1[c] == '']
for k, v, kind, note in res: print(f'{k:4s} {kind:9s} {v:40s} {note}')
print('silent (set-only, no answer):', ' '.join(silent))
print(f'{len(reads)} plain reads, {len(preads)} reads with a first parameter, {sum(r[2] == "rw" for r in res)} rw, '
      f'{sum(r[2] == "set-ok" for r in res)} set-ok, {sum(r[2] == "no-set" for r in res)} no-set, {len(silent)} silent', file=sys.stderr)
