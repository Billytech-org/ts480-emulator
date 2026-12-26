#!/usr/bin/env python3
"""Name the panel display fields: send one CAT set command, print the main->panel fields that changed.
   usage: tools/cat_fields.py IMAGE [CMD ...]"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
def disp(cmd):
    o = subprocess.run(['nice', '-n', '5', eng, sys.argv[1]], input=f'run 1.0\ntrace sci 2\ntx 1 {cmd}\nrun 0.6\ndisplay\n', capture_output=True, text=True, timeout=120).stdout
    d = dict(l[6:].split(':', 1) for l in o.splitlines() if l.startswith('field '))
    d['CAT'] = ''.join(l.split('|')[1] for l in o.splitlines() if 'SCI1>' in l)
    return d
CMDS = sys.argv[2:] or ['MD1;', 'MD3;', 'MD4;', 'MD5;', 'MD6;', 'MD7;', 'MD9;', 'FR1;', 'FT1;', 'RT1;', 'RU00500;RT1;', 'XT1;', 'GT001;', 'GT002;', 'GT004;',
  'NB1;', 'NR1;', 'NR2;', 'PA1;', 'RA01;', 'LK1;', 'BC1;', 'NT1;', 'VX1;', 'PR1;', 'FS1;', 'TN01;CT1;', 'TO1;', 'MC001;', 'MC010;', 'SH05;', 'SL05;', 'SQ0100;', 'AG0100;', 'AG0000;', 'RG100;',
  'KS030;', 'BY;', 'SM0;', 'TX;', 'AN1;', 'FL1;', 'IS+1000;', 'SC1;', 'MG050;', 'PC050;', 'TS1;', 'QR1;', 'DA1;', 'AC111;']
base = disp('')
with ThreadPoolExecutor(4) as ex:
    for c, d in zip(CMDS, ex.map(disp, CMDS)):
        ch = {k: d.get(k) for k in set(d) | set(base) if k != 'CAT' and d.get(k) != base.get(k)}
        print(f'{c:14s} [{d["CAT"]}] ' + ' '.join(f'{k}:{base.get(k)!s}->{v!s}' for k, v in sorted(ch.items())))
