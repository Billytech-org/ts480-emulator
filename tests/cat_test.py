#!/usr/bin/env python3
"""CAT test on SCI1 (9600 baud, the PC port), both models.  usage: tests/cat_test.py IMAGE.bin [...]"""
import os, subprocess, sys
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine')
subprocess.run(['make', '-s', '-C', eng], check=True)
CASES = [('SAT', [], 'ID;', 'ID020;'), ('SAT', [], 'PC;', 'PC100;'), ('SAT', [], 'FA;', 'FA00014000000;'), ('SAT', [], 'AC111;AC;', 'AC010;'),
         ('HX', ['-hx'], 'ID;', 'ID020;'), ('HX', ['-hx'], 'PC;', 'PC200;'), ('HX', ['-hx'], 'AC111;', '?;'),
         ('SAT', [], 'FA00007050000;FA;', 'FA00007050000;')]
bad = 0
for img in sys.argv[1:]:
    for model, opt, cmd, want in CASES:
        o = subprocess.run([os.path.join(eng, 'ts480emu'), img] + opt, input=f'run 1.2\ntrace sci 2\ntx 1 {cmd}\nrun 0.5\n', capture_output=True, text=True, timeout=120).stdout
        got = ''.join(l.split('|')[1] for l in o.splitlines() if 'SCI1>' in l)
        ok = got == want; bad += not ok
        print('PASS' if ok else 'FAIL', os.path.basename(img), model, cmd, '->', got)
sys.exit(1 if bad or not sys.argv[1:] else 0)
