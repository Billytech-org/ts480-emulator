#!/usr/bin/env python3
"""Press a panel key (short, then long) and diff the answers of the CAT read commands: names the radio function a key letter changes.
   usage: tools/key_cat_diff.py IMAGE [LETTERS]"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
READS = 'AC AG AI AN BC CA CN CT DA FA FB FR FS FT FW GT IF IS KS LK MC MD MF MG ML NB NL NR PA PC PL PR RA RG RM SD SH SL SQ TN TO TS VD VG VX XI'.split()
def cat(script):
    q = ''.join(f'tx 1 {c};\nrun 0.06\n' for c in READS)
    o = subprocess.run(['nice', '-n', '5', eng, sys.argv[1], '-dsp'] if os.environ.get('DSP') else ['nice', '-n', '5', eng, sys.argv[1]], input='run 1.0\n' + script + 'run 0.5\ntrace sci 2\n' + q, capture_output=True, text=True, timeout=300).stdout
    ans = {}
    for l in o.splitlines():
        m = re.search(r'SCI1>.*\|(.*)\|', l)
        if m:
            a = m.group(1); k = a[:2]
            if k in READS: ans[k] = a
    return ans
base = cat('')
letters = sys.argv[2] if len(sys.argv) > 2 else '0134569=?@BEHKLMRTVWXYZ['
def one(c):
    out = []
    for kind, sc in (('short', f'key {c} 1\nrun 0.1\nkey {c} 0\n'), ('long', f'key {c} 1\nrun 0.1\nkey {c} 3\nrun 0.1\nkey {c} 0\n')):
        a = cat(sc); out.append(kind + ': ' + ' '.join(f'{base.get(k)}->{a.get(k)}' for k in READS if a.get(k) != base.get(k)))
    return c + '  ' + ' || '.join(out)
with ThreadPoolExecutor(6) as ex:
    for r in ex.map(one, letters): print(r)
