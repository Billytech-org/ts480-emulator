#!/usr/bin/env python3
"""Boot test: each main-CPU image given (from the user's own updaters, never in this repo) must, with a blank EEPROM,
   load the DSP over the HPI (entry written to 007F) and send the panel its first frequency.
   usage: tests/boot_test.py IMAGE.bin [...]    (make an image with: node/python importer, or the TS_480 extract tool)"""
import os, subprocess, sys
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine')
subprocess.run(['make', '-s', '-C', eng], check=True)
bad = 0
for img in sys.argv[1:]:
    out = subprocess.run([os.path.join(eng, 'ts480emu'), img], input='trace sci 1\nrun 1.5\next\n', capture_output=True, text=True, timeout=120).stdout
    freq = next((l.split('|')[1][1:].rstrip('.') for l in out.splitlines() if 'SCI0> 3b' in l), None)
    boot = 'boots 1 entry 2000' in out
    ok = freq == '1400000' and boot
    bad += not ok
    print(('PASS' if ok else 'FAIL'), os.path.basename(img), 'first frequency', freq, 'DSP boot', boot)
sys.exit(1 if bad or not sys.argv[1:] else 0)
