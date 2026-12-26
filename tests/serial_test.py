#!/usr/bin/env python3
"""CAT over Web Serial on the test page, with a stand-in serial port (no hardware): bytes written by a 'PC program' reach the radio's PC port and the answers come back.
   usage: tests/serial_test.py UPDATER      (run build.py first)"""
import sys, pathlib
from playwright.sync_api import sync_playwright
page_file = pathlib.Path(__file__).resolve().parent.parent / 'dist' / 'ts480-emulator.html'
MOCK = """(()=>{ window.SEROUT=''; const port={ open:async()=>{}, close:async()=>{},
  readable:new ReadableStream({start(c){ window.SERIN=t=>c.enqueue(new TextEncoder().encode(t)); }}),
  writable:new WritableStream({write(ch){ window.SEROUT+=new TextDecoder().decode(ch); }}) };
  Object.defineProperty(navigator,'serial',{configurable:true,value:{requestPort:async()=>port}}); })();"""
bad = 0
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/chromium', args=['--no-sandbox'])
    pg = b.new_page(); net = []
    pg.on('request', lambda r: net.append(r.url) if not r.url.startswith(('file:', 'blob:', 'data:')) else None)
    pg.add_init_script(MOCK); pg.goto(page_file.as_uri())
    pg.evaluate("()=>{ window.F={}; w.addEventListener('message',({data:d})=>{ if(d.t==='frame') F=d.fields; }); }")
    pg.set_input_files('#pick', sys.argv[1])
    pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1400000'", timeout=60000)
    pg.click('#ser'); pg.wait_for_function("()=>document.querySelector('#sers').textContent.startsWith('connected')", timeout=5000)
    pg.evaluate("()=>SERIN('ID;FA00007100000;FA;')")
    try: pg.wait_for_function("()=>SEROUT.includes('FA00007100000;')", timeout=15000)
    except Exception: pass
    out = pg.evaluate('SEROUT'); ok = out == 'ID020;FA00007100000;'
    bad += not ok; print('PASS' if ok else 'FAIL', 'CAT over the serial port', repr(out))
    pg.click('#ser'); pg.wait_for_timeout(300); ok = pg.inner_text('#ser') == 'CAT on a serial port'; bad += not ok; print('PASS' if ok else 'FAIL', 'serial port closed')
    ok = not net; bad += not ok; print('PASS' if ok else 'FAIL', 'no network', net)
    b.close()
sys.exit(bad)
