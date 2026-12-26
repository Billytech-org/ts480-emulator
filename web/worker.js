// TS-480 engine worker. Page/engine contract (same for every radio of the site):
// in : {t:'pot', k:'IFSHIFT', v:0..1023}, {t:'load', image, settings?, model?:'SAT'|'HX', dsp?:false (stand-in DSP, no sound)}, {t:'key', k, down}, {t:'encoder', steps}, {t:'knob', steps} (MULTI/CH), {t:'rit', steps}, {t:'sql', v:0..255}, {t:'volume', v}, {t:'ptt', down}, {t:'power', down},
//      {t:'rx', pcm}, {t:'iq', iq, sb}, {t:'mic', pcm}, {t:'pause'}, {t:'resume'}, {t:'save'}, {t:'speed', max}, {t:'cat', bytes}
// out: {t:'ready', model, dsp}, {t:'audio', rate:12000, pcm}, {t:'txaudio', rate:12000, pcm} (transmit modulation audio while keyed), {t:'frame', w, h, bits, fields}, {t:'stat', ...}, {t:'saved', settings}, {t:'cat', bytes}, {t:'error', text}
// No network, no SharedArrayBuffer. The firmware and settings arrive from the page; nothing leaves this worker except to the page.
const WASM='/*WASM*/';
// panel key letters (panel -> main command letters, measured). Names are provisional until each letter is tied to a key on the real panel.
const KEYS={UP:'P',DOWN:'Q',MODE:'F',ATT_PRE:'2',NB:':',PROC:';',VOX:'<',FINE:'D',AGC:'>',NR:'A',BC:'C',AB:'J',SPLIT:'I',RIT:'N',XIT:'O',MENU:'G',PWR:'7',MIC:'8',KEY:'9',DNL:'@',AT:'3',FIL:'B',MTR:'=',ENT:'?',CH1:'4',CH2:'5',CH3:'6',SCAN:'E',QMI:'K',MHZ:'H',QMR:'L',CL:'M',PF:'1'};   // PF = '1' (handler reads the panel-PF setting 0x30, default 61 = VOICE1); MENU = 'G' (event 0x15 = menu mode); M/V = long A/B (J), SPLIT = long A=B (I)
// each name above was matched in the emulator to the display bit that the equivalent CAT command sets (docs: TS-480 FINDINGS); not checked on a real panel for(let i=48;i<92;i++){ const c=String.fromCharCode(i); if(c!=='S'&&c!=='U') KEYS['K'+c]=c; }   // '0'..'[' except S, U (the knobs)
const POTS={IFSHIFT:'X'};   // panel potentiometers: letter + 4 hex digits (measured: X = IF SHIFT, +-1100 Hz)
let dspOn=true,rxRes=0,rxAcc=0,E,mem,timer=0,last=0,debt=0,paused=false,max=false,off=false,seq=-1,sp=0,held={},vol=100,model='SAT';
const send=(m,tr)=>postMessage(m,tr||[]);
function drain(){ const n=E.e_nout(); if(!n) return; const o=E.e_out(),m=new Uint8Array(E.memory.buffer,o,n),c=[]; for(let i=0;i<n;i+=2) if(m[i]===1) c.push(m[i+1]); if(c.length) send({t:'cat',bytes:Uint8Array.from(c)}); }
function fields(){ const m=new Uint8Array(E.memory.buffer,E.e_fields(),128*16),f={}; for(let i=32;i<128;i++){ if(!m[i*16]) continue; let s=[]; for(let j=0;j<16&&m[i*16+j];j++) s.push(m[i*16+j]); f[String.fromCharCode(i)]=s; } return f; }
// a plain 1-bit picture of the display for pages without their own LCD drawing: main frequency in 7-segment digits, the 8-character field under it
const SEG={'0':63,'1':6,'2':91,'3':79,'4':102,'5':109,'6':125,'7':7,'8':127,'9':111,'-':64,' ':0};
function frame(f){ const w=160,h=48,bits=new Uint8Array(w*h/8),px=(x,y)=>{ if(x>=0&&x<w&&y>=0&&y<h) bits[(y*w+x)>>3]|=128>>(x&7); };
  const digit=(ch,x,y,s)=>{ const g=SEG[ch]??64; const H=(yy)=>{ for(let i=1;i<s;i++) px(x+i,yy); }, V=(xx,y0)=>{ for(let i=1;i<s;i++) px(xx,y0+i); };
    if(g&1)H(y); if(g&2)V(x+s,y); if(g&4)V(x+s,y+s); if(g&8)H(y+2*s); if(g&16)V(x,y+s); if(g&32)V(x,y); if(g&64)H(y+s); };
  const fq=String.fromCharCode(...(f[';']||[])).padStart(8,' '); [...fq].forEach((c,i)=>{ const x=6+i*18+(i>2?4:0)+(i>5?4:0); digit(c,x,4,12); }); px(6+3*18-1,28); px(6+6*18+3,28);
  const sub=String.fromCharCode(...(f['<']||[])); [...sub].forEach((c,i)=>digit(c,40+i*9,34,6)); return {w,h,bits}; }
function tick(){ if(paused||off) return; const t=performance.now(); debt=Math.min(debt+(t-last),120); last=t; const t0=t; let ms=0;
  while((max||debt>=5)&&performance.now()-t0<(max?40:30)){ E.e_run(5000); drain(); debt=Math.max(0,debt-5); ms+=5; for(const k in held){ if(!held[k].long&&E.e_ms()-held[k].at>=1000){ held[k].long=1; E.e_key(KEYS[k].charCodeAt(0),51); } } }
  const d=performance.now()-t0; if(ms&&d>.2) sp=sp?sp*.9+ms/d*.1:ms/d;
  audio(); txAudio();
  const s=E.e_seq(); if(s!==seq){ seq=s; const f=fields(),fr=frame(f); send({t:'frame',...fr,fields:f},[fr.bits.buffer]); }
  if(E.e_dirty()) dirty=true; send({t:'stat',speed:sp,ms:E.e_ms(),off,model,bad:E.e_bad(),dirty,tx:!!E.e_tx()}); dirty=false; }
let dirty=false;
// receive audio from Kenwood's DSP program: 12 kHz, codec word 0, scaled by the page's volume (0..200, 100 = as the DSP sends it)
function audio(){ const n=E.e_naout(); if(!n) return; const a=new Int16Array(E.memory.buffer,E.e_aout(),n),p=new Int16Array(n),g=vol/100; for(let i=0;i<n;i++){ const v=a[i]*g; p[i]=v>32767?32767:v<-32768?-32768:v; } send({t:'audio',rate:12000,pcm:p},[p.buffer]); }
// receiver input from the page: 48 kHz mono -> 12 kHz (mean of 4) into the codec's receive word 0
function rxIn(pcm){ if(!E||!dspOn) return; const st=new Int16Array(E.memory.buffer,E.e_ain(),4096); let k=0;
  for(let i=0;i<pcm.length;i++){ rxAcc+=pcm[i]; if(++rxRes===4){ st[k++]=rxAcc/4; rxAcc=0; rxRes=0; if(k===4096){ E.e_ain_push(k); k=0; } } } if(k) E.e_ain_push(k); }
// microphone from the page: 48 kHz mono -> 12 kHz into codec input word 1 (measured: the DSP's mic input, used while the MIC line is high on transmit)
let micRes=0,micAcc=0;
function micIn(pcm){ if(!E||!dspOn) return; const st=new Int16Array(E.memory.buffer,E.e_ain(),4096); let k=0;
  for(let i=0;i<pcm.length;i++){ micAcc+=pcm[i]; if(++micRes===4){ st[k++]=micAcc/4; micAcc=0; micRes=0; if(k===4096){ E.e_mic_push(k); k=0; } } } if(k) E.e_mic_push(k); }
// transmit audio out: what the DSP sends to the modulators while keyed (12 kHz), for a TX monitor or a loop-back to another emulator
function txAudio(){ const n=E.e_ntxout(); if(!n) return; const p=new Int16Array(E.memory.buffer,E.e_txout(),n).slice(); send({t:'txaudio',rate:12000,pcm:p},[p.buffer]); }
// IQ input (ours): the radio's DSP takes an audio-band signal (codec word 0, measured), so a baseband I/Q stream is turned into one sideband of audio first by the
// phasing method: Hilbert transform of Q (63-tap windowed FIR) + I delayed by 31 samples; usb = I - H(Q), lsb = I + H(Q). Scale: Float32 1.0 = full scale.
const HT=(()=>{ const n=63,h=new Float32Array(n); for(let k=0;k<n;k++){ const m=k-31; h[k]=m%2?2/(Math.PI*m)*(0.54-0.46*Math.cos(2*Math.PI*k/(n-1))):0; } return h; })();
const iqH={i:new Float32Array(63),q:new Float32Array(63),p:0};
function iqToAudio(iq,sb){ const f=iq instanceof Float32Array?32767:1,n=iq.length>>1,o=new Int16Array(n),sg=sb==='lsb'?1:-1;
  for(let j=0;j<n;j++){ iqH.p=(iqH.p+1)%63; iqH.i[iqH.p]=iq[2*j]*f; iqH.q[iqH.p]=iq[2*j+1]*f; let y=0; for(let k=0;k<63;k++) y+=HT[k]*iqH.q[(iqH.p-k+63)%63];
    const v=iqH.i[(iqH.p-31+63)%63]+sg*y; o[j]=v>32767?32767:v<-32768?-32768:v; } return o; }
onmessage=async({data:d})=>{ try { switch(d.t){
  case 'load': { clearInterval(timer); const bin=Uint8Array.from(atob(WASM),c=>c.charCodeAt(0)),m=await WebAssembly.compile(bin),imp={}; for(const i of WebAssembly.Module.imports(m)) (imp[i.module]??={})[i.name]=()=>0;
    E=(await WebAssembly.instantiate(m,imp)).exports; E._initialize?.(); const img=new Uint8Array(d.image); if(img.length!==0x40000) throw Error('The firmware image must be 256 KB.');
    model=d.model==='HX'?'HX':'SAT'; dspOn=d.dsp!==false; new Uint8Array(E.memory.buffer).set(img,E.e_rom()); const ee=new Uint8Array(E.memory.buffer,E.e_ee(),16384); ee.fill(255); if(d.settings) ee.set(new Uint8Array(d.settings).subarray(0,8192));
    E.e_reset(model==='HX'?1:0,dspOn?1:0); E.e_run(1000000); E.e_pot8(86,Math.min(255,Math.round(vol*255/200))); drain(); seq=-1; held={}; off=false; paused=false; last=performance.now(); debt=0; timer=setInterval(tick,16); send({t:'ready',model,dsp:dspOn}); break; }
  case 'key': { const c=KEYS[d.k]||(d.k&&d.k.length===1?d.k:null); if(!c||!E) break; if(d.down){ held[d.k]={at:E.e_ms(),long:0}; E.e_key(c.charCodeAt(0),49); } else { delete held[d.k]; E.e_key(c.charCodeAt(0),48); } break; }
  case 'encoder': if(E) E.e_dial(d.steps|0); break;
  case 'knob': if(E) E.e_knob(d.steps|0); break;            // MULTI/CH encoder: panel letter T (measured)
  case 'rit': if(E) E.e_rit(d.steps|0); break;              // RIT/XIT encoder: panel letter U (measured, 10 Hz a step)
  case 'pot': if(E&&POTS[d.k]) E.e_pot(POTS[d.k].charCodeAt(0),Math.max(0,Math.min(1023,d.v|0))); break;   // {t:'pot', k:'IFSHIFT', v:0..1023}, 512 = centre
  case 'volume': vol=d.v; if(E) E.e_pot8(86,Math.min(255,Math.round(d.v*255/200))); break;   // page volume + the firmware's AF pot 'V' (CAT AG)
  case 'sql': if(E) E.e_pot8(87,Math.max(0,Math.min(255,d.v|0))); break;                       // SQL pot 'W' (CAT SQ), 0..255
  case 'rx': rxIn(d.pcm); break;
  case 'iq': rxIn(iqToAudio(d.iq,d.sb)); break;     // {t:'iq', iq:Float32Array|Int16Array I,Q,I,Q.. 48 kHz, sb:'usb'|'lsb'}
  case 'ptt': if(E) E.e_pin(6,7,d.down?1:0); break;   // PTT = P6.7 high (measured; SAT and HX key, the HX with our two-supply stand-in)
  case 'mic': micIn(d.pcm); break;                    // {t:'mic', pcm:Int16Array 48 kHz mono}: codec input word 1 (measured)
  case 'power': if(d.down&&E){ off=!off; send({t:'stat',off,model}); } break;
  case 'pause': paused=true; break; case 'resume': paused=false; last=performance.now(); break;
  case 'speed': max=!!d.max; break;
  case 'swr': if(E&&E.e_swr) E.e_swr(Math.round(Math.max(1,+d.v||1)*10)); break;   // {t:'swr', v:1.0..}: antenna SWR stand-in (ours; the firmware's own SWR meter reads it)
  case 'cat': if(E) for(const b of d.bytes) E.e_rx(1,b); break;
  case 'save': if(E) send({t:'saved',settings:new Uint8Array(E.memory.buffer,E.e_ee(),8192).slice()}); break;
} } catch(e){ send({t:'error',text:String(e&&e.message||e)}); } };
