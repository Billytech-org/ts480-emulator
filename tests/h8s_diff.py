#!/usr/bin/env python3
"""Differential test of our H8S core (engine/h8s.c) against the GNU simulator (GDB's sim, GPL; only run, not shipped): the same instruction vectors run in both,
the results (ER0, ER1, CCR after each instruction) must match. Needs GNU binutils for h8300-elf (as, objcopy) and h8300-run, named by the environment:
  H8300_AS, H8300_OBJCOPY, H8300_RUN   (skipped with a note when they are missing)
usage: tests/h8s_diff.py [SEED] [VECTORS_PER_OP]"""
import os, random, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
AS, OC, RUN = (os.environ.get(k, '') for k in ('H8300_AS', 'H8300_OBJCOPY', 'H8300_RUN'))
if not (AS and OC and RUN and all(os.path.exists(p) for p in (AS, OC, RUN))):
    print('SKIP h8s_diff: set H8300_AS, H8300_OBJCOPY, H8300_RUN to GNU binutils/sim for h8300-elf'); sys.exit(0)
here = os.path.dirname(os.path.abspath(__file__)); seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1; per = int(sys.argv[2]) if len(sys.argv) > 2 else 2
rnd = random.Random(seed); LOAD, RES, REC = 0x100, 0x8000, 12
B = ['add.b r1l,r0l', 'addx r1l,r0l', 'sub.b r1l,r0l', 'subx r1l,r0l', 'cmp.b r1l,r0l', 'and.b r1l,r0l', 'or.b r1l,r0l', 'xor.b r1l,r0l', 'neg.b r0l', 'not.b r0l',
     'inc.b r0l', 'dec.b r0l', 'BCDADD', 'BCDSUB', 'add.b #IMM8,r0l', 'cmp.b #IMM8,r0l', 'addx #IMM8,r0l', 'subx #IMM8,r0l', 'mulxu.b r1l,r0', 'mulxs.b r1l,r0', 'DIVU8', 'DIVS8']
W = ['add.w r1,r0', 'sub.w r1,r0', 'cmp.w r1,r0', 'and.w r1,r0', 'or.w r1,r0', 'xor.w r1,r0', 'neg.w r0', 'not.w r0', 'inc.w #1,r0', 'inc.w #2,r0', 'dec.w #1,r0',
     'dec.w #2,r0', 'add.w #IMM16,r0', 'cmp.w #IMM16,r0', 'sub.w #IMM16,r0', 'mulxu.w r1,er0', 'mulxs.w r1,er0', 'DIVU16', 'DIVS16', 'exts.w r0', 'extu.w r0']
L = ['add.l er1,er0', 'sub.l er1,er0', 'cmp.l er1,er0', 'and.l er1,er0', 'or.l er1,er0', 'xor.l er1,er0', 'neg.l er0', 'not.l er0', 'inc.l #1,er0', 'inc.l #2,er0',
     'dec.l #1,er0', 'dec.l #2,er0', 'adds #1,er0', 'adds #2,er0', 'adds #4,er0', 'subs #1,er0', 'subs #2,er0', 'subs #4,er0', 'add.l #IMM32,er0', 'cmp.l #IMM32,er0',
     'sub.l #IMM32,er0', 'exts.l er0', 'extu.l er0', 'and.l #IMM32,er0', 'or.l #IMM32,er0', 'xor.l #IMM32,er0']
SH = [f'{o}.{s} {n}{r}' for o in ('shll', 'shlr', 'shal', 'shar', 'rotl', 'rotr', 'rotxl', 'rotxr') for s, r in (('b', 'r0l'), ('w', 'r0'), ('l', 'er0')) for n in ('', '#2,')]
BIT = [f'{o} #{n},r0l' for o in ('bld', 'bild', 'bst', 'bist', 'band', 'biand', 'bor', 'bior', 'bxor', 'bixor', 'bset', 'bclr', 'bnot', 'btst') for n in (0, 5)]
BIT += ['bset r1l,r0l', 'bclr r1l,r0l', 'bnot r1l,r0l', 'btst r1l,r0l', 'andc #IMM8,ccr', 'orc #IMM8,ccr', 'xorc #IMM8,ccr', 'mov.b r1l,r0l', 'mov.w r1,r0', 'mov.l er1,er0']
OPS = B + W + L + SH + BIT
EDGE = [0, 1, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x7fffffff, 0x80000000, 0xffffffff, 0x99, 0x09, 0x90]
def val(): return rnd.choice(EDGE) if rnd.random() < .4 else rnd.getrandbits(32)
def s8(x): return x - 256 if x & 0x80 else x
def s16(x): return x - 65536 if x & 0x8000 else x
def s32(x): return x - (1 << 32) if x & 0x80000000 else x
def vector(op):
    a, b, c = val(), val(), rnd.getrandbits(8) | 0x80          # keep the interrupt mask set
    if op.startswith('DIV'):
        w = 8 if op.endswith('8') else 16; m = (1 << w) - 1
        while True:
            a, b = val(), val(); d = b & m
            if d == 0: continue
            if op.startswith('DIVU'): n = a & ((1 << 2 * w) - 1)
            else: n = (s16 if w == 8 else s32)(a & ((1 << 2 * w) - 1)); d = (s8 if w == 8 else s16)(d)
            q = abs(n) // abs(d) * (1 if (n < 0) == (d < 0) else -1)
            if (op.startswith('DIVU') and q <= m) or (not op.startswith('DIVU') and -(1 << (w - 1)) <= q < (1 << (w - 1))): break
        op = {'DIVU8': 'divxu.b r1l,r0', 'DIVS8': 'divxs.b r1l,r0', 'DIVU16': 'divxu.w r1,er0', 'DIVS16': 'divxs.w r1,er0'}[op]
    if op in ('BCDADD', 'BCDSUB'):   # DAA/DAS only on what a BCD add/subtract leaves (other inputs are undefined in the manual)
        bcd = lambda: rnd.randrange(10) << 4 | rnd.randrange(10)
        a = rnd.getrandbits(24) << 8 | bcd(); b = rnd.getrandbits(24) << 8 | bcd()
        op = 'add.b r1l,r0l\n\tdaa r0l' if op == 'BCDADD' else 'sub.b r1l,r0l\n\tdas r0l'
    op = op.replace('IMM8', '0x%02x' % (b & 0xff)).replace('IMM16', '0x%04x' % (b & 0xffff)).replace('IMM32', '0x%08x' % b)
    return a, b, c, op
vecs = [vector(op) for op in OPS for _ in range(per)]
src = ['\t.h8300s', '\t.text']
for i, (a, b, c, op) in enumerate(vecs):
    r = RES + REC * i
    src += [f'\tmov.l #0x{a:08x},er0', f'\tmov.l #0x{b:08x},er1', f'\tldc #0x{c:02x},ccr', f'\t{op}', '\tstc ccr,r2l',
            f'\tmov.l er0,@0x{r:x}:32', f'\tmov.l er1,@0x{r + 4:x}:32', f'\tmov.b r2l,@0x{r + 8:x}:32']
src += ['\tsub.l er0,er0', '\tmov.l #0x12345678,er6', f'\tmov.b @(0x{RES:x}:32,er6),r0h', '\tmov.w #0xdead,r1', '\tmov.w #0xbeef,r2', '\tsleep']
tmp = tempfile.mkdtemp(prefix='h8sdiff')
open(os.path.join(tmp, 't.s'), 'w').write('\n'.join(src) + '\n')
subprocess.run([AS, '-o', os.path.join(tmp, 't.o'), os.path.join(tmp, 't.s')], check=True)
subprocess.run([OC, '-O', 'binary', '-j', '.text', os.path.join(tmp, 't.o'), os.path.join(tmp, 't.bin')], check=True)
code = open(os.path.join(tmp, 't.bin'), 'rb').read(); kpos = code.index(b'\x12\x34\x56\x78'); assert LOAD + len(code) < RES
# ours
harn = os.path.join(tmp, 'h8s_diff'); subprocess.run(['cc', '-O1', '-o', harn, os.path.join(here, 'h8s_diff.c'), os.path.join(here, '..', 'engine', 'h8s.c')], check=True)
ours = bytes.fromhex(subprocess.run([harn, os.path.join(tmp, 't.bin'), str(LOAD), str(RES), str(REC * len(vecs))], capture_output=True, text=True, check=True).stdout.strip())
# GNU sim: one run per result byte (the exit status carries it)
def elf(code):
    shstr = b'\0.text\0.shstrtab\0'; oc = 0x100; os_ = oc + len(code); osh = (os_ + len(shstr) + 3) & ~3
    eh = struct.pack('>16sHHIIIIIHHHHHH', b'\x7fELF\x01\x02\x01' + b'\0' * 9, 2, 46, 1, LOAD, 52, osh, 0x00820000, 52, 32, 1, 40, 3, 2)
    ph = struct.pack('>IIIIIIII', 1, oc, LOAD, LOAD, len(code), len(code), 7, 2)
    sh = b'\0' * 40 + struct.pack('>10I', 1, 1, 6, LOAD, oc, len(code), 0, 0, 2, 0) + struct.pack('>10I', 7, 3, 0, 0, os_, len(shstr), 0, 0, 1, 0)
    d = eh + ph; d += b'\0' * (oc - len(d)) + code + shstr; d += b'\0' * (osh - len(d)) + sh; return d
def sim(k):
    p = os.path.join(tmp, f'k{k}.elf'); open(p, 'wb').write(elf(code[:kpos] + struct.pack('>I', k) + code[kpos + 4:]))
    r = subprocess.run([RUN, p], capture_output=True, timeout=30).returncode; os.remove(p); return r
idx = [i * REC + j for i in range(len(vecs)) for j in range(9)]
with ThreadPoolExecutor(4) as ex: got = dict(zip(idx, ex.map(sim, idx)))
# known gaps of the GNU sim (each checked by hand against the H8S/2600 programming manual): it does not update H; its INC/DEC V acts like a carry
# (0xFFFF+1 sets V, 0x8000-1 clears it: the manual says the opposite); SHAL #2 ignores the overflow out of the bit below the sign; DAA/DAS do not follow
# the manual's table. Those differences are counted, not failed.
def known(op, a, o, g):
    if 'daa' in op or 'das' in op: return 'DAA/DAS'   # the sim's DAA/DAS do not follow the manual's table (e.g. 0x17+0x08=0x1F, DAA -> sim 0x1F, table 0x25)
    if o[:8] != g[:8]: return ''
    x = (o[8] ^ g[8]) & ~0x20
    if not x: return 'H'
    if x == 0x02 and op.startswith(('dec', 'inc')): return 'V inc/dec'   # sim: V like a carry (0xFFFF+1 sets it, 0x8000-1 clears it)
    if x == 0x02 and op.startswith('shal') and '#2' in op: return 'V shal #2'
    return ''
bad = 0; kn = {}
for i, (a, b, c, op) in enumerate(vecs):
    o = ours[i * REC:i * REC + 9]; g = bytes(got[i * REC + j] & 0xff for j in range(9))
    if o != g:
        k = known(op, a, o, g)
        if k: kn[k] = kn.get(k, 0) + 1; continue
        bad += 1
        print('DIFF %-30s er0=%08x er1=%08x ccr=%02x  ours %s ccr %02x  sim %s ccr %02x' % (op.replace('\n\t', '; '), a, b, c, o[:8].hex(), o[8], g[:8].hex(), g[8]))
print(f'{"PASS" if not bad else "FAIL"} h8s_diff: {len(vecs)} vectors ({len(OPS)} instruction forms, seed {seed}), {bad} differ; sim gaps (not failed): {kn}')
sys.exit(1 if bad else 0)
