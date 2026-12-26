// TS-480 remote control panel: our own vector drawing from the measured layout (web/layout.js, millimetres; 1 mm = 10 units).
// Colours go through THEME.v so every theme and the operator's own colours apply live. All SVG ids start with "t480-".
// FACE.build(container, post) draws it and wires keys and knobs to the worker contract; FACE.show(fields) updates the display; FACE.led(tx).
const FACE=(()=>{
const V=THEME.v, L=LAYOUT, u=x=>Math.round(x*100)/10;   // mm -> units
// panel key -> engine key name (worker KEYS). Keys without an entry are drawn but not yet tied to a panel letter (FINDINGS: P4).
const MAP={'ATT/PRE':'ATT_PRE','NB/T':'NB',PROC:'PROC',VOX:'VOX',FINE:'FINE',AGC:'AGC',NR:'NR',BC:'BC','A/B':'AB','A=B':'SPLIT',RIT:'RIT',XIT:'XIT',MODE:'MODE',PWR:'PWR',MIC:'MIC',KEY:'KEY',DNL:'DNL',AT:'AT',FIL:'FIL'};
const W=u(L.outline_mm[0]), H=u(L.outline_mm[1]);
let post=()=>{}, svg=null, vol=100;
const esc=s=>s.replace(/&/g,'&amp;').replace(/</g,'&lt;');
// 7-segment digit (a..g) in a w x h box with a slight slant, as on the radio's display
const SEGS=[[0,0,1,0],[1,0,1,.5],[1,.5,1,1],[0,1,1,1],[0,.5,0,1],[0,0,0,.5],[0,.5,1,.5]];
const DIG={'0':63,'1':6,'2':91,'3':79,'4':102,'5':109,'6':125,'7':7,'8':127,'9':111,'-':64,' ':0};
function digitSvg(id,x,y,w,h,t){ let s=`<g id="${id}">`; SEGS.forEach(([x0,y0,x1,y1],i)=>{ const sl=(yy)=>(1-yy)*w*.12;
    const ax=x+x0*w+sl(y0),ay=y+y0*h,bx=x+x1*w+sl(y1),by=y+y1*h,hz=y0===y1,dx=hz?t*.9:0,dy=hz?0:t*.9;
    s+=`<path class="sg" data-i="${i}" d="M${(ax+dx).toFixed(1)} ${(ay+dy).toFixed(1)}L${(bx-dx).toFixed(1)} ${(by-dy).toFixed(1)}" stroke-width="${t}" stroke-linecap="round"/>`; });
  return s+'</g>'; }
function build(box,p){ post=p;
  const CASE=V('case','#2a2b2f'),CASEL=V('case','#3b3c41'),DECK=V('deck','#1a1b1e'),KEY=V('key','#2c2d31'),KEYL=V('key','#45464b'),INK=V('ink','#ececf0'),FN=V('fn','#c4c6cc'),
    TRIM=V('trim','#8d9096'),TRIMD=V('trim','#5d6066'),MARK=V('mark','#e9e9ee'),MODEL=V('model','#d6d7dc'),RIM=V('plate','#55575d'),LCD=V('lcd','#f3a33c'),LCDD=V('lcd','#d9851f'),INKL=V('lcdink','#20120a');
  const defs=`<linearGradient id="t480-body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${CASEL}"/><stop offset=".35" stop-color="${CASE}"/><stop offset="1" stop-color="${DECK}"/></linearGradient>
<radialGradient id="t480-lcd" cx=".5" cy=".35" r=".8"><stop offset="0" stop-color="${LCD}"/><stop offset="1" stop-color="${LCDD}"/></radialGradient>
<radialGradient id="t480-knob" cx=".42" cy=".35" r=".75"><stop offset="0" stop-color="${KEYL}"/><stop offset="1" stop-color="${KEY}"/></radialGradient>
<linearGradient id="t480-cap" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${KEYL}"/><stop offset="1" stop-color="${KEY}"/></linearGradient>`;
  let h=`<path d="M60 8H${W-60}Q${W-8} 8 ${W-8} 70V${H-90}Q${W-8} ${H-10} ${W-80} ${H-8}H80Q8 ${H-10} 8 ${H-90}V70Q8 8 60 8Z" fill="url(#t480-body)" stroke="${TRIMD}" stroke-width="5"/>`;
  // upper deck with the display window, lower deck with the keys and knobs
  const bz=L.bezel; h+=`<rect x="${u(bz.x)}" y="${u(bz.y)}" width="${u(bz.w)}" height="${u(bz.h)-110}" rx="26" fill="${DECK}" stroke="${TRIMD}" stroke-width="3"/>`;
  const lc=L.lcd, lx=u(lc.x), ly=u(lc.y), lw=u(lc.w), lh=u(lc.h);
  h+=`<rect x="${lx}" y="${ly}" width="${lw}" height="${lh}" rx="10" fill="url(#t480-lcd)" stroke="#000" stroke-opacity=".55" stroke-width="5"/>`;
  h+=`<g id="t480-lcdink" fill="${INKL}" stroke="${INKL}" font-family="'Arial Narrow',Arial,sans-serif" font-weight="700">`;
  const fy=ly+lh*.30, fh=lh*.52, fw=fh*.48, gap=fw*.42; let fx=lx+lw*.40;
  for(let i=0;i<8;i++){ h+=digitSvg('t480-d'+i,fx,fy,fw,fh,9); fx+=fw+gap+(i===2||i===5?gap*.9:0); if(i===2||i===5) h+=`<circle class="sg" id="t480-dp${i}" cx="${(fx-gap*1.2).toFixed(1)}" cy="${(fy+fh).toFixed(1)}" r="6"/>`; }
  const ic=[['ATT','att'],['PRE','pre'],['AGC','agc'],['F','agcf'],['NB','nb'],['NR1','nr1'],['NR2','nr2'],['BC','bc'],['PROC','proc'],['VOX','vox'],['FINE','fine'],['RIT','rit'],['XIT','xit'],['SPLIT','split']];
  let ix=lx+22; for(const [t,k] of ic){ h+=`<text class="sg" id="t480-i-${k}" x="${ix}" y="${ly+38}" font-size="27" stroke="none">${t}</text>`; ix+=t.length*15+22; }
  h+=`<text class="sg" id="t480-mode" x="${lx+22}" y="${ly+lh*.62}" font-size="52" stroke="none">USB</text><text class="sg" id="t480-vfo" x="${lx+22}" y="${ly+lh*.88}" font-size="38" stroke="none">VFO A</text>`;
  h+=`<text class="sg" id="t480-sub" x="${lx+lw-24}" y="${ly+lh*.93}" font-size="30" text-anchor="end" stroke="none" font-family="monospace"></text><text class="sg" id="t480-fn" x="${lx+lw*.34}" y="${ly+lh*.93}" font-size="30" stroke="none" font-family="monospace"></text></g>`;
  h+=`<text x="${lx+lw}" y="${ly-18}" fill="${MODEL}" font-size="24" text-anchor="end" font-weight="600" letter-spacing="1">HF/50MHz ALL MODE TRANSCEIVER <tspan font-size="30" font-weight="800">TS-480</tspan></text>`;
  // DNL / NR / FIL / BC cluster
  const dn=L.keys.find(k=>k.name==='DNL'), bc=L.keys.find(k=>k.name==='BC'), cx=u(dn.x+dn.w/2), cy=u((dn.y+bc.y+bc.h)/2), r=u((bc.y+bc.h-dn.y)/2)+40;
  h+=`<path d="M${cx} ${cy-r}Q${cx+12} ${cy-r} ${cx+r*.9} ${cy-12}Q${cx+r} ${cy} ${cx+r*.9} ${cy+12}L${cx+12} ${cy+r-6}Q${cx} ${cy+r+4} ${cx-12} ${cy+r-6}L${cx-r*.9} ${cy+12}Q${cx-r} ${cy} ${cx-r*.9} ${cy-12}L${cx-12} ${cy-r+6}Q${cx} ${cy-r-4} ${cx} ${cy-r}Z" fill="none" stroke="${RIM}" stroke-width="4"/>`;
  // keys: rounded caps with italic legends, like the radio
  for(const k of L.keys){ const x=u(k.x),y=u(k.y),w=u(k.w),hh=u(k.h),m=MAP[k.name]; const fs=Math.min(hh*.62,w/(k.name.length*.62+.3));
    h+=`<g class="key${m?'':' nomap'}" data-k="${m||'X-'+k.name}" role="button" aria-label="${esc(k.name)}"><title>${esc(k.name)}${m?'':' (not tied to a panel code yet)'}</title><g class="cap"><rect x="${x}" y="${y}" width="${w}" height="${hh}" rx="${hh/2}" fill="url(#t480-cap)" stroke="${RIM}" stroke-width="4"/>`+
      `<text x="${x+w/2}" y="${y+hh/2+fs*.36}" font-size="${fs.toFixed(1)}" fill="${INK}" text-anchor="middle" font-style="italic" font-weight="600">${esc(k.name)}</text></g></g>`; }
  for(const l of L.labels){ const t=l.t==='AF'||l.t==='SQL'||l.t==='MULTI'||l.t==='IF'||l.t==='SHIFT'; h+=`<text x="${u(l.x)}" y="${(u(l.y)+u(l.size)*.3).toFixed(1)}" font-size="${(u(l.size)*.8).toFixed(1)}" fill="${t?INK:FN}" text-anchor="middle" font-weight="500">${esc(l.t)}</text>`; }
  // power key and the band up/down keys
  const pw=L.power; h+=`<g class="key" data-k="POWER" role="button" aria-label="Power"><title>Power (hold)</title><g class="cap"><circle cx="${u(pw.x)}" cy="${u(pw.y)}" r="${u(pw.r)}" fill="url(#t480-cap)" stroke="${RIM}" stroke-width="4"/>`+
    `<path d="M${u(pw.x)-9} ${u(pw.y)-9}A14 14 0 1 0 ${u(pw.x)+9} ${u(pw.y)-9}M${u(pw.x)} ${u(pw.y)-18}V${u(pw.y)}" fill="none" stroke="${INK}" stroke-width="4.5" stroke-linecap="round"/></g></g>`;
  L.updown.forEach((b,i)=>{ const x=u(b.x),y=u(b.y),w=u(b.w),hh=u(b.h),mx=x+w/2,my=y+hh/2,d=i?-1:1;
    h+=`<g class="key" data-k="${i?'UP':'DOWN'}" role="button" aria-label="Band ${i?'up':'down'}"><title>Band ${i?'up':'down'}</title><g class="cap"><rect x="${x}" y="${y}" width="${w}" height="${hh}" rx="22" fill="url(#t480-cap)" stroke="${RIM}" stroke-width="4"/>`+
      `<path d="M${mx-22} ${my-10*d}L${mx} ${my+10*d}L${mx+22} ${my-10*d}" fill="none" stroke="${INK}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/></g></g>`; });
  // knobs: main dial, AF (inner) / SQL (outer), MULTI (inner) / IF SHIFT (outer), RIT/XIT
  const knob=(id,o,i,ridges,title)=>{ const X=u(o.x),Y=u(o.y),R=u(o.r),r=u(i.r); let g=`<g class="knob" id="t480-${id}" data-knob="${id}"><title>${title}</title><circle cx="${X}" cy="${Y}" r="${R}" fill="url(#t480-knob)" stroke="${TRIMD}" stroke-width="4"/>`;
    for(let k=0;k<ridges;k++){ const a=k/ridges*2*Math.PI; g+=`<path d="M${(X+Math.cos(a)*(R-10)).toFixed(1)} ${(Y+Math.sin(a)*(R-10)).toFixed(1)}L${(X+Math.cos(a)*R).toFixed(1)} ${(Y+Math.sin(a)*R).toFixed(1)}" stroke="${TRIM}" stroke-width="3" opacity=".55"/>`; }
    g+=`<g class="rot"><circle cx="${X}" cy="${Y}" r="${r}" fill="url(#t480-knob)" stroke="${TRIM}" stroke-width="3"/><path d="M${X} ${Y-r+8}V${Y-r*.35}" stroke="${MARK}" stroke-width="6" stroke-linecap="round"/></g></g>`; return g; };
  const K=L.knobs;
  h+=knob('main',K.main[0],K.main[1],48,'Main dial: drag round or scroll');
  h+=`<circle cx="${u(K.main[1].x)+90}" cy="${u(K.main[1].y)-80}" r="22" fill="${KEY}" stroke="${TRIMD}" stroke-width="2" opacity=".9"/>`;   // finger dimple
  h+=knob('af',K.afsql[0],K.afsql[1],32,'AF (volume): drag or scroll. Outer ring SQL: not modelled');
  h+=knob('multi',K.multi[0],K.multi[1],32,'MULTI/CH: drag or scroll the centre. Outer ring: IF SHIFT');
  h+=knob('rit',K.rit[0],K.rit[1],28,'RIT/XIT knob: not tied to a panel code yet');
  h+=`<circle id="t480-led" cx="${u(91.9)}" cy="${u(38.2)}" r="11" class="led"/>`;
  box.innerHTML=THEME.attr(`<svg id="radio" viewBox="0 0 ${W} ${H}" xmlns="http://www.w3.org/2000/svg" font-family="'Helvetica Neue',Arial,'Liberation Sans',sans-serif" role="application" aria-label="TS-480 control panel"><defs>${defs}</defs>${h}</svg>`);
  svg=box.firstChild; wire(); }
function wire(){ const pt=e=>{ const r=svg.getBoundingClientRect(); return [(e.clientX-r.left)*W/r.width,(e.clientY-r.top)*H/r.height]; };
  svg.addEventListener('pointerdown',e=>{ const k=e.target.closest('.key'); if(!k) return; e.preventDefault(); k.classList.add('dn'); const n=k.dataset.k;
    if(n==='POWER') post({t:'power',down:true}); else post({t:'key',k:n,down:true});
    const up=()=>{ k.classList.remove('dn'); if(n==='POWER') post({t:'power',down:false}); else post({t:'key',k:n,down:false}); removeEventListener('pointerup',up); removeEventListener('pointercancel',up); };
    addEventListener('pointerup',up); addEventListener('pointercancel',up); });
  let ifs=512; const turn=(id,steps,ring)=>{ if(ring&&id==='multi'){ ifs=Math.max(0,Math.min(1023,ifs+steps*16)); post({t:'pot',k:'IFSHIFT',v:ifs}); return; } if(id==='main') post({t:'encoder',steps}); else if(id==='multi') post({t:'knob',steps}); else if(id==='af'){ vol=Math.max(0,Math.min(200,vol+steps*4)); post({t:'volume',v:vol}); rot.af=vol*1.35-135; } rot[id]=(rot[id]||0)+(id==='af'?0:steps*(id==='main'?0.72:15)); spin(id); };
  const rot={af:0}, spin=id=>{ const g=svg.querySelector(`#t480-${id} .rot`), c=L.knobs[id==='af'?'afsql':id][1]; if(g) g.setAttribute('transform',`rotate(${rot[id].toFixed(1)} ${u(c.x)} ${u(c.y)})`); };
  for(const g of svg.querySelectorAll('.knob')){ const id=g.dataset.knob; if(id==='rit') continue; const c=L.knobs[id==='af'?'afsql':id][0], per=id==='main'?0.72:15; let a0=null,acc=0;
    const inner=L.knobs[id==='af'?'afsql':id][1], onRing=e=>{ const [x,y]=pt(e); return Math.hypot(x-u(inner.x),y-u(inner.y))>u(inner.r)+15; }; let ring=false;
    g.addEventListener('wheel',e=>{ e.preventDefault(); const s=(e.deltaY<0?1:-1)*(e.shiftKey?10:1); turn(id,id==='main'?s*10:s,id!=='main'&&(e.altKey||onRing(e))); },{passive:false});
    g.addEventListener('pointerdown',e=>{ e.preventDefault(); g.setPointerCapture(e.pointerId); const [x,y]=pt(e); a0=Math.atan2(y-u(c.y),x-u(c.x)); acc=0; ring=id!=='main'&&onRing(e); });
    g.addEventListener('pointermove',e=>{ if(a0===null) return; const [x,y]=pt(e), a=Math.atan2(y-u(c.y),x-u(c.x)); let d=(a-a0)*180/Math.PI; if(d>180)d-=360; if(d<-180)d+=360; a0=a; acc+=d; const n=Math.trunc(acc/per); if(n){ acc-=n*per; turn(id,n,ring); } });
    g.addEventListener('pointerup',()=>{ a0=null; }); g.addEventListener('pointercancel',()=>{ a0=null; }); }
  post({t:'volume',v:vol}); }
// display: fields from the main CPU (FINDINGS: '9' mode, ';' frequency, '<' sub field, '?' 'A' 'B' 'C' icon bytes, 'D' VFO, '2'/'4' MULTI function)
const MODES={'1':'LSB','2':'USB','3':'CW','4':'FM','5':'AM','6':'FSK','7':'CW-R','9':'FSK-R'};
const on=(id,b)=>{ const e=svg&&svg.getElementById(id); if(e) e.classList.toggle('on',!!b); };
function show(f){ if(!svg) return; const str=k=>String.fromCharCode(...(f[k]||[])), byte=k=>(f[k]||[0])[0]|0;
  const fq=str(';').padStart(8,' ').slice(-8); let lead=true;
  for(let i=0;i<8;i++){ let c=fq[i]; if(lead&&c==='0'&&i<1) c=' '; if(c!==' ') lead=false; const g=DIG[c]??0; svg.querySelectorAll(`#t480-d${i} .sg`).forEach(p=>p.classList.toggle('on',!!(g>>p.dataset.i&1))); }
  on('t480-dp2',fq.trim()); on('t480-dp5',fq.trim());
  const q=byte('?'),a=byte('A'),b=byte('B'),c=byte('C'),d=byte('D');
  on('t480-i-pre',q&1); on('t480-i-att',q&2); on('t480-i-proc',q&4); on('t480-i-vox',q&8); on('t480-i-nb',q&16); on('t480-i-fine',q&64);
  on('t480-i-agc',a&1); on('t480-i-agcf',(a&1)&&(a&4)); on('t480-i-nr1',b&8); on('t480-i-nr2',b&4); on('t480-i-bc',b&32); on('t480-i-rit',c&16); on('t480-i-xit',c&32);
  on('t480-i-split',d===0x8b||d===0x91);
  const m=svg.getElementById('t480-mode'); m.textContent=MODES[str('9')]||''; on('t480-mode',m.textContent);
  const v=svg.getElementById('t480-vfo'); v.textContent=str(':').trim()?'M.CH '+str(':').trim():(d===0x82?'VFO B':d?'VFO A':''); on('t480-vfo',v.textContent);
  const s=svg.getElementById('t480-sub'); s.textContent=str('<').trim(); on('t480-sub',s.textContent);
  const fn=svg.getElementById('t480-fn'), fl=str('2'), fv=byte('4'); fn.textContent=/^[A-Z]$/.test(fl.trim())?({Q:'PWR',N:'MIC'}[fl.trim()]||fl.trim())+' '+fv:''; on('t480-fn',fn.textContent); }
function led(tx){ const e=svg&&svg.getElementById('t480-led'); if(e){ e.classList.toggle('r',!!tx); } }
function lit(onoff){ if(svg) svg.getElementById('t480-lcdink').style.opacity=onoff?1:.0; }
return {build,show,led,lit,MAP}; })();
