#!/usr/bin/env python3
"""Panel stand-in test: main dial and keys reach the firmware and change the display fields.
   usage: tests/panel_test.py IMAGE.bin [...]   (images from the user's own updaters, never in this repo)"""
import os, subprocess, sys
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine')
subprocess.run(['make', '-s', '-C', eng], check=True)
CASES = [('dial +100 pulses', 'dial 100\n', ';', '1400050'),
         ('dial -100 pulses', 'dial -100\n', ';', '1399950'),
         ("key 'P' (up) short", 'key P 1\nrun 0.1\nkey P 0\n', ';', '1806800'),
         ("key 'Q' (down) short", 'key Q 1\nrun 0.1\nkey Q 0\n', ';', '1010000'),
         ("key 'F' short: field 9 2->3", 'key F 1\nrun 0.1\nkey F 0\n', '9', '3')]
bad = 0
for img in sys.argv[1:]:
    for name, sc, field, want in CASES:
        o = subprocess.run([os.path.join(eng, 'ts480emu'), img], input='run 1.0\n' + sc + 'run 0.6\ndisplay\n', capture_output=True, text=True, timeout=120).stdout
        got = next((l.split(':', 1)[1] for l in o.splitlines() if l.startswith('field ' + field + ':')), None)
        ok = got == want; bad += not ok
        print('PASS' if ok else 'FAIL', os.path.basename(img), name, 'field', field, '=', got)
sys.exit(1 if bad or not sys.argv[1:] else 0)
