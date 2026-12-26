#!/usr/bin/env python3
"""Real-DSP boot test: with -dsp the firmware's own DSP program runs on our C54x core. It must reach its main loop, write its ready word
   (H'3310 at DSP H'0060) itself, and the main CPU must then send the panel 14.000.00.   usage: tests/dsp_boot_test.py IMAGE.bin [...]"""
import os, re, subprocess, sys
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine')
subprocess.run(['make', '-s', '-C', eng], check=True)
bad = 0
for img in sys.argv[1:]:
    out = subprocess.run([os.path.join(eng, 'ts480emu'), img, '-dsp'], input='trace sci 1\nrun 1.5\ndspstat\ndsp 1 60 1\n', capture_output=True, text=True, timeout=300).stdout
    freq = next((l.split('|')[1][1:].rstrip('.') for l in out.splitlines() if 'SCI0> 3b' in l), None)
    st = next((l for l in out.splitlines() if l.startswith('DSP pc=')), '')
    ready = 'DSP1 0060: 3310' in out; ok = freq == '1400000' and ready and 'halt=0' in st
    bad += not ok
    print('PASS' if ok else 'FAIL', os.path.basename(img), 'first frequency', freq, 'ready word', ready, st[:40])
sys.exit(1 if bad or not sys.argv[1:] else 0)
