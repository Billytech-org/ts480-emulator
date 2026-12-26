#!/usr/bin/env python3
"""Pack the emulator page into one HTML file that works offline: dist/ts480-emulator.html   (run `make -C engine wasm` first)"""
import base64, pathlib, hashlib
R = pathlib.Path(__file__).resolve().parent; r = lambda f: (R / 'web' / f).read_text()
h = r('index.html')
w = r('worker.js').replace("'/*WASM*/'", "'" + base64.b64encode((R / 'engine/engine.wasm').read_bytes()).decode() + "'")
for k, v in dict(FIRMWARE=r('firmware.js'), THEMES=r('themes.js'), LAYOUT=r('layout.js'), FACE=r('face.js'), WORKER=w).items():
    assert '</script' not in v.lower(), k; assert h.count(f'/*{k}*/') == 1; h = h.replace(f'/*{k}*/', v)
(R / 'dist').mkdir(exist_ok=True); o = R / 'dist/ts480-emulator.html'; o.write_text(h); print(o.name, len(h) // 1024, 'KB', hashlib.sha256(h.encode()).hexdigest()[:16])
