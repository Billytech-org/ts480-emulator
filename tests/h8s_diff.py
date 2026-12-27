#!/usr/bin/env python3
"""Differential test of our H8S core (engine/h8s.c) against the GNU simulator (GDB's sim, GPL; only run, not shipped): the same instruction vectors run in both,
the results (ER0, ER1, CCR after each instruction) must match. Needs GNU binutils for h8300-elf (as, objcopy) and h8300-run, named by the environment:
  H8300_AS, H8300_OBJCOPY, H8300_RUN   (skipped with a note when they are missing)
usage: tests/h8s_diff.py [SEED] [VECTORS_PER_OP] [mem|br|TEXT]"""
import os, random, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
AS, OC, RUN = (os.environ.get(k, '') for k in ('H8300_AS', 'H8300_OBJCOPY', 'H8300_RUN'))
if not (AS and OC and RUN and all(os.path.exists(p) for p in (AS, OC, RUN))):
    print('SKIP h8s_diff: set H8300_AS, H8300_OBJCOPY, H8300_RUN to GNU binutils/sim for h8300-elf'); sys.exit(0)
here = os.path.dirname(os.path.abspath(__file__)); seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1; per = int(sys.argv[2]) if len(sys.argv) > 2 else 2
rnd = random.Random(seed); LOAD, RES, REC, DATA = 0x100, 0xC000, 20, 0xBF00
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
MEM = ['mov.b @er1,r0l', 'mov.w @er1,r0', 'mov.l @er1,er0', 'mov.b r0l,@er1', 'mov.w r0,@er1', 'mov.l er0,@er1', 'mov.b @er1+,r0l', 'mov.w @er1+,r0',
       'mov.l @er1+,er0', 'P4 mov.b r0l,@-er1', 'P4 mov.w r0,@-er1', 'P4 mov.l er0,@-er1', 'mov.b @(3:16,er1),r0l', 'mov.w @(6:16,er1),r0', 'P4 mov.l @(-4:16,er1),er0',
       'mov.l er0,@(4:32,er1)', 'mov.b @0xbf01:32,r0l', 'mov.w r0,@0xbf02:32', 'bset #3,@er1', 'bclr #7,@er1', 'bnot #0,@er1', 'btst #6,@er1', 'bld #2,@er1', 'bst #5,@er1',
       'bist #4,@er1', 'band #1,@er1', 'bior #7,@er1', 'bset r0l,@er1', 'bclr r0l,@er1', 'btst r0l,@er1', 'tas @er1', 'S stm.l er0-er1,@-sp', 'S ldm.l @sp+,er0-er1',
       'S push.w r0', 'S pop.l er0', 'S stm.l er0-er3,@-sp', 'S ldm.l @sp+,er0-er3']
# branches as raw words (no linker here: the assembler would leave local displacements unresolved): Bcc d:8 = 4c dd, Bcc d:16 = 58 c0 dddd, BSR d:8 = 55 dd
BR = [f'.word 0x4{c:x}02\n\tmov.b #0x55,r0l' for c in range(16)] + [f'.word 0x58{c:x}0,0x0002\n\tmov.b #0x55,r0l' for c in range(16)]
BR += ['S .word 0x5502,0x4004\n\tmov.b #0x55,r0l\n\trts']   # BSR +2 (to the MOV), BRA +4 (past the RTS)
MEM += [x for x in BR if x.startswith('S ')]
# forms the firmware executes (TS_480 tools/coverage.py, V1.07) that were not here yet: logic ops with immediates, bit ops on an absolute address,
# EXR moves, JSR/JMP through a register. The register forms take their target from BSR .+0 (the pushed return address) plus ADDS.
B += ['and.b #IMM8,r0l', 'or.b #IMM8,r0l', 'xor.b #IMM8,r0l']
W += ['and.w #IMM16,r0', 'or.w #IMM16,r0', 'xor.w #IMM16,r0']
BIT += ['ldc r1l,exr\n\tstc exr,r0l\n\tand.b #0x87,r0l', 'ldc #IMM8,exr\n\tstc exr,r0l\n\tand.b #0x87,r0l']   # EXR bits 6-3 reserved: the sim reads 0, ours keeps them; no CPU manual here, so only T and I2-0 are compared
MEM += ['bset #3,@0xbf00:32', 'bclr #5,@0xbf01:32', 'bnot #6,@0xbf02:32', 'bld #2,@0xbf03:32', 'bst #6,@0xbf00:32', 'btst #1,@0xbf01:32', 'bild #7,@0xbf02:32', 'bist #0,@0xbf03:32',
        'S .word 0x5500,0x0100,0x6d72,0x0b92,0x0b92,0x0b92,0x0b92,0x5d20,0x4004\n\tmov.b #0x55,r0l\n\trts',            # JSR @ER2 to a subroutine, BRA over it
        'S .word 0x5500,0x0100,0x6d72,0x0b92,0x0b92,0x0b92,0x0b92,0x5920,0xf8aa\n\tmov.b #0x55,r0l']                       # JMP @ER2 over a MOV
MEM += ['mov.b r1l,@0x10:8\n\tbset #3,@0x10:8\n\tbnot #0,@0x10:8\n\tbld #7,@0x10:8\n\tmov.b @0x10:8,r0l', 'mov.b r1l,@0x11:8\n\tbclr #6,@0x11:8\n\tbtst #1,@0x11:8\n\tbst #2,@0x11:8\n\tmov.b @0x11:8,r0l',
        'mov.w r1,@0xbf10:16\n\tmov.w @0xbf10:16,r0']     # @aa:8 (H'FFFFxx, the I/O page) and @aa:16 (sign-extended): the firmware's SYSCR/port forms
MEM += ['S jsr @1f:24\n\t.word 0x4004\n1:\tmov.b #0x55,r0l\n\trts', 'S jmp @1f:24\n\tmov.b #0xaa,r0l\n1:\tmov.b #0x55,r0l']   # JSR/JMP @aa:24 (relocations resolved below: no linker here)
# RTE (interrupt control mode 2, the firmware writes SYSCR = 0x25 at 0x126F2): not here; the GNU sim hangs on RTE with a mode-0 or a mode-2 frame of ours.
OPS = B + W + L + SH + BIT + MEM + [x for x in BR if not x.startswith('S ')]
if len(sys.argv) > 3 and sys.argv[3] == 'mem': OPS = MEM + [x for x in BR if not x.startswith('S ')]         # third argument 'mem': memory forms only
if len(sys.argv) > 3 and sys.argv[3] == 'br': OPS = BR
elif len(sys.argv) > 3 and sys.argv[3] != 'mem': OPS = [o for o in OPS if sys.argv[3] in o]   # any other third argument: forms containing it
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
    pre = [f'\tmov.l #0x{b:08x},er1', f'\tmov.l er1,@0x{DATA:x}:32', '\tnot.l er1', f'\tmov.l er1,@0x{DATA + 4:x}:32']
    o = op
    if op in MEM or op.split(' ', 1)[0] in ('P4', 'S'):
        if op.startswith('S '): o = op[2:]; pre += [f'\tmov.l #0x{DATA + 8:x},er7' if 'stm' in o or 'push' in o else f'\tmov.l #0x{DATA:x},er7', '\tmov.l #0x11111111,er2', '\tmov.l #0x22222222,er3']
        elif op.startswith('P4 '): o = op[3:]; pre += [f'\tmov.l #0x{DATA + 4:x},er1']
        else: pre += [f'\tmov.l #0x{DATA:x},er1']
    else: pre += [f'\tmov.l #0x{b:08x},er1']
    src += pre + [f'\tmov.l #0x{a:08x},er0', f'\tldc #0x{c:02x},ccr', f'\t{o}', '\tstc ccr,r2l',
            f'\tmov.l er0,@0x{r:x}:32', f'\tmov.l er1,@0x{r + 4:x}:32', f'\tmov.b r2l,@0x{r + 8:x}:32',
            f'\tmov.l @0x{DATA:x}:32,er0', f'\tmov.l er0,@0x{r + 12:x}:32', f'\tmov.l @0x{DATA + 4:x}:32,er0', f'\tmov.l er0,@0x{r + 16:x}:32']
src += ['\tsub.l er0,er0', '\tmov.l #0x12345678,er6', f'\tmov.b @(0x{RES:x}:32,er6),r0h', '\tmov.w #0xdead,r1', '\tmov.w #0xbeef,r2', '\tsleep']
tmp = tempfile.mkdtemp(prefix='h8sdiff')
open(os.path.join(tmp, 't.s'), 'w').write('\n'.join(src) + '\n')
subprocess.run([AS, '-o', os.path.join(tmp, 't.o'), os.path.join(tmp, 't.s')], check=True)
subprocess.run([OC, '-O', 'binary', '-j', '.text', os.path.join(tmp, 't.o'), os.path.join(tmp, 't.bin')], check=True)
code = bytearray(open(os.path.join(tmp, 't.bin'), 'rb').read())
# resolve the 24-bit absolute relocations (JSR/JMP @aa:24 to a local label) ourselves: target = LOAD + symbol + addend, into the low 3 bytes of the field
RE = AS.replace('-as', '-readelf')
if os.path.exists(RE):
    for l in subprocess.run([RE, '-rW', os.path.join(tmp, 't.o')], capture_output=True, text=True).stdout.splitlines():
        f = l.split()
        if len(f) >= 5 and f[2] == 'R_H8_DIR24R8':
            off, v = int(f[0], 16), LOAD + int(f[3], 16) + (int(f[-1], 16) if f[-2] == '+' else 0)
            code[off:off + 3] = v.to_bytes(3, 'big')
code = bytes(code); open(os.path.join(tmp, 't.bin'), 'wb').write(code); kpos = code.index(b'\x12\x34\x56\x78'); assert LOAD + len(code) < DATA - 16 and RES + REC * len(vecs) <= 0x10000, 'too many vectors'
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
OFFS = [list(range(9)) + (list(range(12, 20)) if v[3] in MEM else []) for v in vecs]
idx = [i * REC + j for i in range(len(vecs)) for j in OFFS[i]]
with ThreadPoolExecutor(4) as ex: got = dict(zip(idx, ex.map(sim, idx)))
# known gaps of the GNU sim (each checked by hand against the H8S/2600 programming manual): it does not update H; its INC/DEC V acts like a carry
# (0xFFFF+1 sets V, 0x8000-1 clears it: the manual says the opposite); SHAL #2 ignores the overflow out of the bit below the sign; DAA/DAS do not follow
# the manual's table. Those differences are counted, not failed.
def known(op, a, o, g):
    if 'daa' in op or 'das' in op: return 'DAA/DAS'   # the sim's DAA/DAS do not follow the manual's table (e.g. 0x17+0x08=0x1F, DAA -> sim 0x1F, table 0x25)
    if o[:8] != g[:8] or o[9:] != g[9:]: return ''
    x = (o[8] ^ g[8]) & ~0x20
    if not x: return 'H'
    if x == 0x02 and op.startswith(('dec', 'inc')): return 'V inc/dec'   # sim: V like a carry (0xFFFF+1 sets it, 0x8000-1 clears it)
    if x == 0x02 and op.startswith('shal') and '#2' in op: return 'V shal #2'
    return ''
bad = 0; kn = {}
for i, (a, b, c, op) in enumerate(vecs):
    o = bytes(ours[i * REC + j] for j in OFFS[i]); g = bytes(got[i * REC + j] & 0xff for j in OFFS[i])
    if o != g:
        k = known(op, a, o, g)
        if k: kn[k] = kn.get(k, 0) + 1; continue
        bad += 1
        print('DIFF %-30s er0=%08x er1=%08x ccr=%02x  ours %s ccr %02x %s  sim %s ccr %02x %s' % (op.replace('\n\t', '; '), a, b, c, o[:8].hex(), o[8], o[9:].hex(), g[:8].hex(), g[8], g[9:].hex()))
print(f'{"PASS" if not bad else "FAIL"} h8s_diff: {len(vecs)} vectors ({len(OPS)} instruction forms, seed {seed}), {bad} differ; sim gaps (not failed): {kn}')
shutil.rmtree(tmp, ignore_errors=True)
sys.exit(1 if bad else 0)
