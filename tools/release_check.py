#!/usr/bin/env python3
"""Run before publishing. Exit 0 = nothing found.   tools/release_check.py
Looks at every file that would ship (and dist/) for firmware, private paths and addresses, and, if TS480_ROMS points at your own images,
for any 16-byte run that also occurs in them (also inside the base64 engine). Private words, one per line, can be listed in $RELEASE_CHECK_PRIVATE."""
import base64,os,pathlib,re,sys
R=pathlib.Path(__file__).resolve().parent.parent; bad=[]; SKIP={'local','firmware','.git','__pycache__'}; BUILD={'engine/ts480emu'}
files=[p for p in R.rglob('*') if p.is_file() and not SKIP&set(p.relative_to(R).parts) and str(p.relative_to(R)) not in BUILD and not str(p.relative_to(R)).startswith('windows/build/')]   # the installer packs dist/, which is checked
TEXT=[(r'(?<![\d.])(10|192\.168|172\.(1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}(\.\d{1,3})?(?![\d.])','private address'),('/work'+r'space\b','host path'),('/ho'+'me/[a-z]','home path'),(r'[\w.+-]+@[\w-]+\.(com|net|org)','e-mail address'),('KENWOOD'+r'\\0','firmware label')]
pf=os.environ.get('RELEASE_CHECK_PRIVATE'); TEXT+=[(re.escape(w),'private word') for w in (pathlib.Path(pf).read_text().split('\n') if pf else []) if w.strip()]
N=16; sh=set(); roms=list(pathlib.Path(os.environ.get('TS480_ROMS','/nonexistent')).glob('ts480_*.bin'))
for f in roms:
    b=f.read_bytes(); sh.update(b[i:i+N] for i in range(0,len(b)-N) if len(set(b[i:i+N]))>7)
for p in files:
    b=p.read_bytes(); n=str(p.relative_to(R)); parts=[b]
    if p.suffix.lower() in {'.bin','.exe','.zip','.cab','.hdr','.pdf','.dat','.hex'}: bad.append((n,'firmware-like file'))
    if len(b)>1<<20: bad.append((n,'larger than 1 MB'))
    t=b.decode('latin1')
    for rx,w in TEXT:
        if m:=re.search(rx,t,re.I if w=='private word' else 0): bad.append((n,f'{w}: {m[0][:40]}'))
    for m in re.finditer(rb'[A-Za-z0-9+/]{4000,}={0,2}',b): parts.append(base64.b64decode(m[0]+b'='*(-len(m[0])%4)))
    for q in parts:
        for i in range(len(q)-N):
            if q[i:i+N] in sh: bad.append((n,f'16 bytes also in a firmware image, at {i:#x}: {q[i:i+N].hex()}')); break
if not roms: bad.append(('TS480_ROMS','not set or empty: nothing was compared with real firmware'))
for n,w in bad: print('FOUND',n,'-',w)
print(len(files),'files checked against',len(roms),'firmware images:',f'{len(bad)} findings' if bad else 'clean'); sys.exit(bool(bad))
