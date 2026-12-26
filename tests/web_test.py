#!/usr/bin/env python3
"""Browser test of dist/ts480-emulator-test.html from file:// with the user's own updater: import, boot, keys, dial, CAT, save, no network.
   usage: tests/web_test.py UPDATER [...]      (run build.py first)"""
import os, sys, pathlib
from playwright.sync_api import sync_playwright
page_file = pathlib.Path(__file__).resolve().parent.parent / 'dist' / 'ts480-emulator.html'
bad = 0
def check(name, ok, info=''):
    global bad; bad += not ok; print('PASS' if ok else 'FAIL', name, info)
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/chromium', args=['--no-sandbox'])
    for up in sys.argv[1:]:
        pg = b.new_page(); net = []
        pg.on('request', lambda r: net.append(r.url) if not r.url.startswith(('file:', 'blob:', 'data:')) else None)
        pg.goto(page_file.as_uri())
        pg.evaluate("""()=>{ window.F={}; window.CAT=''; w.addEventListener('message',({data:d})=>{ if(d.t==='frame') window.F=d.fields; if(d.t==='cat') window.CAT+=String.fromCharCode(...d.bytes); if(d.t==='saved') window.SAVED=d.settings.length; if(d.t==='txaudio'){ let q=0; for(const v of d.pcm) q+=v*v; TXQ.n+=d.pcm.length; TXQ.ss+=q; } }); window.TXQ={n:0,ss:0}; }""")
        pg.set_input_files('#pick', up)
        fq = lambda: pg.evaluate("()=>String.fromCharCode(...(F[';']||[]))")
        pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1400000'", timeout=30000)
        check(os.path.basename(up) + ' boot', True, pg.inner_text('#note'))
        pg.dispatch_event('[data-k=UP]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('[data-k=UP]', 'pointerup')
        try: pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1806800'", timeout=10000); check('UP key', True)
        except Exception: check('UP key', False, fq())
        pg.evaluate("()=>w.postMessage({t:'encoder',steps:200})")
        try: pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1806900'", timeout=10000); check('dial +200', True)
        except Exception: check('dial +200', False, fq())
        pg.evaluate("()=>w.postMessage({t:'cat',bytes:[...'ID;PC;'].map(c=>c.charCodeAt(0))})"); pg.wait_for_timeout(1500)
        c = pg.evaluate('CAT'); check('CAT SAT', c == 'ID020;PC100;', c)
        # IF SHIFT ring (panel pot X) and the AT key (SAT tuner), read back over CAT
        pg.evaluate("()=>{ CAT=''; w.postMessage({t:'pot',k:'IFSHIFT',v:0}); }"); pg.wait_for_timeout(600)
        pg.evaluate("()=>w.postMessage({t:'cat',bytes:[...'IS;'].map(c=>c.charCodeAt(0))})"); pg.wait_for_timeout(1000)
        c = pg.evaluate('CAT'); check('IF SHIFT pot', c == 'IS-1100;', c)
        pg.evaluate("()=>{ CAT=''; w.postMessage({t:'sql',v:64}); setTimeout(()=>w.postMessage({t:'cat',bytes:[...'AG0;SQ0;'].map(c=>c.charCodeAt(0))}),400); }"); pg.wait_for_timeout(1500)
        c = pg.evaluate('CAT'); check('AF and SQL pots (CAT AG, SQ)', c == 'AG0128;SQ0064;', c)
        # squelch (no signal): SQL at max closes it (CAT BY 00, SQC = PE.7 low), SQL at 0 opens it (measured with the mic key lines idle)
        def by(v):
            pg.evaluate("v=>{ CAT=''; w.postMessage({t:'sql',v}); setTimeout(()=>w.postMessage({t:'cat',bytes:[...'BY;'].map(c=>c.charCodeAt(0))}),1200); }", v); pg.wait_for_timeout(2600); return pg.evaluate('CAT')
        b1 = by(255); pg.evaluate("()=>{ AUD.n=0; AUD.ss=0; }"); pg.wait_for_timeout(1500); r1 = pg.evaluate("()=>[AUD.n, Math.sqrt(AUD.ss/Math.max(1,AUD.n))]")
        b0 = by(0); pg.evaluate("()=>{ AUD.n=0; AUD.ss=0; }"); pg.wait_for_timeout(1500); r0 = pg.evaluate("()=>[AUD.n, Math.sqrt(AUD.ss/Math.max(1,AUD.n))]"); pg.evaluate("()=>w.postMessage({t:'sql',v:64})")
        check('squelch closes and opens (CAT BY), speaker muted while closed', b1 == 'BY00;' and b0 == 'BY10;' and r1[0] > 1000 and r1[1] == 0, '%s %s, rms closed %.1f (%d samples) open %.1f' % (b1, b0, r1[1], r1[0], r0[1]))
        pg.dispatch_event('#radio [data-k=AT]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=AT]', 'pointerup'); pg.wait_for_timeout(600)
        pg.evaluate("()=>{ CAT=''; w.postMessage({t:'cat',bytes:[...'AC;'].map(c=>c.charCodeAt(0))}); }"); pg.wait_for_timeout(1000)
        c = pg.evaluate('CAT'); check('AT key (SAT)', c == 'AC010;', c)
        pg.wait_for_function("()=>window.ST&&ST.ms>2500", timeout=60000)   # the firmware refuses TX for about 1.7 s of emulated time after power-on (measured, SAT and HX)
        pg.select_option('#mic', '1000'); pg.dispatch_event('#ptt', 'pointerdown'); pg.wait_for_timeout(300)
        try: pg.wait_for_function("()=>window.ST&&ST.tx", timeout=8000)
        except Exception: pass
        t1 = pg.evaluate("()=>!!(window.ST&&ST.tx)")
        # transmit audio (measured path): mic tone -> codec word 1 -> Kenwood's DSP program (MIC line high) -> modulation audio out
        pg.evaluate("()=>{ TXQ.n=0; TXQ.ss=0; }"); pg.wait_for_timeout(2500); tq = pg.evaluate("()=>[TXQ.n, Math.sqrt(TXQ.ss/Math.max(1,TXQ.n))]")
        check('transmit audio from the mic (SAT, USB)', tq[0] > 3000 and tq[1] > 1000, 'samples %d rms %.0f' % tuple(tq))
        pb = pg.evaluate("()=>document.querySelectorAll('#radio [id^=t480-b].on').length"); pm = pg.evaluate("()=>String.fromCharCode(...(F['=']||[]))")
        check('power meter in transmit (SSB follows the mic)', pb >= 8, 'bars %d field = %s' % (pb, pm))
        m2 = pg.evaluate("()=>{ const e=document.querySelector('#radio #t480-m2'); return e?e.textContent:'' }")
        check('ALC meter in transmit (MTR ALC, A/D switch state 2)', m2.startswith('ALC') and int(pm[2:4] or 0) >= 3, '%s field = %s' % (m2, pm))
        # SWR (MTR state 73, measured): the firmware's own SWR from forward/reflected A/D; antenna stand-in {t:'swr'} (ours) at 3.0
        pg.evaluate("()=>w.postMessage({t:'swr',v:3})"); pg.dispatch_event('#radio [data-k=MTR]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=MTR]', 'pointerup')
        try: pg.wait_for_function("()=>{ const e=document.querySelector('#radio #t480-m2'); return e&&e.textContent.startsWith('SWR') }", timeout=8000)
        except Exception: pass
        pg.wait_for_timeout(800); m3 = pg.evaluate("()=>{ const e=document.querySelector('#radio #t480-m2'); return e?e.textContent:'' }"); pm3 = pg.evaluate("()=>String.fromCharCode(...(F['=']||[]))")
        check('SWR meter (MTR SWR, antenna stand-in 3.0)', m3.startswith('SWR') and int(pm3[2:4] or 0) >= 5, '%s field = %s' % (m3, pm3))
        pg.evaluate("()=>w.postMessage({t:'swr',v:1})")
        pg.dispatch_event('#ptt', 'pointerup'); pg.select_option('#mic', '0')
        try: pg.wait_for_function("()=>window.ST&&!ST.tx", timeout=8000)
        except Exception: pass
        t0 = pg.evaluate("()=>!!(window.ST&&ST.tx)"); check('PTT keys the SAT (transmit flag)', t1 and not t0, 'held %s released %s' % (t1, t0))
        pg.check('[name=m][value=HX]'); pg.wait_for_timeout(500)
        pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1400000'", timeout=30000)
        pg.evaluate("()=>{ CAT=''; w.postMessage({t:'cat',bytes:[...'PC;'].map(c=>c.charCodeAt(0))}); }"); pg.wait_for_timeout(1500)
        c = pg.evaluate('CAT'); check('CAT HX', c == 'PC200;', c)
        pg.wait_for_function("()=>window.ST&&ST.ms>2500", timeout=60000)   # the firmware refuses TX for about 1.7 s of emulated time after power-on (measured, SAT and HX)
        pg.select_option('#mic', '1000'); pg.dispatch_event('#ptt', 'pointerdown')
        try: pg.wait_for_function("()=>window.ST&&ST.tx", timeout=8000)
        except Exception: pass
        h1 = pg.evaluate("()=>!!(window.ST&&ST.tx)"); pg.evaluate("()=>{ TXQ.n=0; TXQ.ss=0; }"); pg.wait_for_timeout(2000); tq = pg.evaluate("()=>[TXQ.n, Math.sqrt(TXQ.ss/Math.max(1,TXQ.n))]")
        pg.dispatch_event('#ptt', 'pointerup'); pg.select_option('#mic', '0')
        try: pg.wait_for_function("()=>window.ST&&!ST.tx", timeout=8000)
        except Exception: pass
        check('PTT keys the HX, transmit audio', h1 and tq[1] > 1000 and not pg.evaluate("()=>!!(window.ST&&ST.tx)"), 'held %s rms %.0f' % (h1, tq[1]))
        pg.click('#save'); pg.wait_for_timeout(800); check('save (IndexedDB)', pg.evaluate('window.SAVED') == 8192 and pg.evaluate('window.SAVEDDB') == 'HX')
        st = pg.inner_text('#stat'); check('speed shown', 'speed' in st, st)
        # receive audio through Kenwood's DSP program: silence without input, the practice tone comes out
        pg.evaluate("()=>{ AUD.n=0; AUD.ss=0; }"); pg.wait_for_timeout(2000); a0 = pg.evaluate("()=>[AUD.n, Math.sqrt(AUD.ss/Math.max(1,AUD.n))]")
        pg.select_option('#sig', '1000'); pg.wait_for_timeout(1000); pg.evaluate("()=>{ AUD.n=0; AUD.ss=0; }"); pg.wait_for_timeout(3000)
        a1 = pg.evaluate("()=>[AUD.n, Math.sqrt(AUD.ss/Math.max(1,AUD.n))]")
        bars = lambda: pg.evaluate("()=>document.querySelectorAll('#radio [id^=t480-b].on').length")
        b1 = bars(); m1 = pg.evaluate("()=>String.fromCharCode(...(F['=']||[]))"); pg.select_option('#sig', '0')
        try: pg.wait_for_function("()=>document.querySelectorAll('#radio [id^=t480-b].on').length===0", timeout=15000)   # emulated time may lag on a loaded host
        except Exception: pass
        b0 = bars()
        check('S-meter follows the signal', b1 >= 5 and b0 == 0, 'bars with tone %d (field = %s), after %d' % (b1, m1, b0))
        check('audio quiet without signal', a0[0] > 6000 and a0[1] < 100, 'samples %d rms %.0f' % tuple(a0))
        check('audio: practice tone heard', a1[0] > 9000 and a1[1] > 1000, 'samples %d rms %.0f' % tuple(a1))
        # IQ input: +1 kHz complex tone at 48 kHz becomes USB audio (phasing in the worker) and is heard through the DSP; its image (-1 kHz) is suppressed
        def iq_rms(f):
            pg.evaluate("f=>{ window.IQT=setInterval(()=>{ const n=2400,b=new Float32Array(2*n); for(let i=0;i<n;i++){ IQP=(window.IQP||0)+2*Math.PI*f/48000; b[2*i]=.2*Math.cos(IQP); b[2*i+1]=.2*Math.sin(IQP); } w.postMessage({t:'iq',iq:b,sb:'usb'},[b.buffer]); },50); }", f)
            pg.wait_for_timeout(1500); pg.evaluate("()=>{ AUD.n=0; AUD.ss=0; }"); pg.wait_for_timeout(2500)
            r = pg.evaluate("()=>{ clearInterval(IQT); return Math.sqrt(AUD.ss/Math.max(1,AUD.n)); }"); pg.wait_for_timeout(1500); return r
        q1, q2 = iq_rms(1000), iq_rms(-1000)
        check('IQ input (USB)', q1 > 1000 and q2 < q1 / 5, 'rms +1 kHz %.0f, -1 kHz %.0f' % (q1, q2))
        st = pg.inner_text('#stat'); print('     ', st)
        # the drawn panel: MODE key on the face changes the mode field; theme switch stays live; no SVG id clashes with the page
        m0 = pg.evaluate("()=>String.fromCharCode(...(F['9']||[]))")
        pg.dispatch_event('#radio [data-k=MODE]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=MODE]', 'pointerup'); pg.wait_for_timeout(800)
        m1 = pg.evaluate("()=>String.fromCharCode(...(F['9']||[]))"); check('face MODE key', m0 != m1 and m1 != '', m0 + '->' + m1)
        # MULTI/CH knob (T) moves the VFO; RIT key + RIT knob (U) set the RIT offset
        f0 = pg.evaluate("()=>String.fromCharCode(...(F[';']||[]))"); pg.evaluate("()=>w.postMessage({t:'knob',steps:2})")
        try: pg.wait_for_function("f=>String.fromCharCode(...(F[';']||[]))!==f", arg=f0, timeout=8000)
        except Exception: pass
        f1 = pg.evaluate("()=>String.fromCharCode(...(F[';']||[]))"); check('MULTI knob steps the VFO', f1 != f0, f0 + '->' + f1)
        pg.dispatch_event('#radio [data-k=RIT]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=RIT]', 'pointerup'); pg.wait_for_timeout(500)
        pg.evaluate("()=>w.postMessage({t:'rit',steps:3})")
        try: pg.wait_for_function("()=>String.fromCharCode(...(F['<']||[])).includes('0030')", timeout=8000)
        except Exception: pass
        r = pg.evaluate("()=>String.fromCharCode(...(F['<']||[]))"); check('RIT knob', '0030' in r, r)
        pg.dispatch_event('#radio [data-k=RIT]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=RIT]', 'pointerup'); pg.wait_for_timeout(500)
        # ENT + CH1 on the face: direct frequency entry starts with the digit 1 (ENT = '?', CH1 = '4', measured with the panel keep-alive)
        for k in ('ENT', 'CH1'):
            pg.dispatch_event('#radio [data-k=%s]' % k, 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=%s]' % k, 'pointerup'); pg.wait_for_timeout(500)
        try: pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[])).startsWith('1-')", timeout=8000)
        except Exception: pass
        e = pg.evaluate("()=>String.fromCharCode(...(F[';']||[]))"); check('face ENT + CH1 digit entry', e.startswith('1-'), e)
        pg.dispatch_event('#radio [data-k=MTR]', 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=MTR]', 'pointerup'); pg.wait_for_timeout(500)
        # MENU on the face (panel letter 'G', event 0x15): menu number in field ':', MENU again leaves it
        def tap(k): pg.dispatch_event('#radio [data-k=%s]' % k, 'pointerdown'); pg.wait_for_timeout(150); pg.dispatch_event('#radio [data-k=%s]' % k, 'pointerup'); pg.wait_for_timeout(600)
        tap('MENU')
        try: pg.wait_for_function("()=>/^\\d\\d$/.test(String.fromCharCode(...(F[':']||[])))", timeout=8000)
        except Exception: pass
        m_in = pg.evaluate("()=>String.fromCharCode(...(F[':']||[]))"); pg.wait_for_timeout(300)
        m_lab = pg.evaluate("()=>{const e=document.querySelector('#t480-sub'); return e?e.textContent:''}"); tap('MENU')
        try: pg.wait_for_function("()=>!/^\\d\\d$/.test(String.fromCharCode(...(F[':']||[])))", timeout=8000)
        except Exception: pass
        m_out = pg.evaluate("()=>String.fromCharCode(...(F[':']||[]))")
        check('face menu label (ours, manual menu list)', (m_lab == 'DIMMER') if m_in == '00' else bool(m_lab.strip()), repr(m_in) + ' ' + repr(m_lab))
        check('face MENU key (in and out)', m_in.isdigit() and len(m_in) == 2 and not m_out.strip().isdigit(), repr(m_in) + '->' + repr(m_out))
        ok = True
        for t in ['radio', 'franken', 'franken-real', 'night', 'olive', 'sand', 'arctic', 'hiviz']:
            pg.select_option('#theme', t); ok &= pg.evaluate("t=>document.body.dataset.theme===t", t)
        check('eight themes', ok and len(pg.query_selector_all('#theme option')) == 8)
        ids = pg.evaluate("()=>[...document.querySelectorAll('#radio [id]')].map(e=>e.id)")
        check('svg ids prefixed', all(i == 'radio' or i.startswith('t480-') for i in ids), str([i for i in ids if not i.startswith('t480-')][:5]))
        check('frequency drawn', pg.evaluate("()=>document.querySelectorAll('#t480-d2 .sg.on').length>0"))
        # reload: the firmware comes back from this browser's storage without picking the file again
        pg.reload(); pg.evaluate("""()=>{ window.F={}; w.addEventListener('message',({data:d})=>{ if(d.t==='frame') window.F=d.fields; }); }""")
        try: pg.wait_for_function("()=>String.fromCharCode(...(F[';']||[]))==='1400000'", timeout=30000); check('firmware kept after reload', True, pg.inner_text('#note'))
        except Exception: check('firmware kept after reload', False, pg.inner_text('#note'))
        check('no network', not net, str(net)); pg.close()
    b.close()
sys.exit(1 if bad or not sys.argv[1:] else 0)
