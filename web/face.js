// TS-480 remote control panel: our own vector drawing from the measured layout (web/layout.js, millimetres; 1 mm = 10 units).
// Colours go through THEME.v so every theme and the operator's own colours apply live. All SVG ids start with "t480-".
// FACE.build(container, post) draws it and wires keys and knobs to the worker contract; FACE.show(fields) updates the display; FACE.led(tx).
const FACE=(()=>{
const V=THEME.v, L=LAYOUT, u=x=>Math.round(x*100)/10;   // mm -> units
// panel key -> engine key name (worker KEYS). Keys without an entry are drawn but not yet tied to a panel letter (FINDINGS: P4).
const MAP={'ATT/PRE':'ATT_PRE','NB/T':'NB',PROC:'PROC',VOX:'VOX',FINE:'FINE',AGC:'AGC',NR:'NR',BC:'BC','A/B':'AB','A=B':'SPLIT',RIT:'RIT',XIT:'XIT',MODE:'MODE',PWR:'PWR',MIC:'MIC',KEY:'KEY',DNL:'DNL',AT:'AT',FIL:'FIL',MTR:'MTR',ENT:'ENT',CH1:'CH1',CH2:'CH2',CH3:'CH3',SCAN:'SCAN',QMI:'QMI',MHz:'MHZ',QMR:'QMR',CL:'CL',PF:'PF',MENU:'MENU'};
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
// scalloped outline (grip of the rubber rings): n lobes, depth d
const lobes=(X,Y,R,n,d)=>{ let p=''; for(let i=0;i<n*12;i++){ const t=i/(n*12)*2*Math.PI, r=R-d*(1-Math.cos(t*n))/2; p+=(i?'L':'M')+(X+Math.sin(t)*r).toFixed(1)+' '+(Y-Math.cos(t)*r).toFixed(1); } return p+'Z'; };
const TILT={PF:12,'ATT/PRE':12,AT:13,QMI:-4,QMR:-3,'A/B':-2,'A=B':3,MODE:5,MENU:4,MHz:3,CL:-2,XIT:-2,RIT:-3};
function build(box,p){ post=p;
  const c=(g,h)=>V(g,h), CASE=c('case','#2b2d30'),CASEL=c('case','#45484d'),CASED=c('case','#17181a'),DECK=c('deck','#0c0d0e'),DECKL=c('deck','#2a2c2f'),
    KEY=c('key','#b7c4cf'),KEYL=c('key','#e6eef4'),KEYD=c('key','#7f8d99'),INK=c('ink','#1b2126'),FN=c('fn','#e2863c'),TRIM=c('trim','#8d9096'),TRIML=c('trim','#e8eaed'),TRIMD=c('trim','#34363a'),
    MARK=c('mark','#e9e9ee'),MODEL=c('model','#c9ccd1'),PIT=c('plate','#0a0b0c'),LCD=c('lcd','#fbc02f'),LCDD=c('lcd','#eda31a'),INKL=c('lcdink','#20120a');
  const G=(id,x2,y2,st)=>`<linearGradient id="t480-${id}" x1="0" y1="0" x2="${x2}" y2="${y2}">${st.map(([o,k,op])=>`<stop offset="${o}" stop-color="${k}"${op!=null?` stop-opacity="${op}"`:''}/>`).join('')}</linearGradient>`;
  const defs=G('body',0,1,[[0,CASEL],[.12,CASE],[.55,CASE],[1,CASED]])+G('lcd',.15,1,[[0,LCD],[.55,LCD],[1,LCDD]])+G('cap',0,1,[[0,KEYL],[.3,KEY],[.8,KEY],[1,KEYD]])+G('glass',.35,1,[[0,DECKL],[.4,DECK],[.41,DECK],[1,DECK]])+
    G('rub',1,1,[[0,CASEL],[.45,CASE],[1,CASED]])+G('side',1,0,[['0','#000',.45],[.06,'#000',0],[.94,'#000',0],[1,'#000',.5]])+G('shine',0,1,[[0,'#fff',.14],[.3,'#fff',0]])+
    `<radialGradient id="t480-metal" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="${TRIM}"/><stop offset=".9" stop-color="${TRIM}"/><stop offset=".97" stop-color="${TRIML}"/><stop offset="1" stop-color="${TRIMD}"/></radialGradient>
<radialGradient id="t480-dimple" cx=".5" cy=".28" r=".8"><stop offset="0" stop-color="#000" stop-opacity=".9"/><stop offset=".55" stop-color="#000" stop-opacity=".45"/><stop offset=".85" stop-color="#fff" stop-opacity=".55"/><stop offset="1" stop-color="#fff" stop-opacity=".1"/></radialGradient>
<filter id="t480-grain" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".9" numOctaves="2" seed="8"/><feColorMatrix values="0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  0 0 0 .14 -.03"/><feComposite in2="SourceGraphic" operator="in"/></filter>
<filter id="t480-soft" x="-20%" y="-20%" width="140%" height="150%"><feGaussianBlur stdDeviation="7"/></filter>`;
  const shell='M165 14Q168 3 190 3H1495Q1512 3 1517 13L1712 17Q1796 24 1808 112L1826 292L1816 696Q1804 760 1712 764H1272Q1190 780 1098 764H112Q24 760 14 690L3 262L13 112Q26 22 112 17Z';
  let h=`<path d="${shell}" fill="url(#t480-body)" stroke="#000" stroke-width="3"/><path d="${shell}" fill="#fff" filter="url(#t480-grain)"/><path d="${shell}" fill="url(#t480-side)"/><path d="${shell}" fill="url(#t480-shine)"/>`;
  // seams of the moulding: a dark line with a light edge under it
  const seam=d=>`<path d="${d}" fill="none" stroke="#000" stroke-width="3" opacity=".65"/><path d="${d}" transform="translate(0 2.6)" fill="none" stroke="#fff" stroke-width="1.6" opacity=".12"/>`;
  h+=seam('M165 14C178 30 186 130 208 338')+seam('M1517 13C1500 60 1478 200 1474 338')+seam('M8 282C70 296 140 312 208 338C420 362 700 360 888 368C1000 384 1040 400 1190 402')+seam('M1474 338C1580 306 1700 270 1824 264')+seam('M888 368Q800 560 888 742')+seam('M1474 338Q1610 560 1492 744')+seam('M244 742L240 420Q238 360 208 338');
  // display window
  const lc=L.lcd, lx=u(lc.x), ly=u(lc.y), lw=u(lc.w), lh=u(lc.h);
  h+=`<path d="M180 66H1506C1492 150 1482 250 1477 334Q800 342 212 334C206 240 194 150 180 66Z" fill="url(#t480-glass)" stroke="#000" stroke-width="3"/><path d="M182 68H1504" stroke="#fff" stroke-width="2" opacity=".16"/>`;
  h+=`<rect x="${lx-6}" y="${ly-6}" width="${lw+12}" height="${lh+12}" rx="13" fill="#000"/><rect x="${lx}" y="${ly}" width="${lw}" height="${lh}" rx="8" fill="url(#t480-lcd)"/><path d="M${lx+4} ${ly+3}H${lx+lw-4}" stroke="#000" stroke-width="7" opacity=".22"/>`;
  const X=f=>(lx+lw*f).toFixed(1), Y=f=>(ly+lh*f).toFixed(1);
  h+=`<g id="t480-lcdink" fill="${INKL}" stroke="${INKL}" font-family="'Arial Narrow','Liberation Sans Narrow',Arial,sans-serif" font-weight="700">`;
  // meter: the panel's own scale and 30 bars (ids t480-b0..29, off until the meter field drives them)
  const mx=.035, mw=.235, T=(t,f,y,z=19,o='')=>`<text x="${X(f)}" y="${Y(y)}" font-size="${z}" stroke="none" ${o}>${t}</text>`;
  h+=`<g opacity=".88">`+T('S',mx-.012,.36)+['1','3','5','7','9'].map((t,i)=>T(t,mx+.012+i*.024,.33)).join('')+T('20',mx+.145,.33)+T('40',mx+.185,.33)+T('60dB',mx+.222,.33)+T('PWR',mx-.018,.68,16)+T('10',mx+.04,.68,17)+T('50',mx+.1,.68,17)+T('100',mx+.165,.68,17)+T('W',mx+.215,.68,17)+`<path d="M${X(mx+.012)} ${Y(.53)}H${X(mx+mw)}" stroke-width="2.4"/></g>`;
  for(let i=0;i<30;i++) h+=`<rect class="sg" id="t480-b${i}" x="${X(mx+.012+i*.00745)}" y="${Y(i%5?.41:.385)}" width="6" height="${i%5?21:26}" stroke="none"/>`;
  const fy=ly+lh*.26, fh=lh*.40, fw=fh*.55, gap=fw*.36; let fx=lx+lw*.435;
  for(let i=0;i<8;i++){ h+=digitSvg('t480-d'+i,fx,fy,fw,fh,9.5); fx+=fw+gap+(i===2||i===5?gap*.8:0); if(i===2||i===5) h+=`<circle class="sg" id="t480-dp${i}" cx="${(fx-gap*1.15).toFixed(1)}" cy="${(fy+fh).toFixed(1)}" r="5.5"/>`; }
  const ic=[['ATT','att',.2,.16],['PRE','pre',.245,.16],['PROC','proc',.295,.16],['VOX','vox',.355,.16],['NB','nb',.405,.16],['AGC','agc',.46,.16],['F','agcf',.5,.16],['RIT','rit',.6,.16],['XIT','xit',.645,.16],['FINE','fine',.755,.16],['SPLIT','split',.885,.16],['1◂NR','nr1',.2,.93],['NR▸2','nr2',.25,.93],['BC','bc',.3,.93]];
  for(const [t,k,x,y] of ic) h+=`<text class="sg" id="t480-i-${k}" x="${X(x)}" y="${Y(y)}" font-size="24" stroke="none">${t}</text>`;
  h+=`<text class="sg" id="t480-mode" x="${X(.435)}" y="${Y(.93)}" font-size="50" letter-spacing="4" stroke="none">USB</text><text class="sg" id="t480-vfo" x="${X(.89)}" y="${Y(.5)}" font-size="28" stroke="none">VFO A</text>`;
  h+=`<text class="sg" id="t480-sub" x="${X(.835)}" y="${Y(.93)}" font-size="44" text-anchor="end" letter-spacing="3" stroke="none"></text><text class="sg" id="t480-fn" x="${X(.335)}" y="${Y(.93)}" font-size="28" stroke="none"></text><text class="sg" id="t480-m2" x="${X(mx+.012)}" y="${Y(.80)}" font-size="17" stroke="none"></text></g>`;
  h+=`<path d="M${lx} ${ly}H${lx+lw*.62}L${lx+lw*.45} ${ly+lh}H${lx}Z" fill="#fff" opacity=".045" pointer-events="none"/>`;
  h+=`<text x="${lx+4}" y="${ly-17}" fill="${MODEL}" font-size="35" font-weight="500" letter-spacing="3">TS-480</text><text x="${lx+lw}" y="${ly-20}" fill="${MODEL}" font-size="20" text-anchor="end" letter-spacing="1.2">HF/50MHz ALL MODE TRANSCEIVER</text>`;
  // DNL / NR / FIL / BC island, small moulded lines
  const dn=L.keys.find(k=>k.name==='DNL'), bc=L.keys.find(k=>k.name==='BC'), cx=u(dn.x+dn.w/2), cy=u((dn.y+bc.y+bc.h)/2);
  const isl=`M${cx-34} ${cy-124}Q${cx} ${cy-140} ${cx+34} ${cy-124}Q${cx+72} ${cy-66} ${cx+122} ${cy-30}Q${cx+138} ${cy} ${cx+122} ${cy+30}Q${cx+72} ${cy+66} ${cx+34} ${cy+124}Q${cx} ${cy+140} ${cx-34} ${cy+124}Q${cx-72} ${cy+66} ${cx-122} ${cy+30}Q${cx-138} ${cy} ${cx-122} ${cy-30}Q${cx-72} ${cy-66} ${cx-34} ${cy-124}Z`;
  h+=`<path d="${isl}" fill="#000" opacity=".22"/>`+seam(isl)+`<path d="M${cx+152} ${cy-62}V${cy-48}H${cx+134}M${cx+66} ${cy+84}H${cx+82}" fill="none" stroke="${FN}" stroke-width="2.6"/>`;
  // a key cap: dark pit, translucent cap lit from above
  const cap=(x,y,w,hh,r)=>`<rect x="${x-6}" y="${y-5}" width="${w+12}" height="${hh+12}" rx="${r+6}" fill="${PIT}"/><g class="cap"><rect x="${x}" y="${y}" width="${w}" height="${hh}" rx="${r}" fill="url(#t480-cap)"/><path d="M${x+r*.8} ${y+3.5}H${x+w-r*.8}" stroke="#fff" stroke-width="3" stroke-linecap="round" opacity=".55"/>`;
  // small moves so that neighbours don't touch (units)
  const FIT={PF:[0,-9,0,-4],'ATT/PRE':[0,7,0,-6],AT:[0,4,0,-6],CL:[16,0,-34,0],XIT:[16,0,-34,0],RIT:[16,0,-34,0]};
  for(const k of L.keys){ const f=FIT[k.name]||[0,0,0,0], x=u(k.x)+3+f[0],y=u(k.y)+2+f[1],w=u(k.w)-6+f[2],hh=u(k.h)-4+f[3],m=MAP[k.name], n=k.name.length, fs=Math.min(30,hh*.6,w/(n*.68+.55)), t=TILT[k.name]||0, oval=k.name==='FINE'||k.name==='SCAN';
    h+=`<g class="key${m?'':' nomap'}" data-k="${m||'X-'+k.name}" role="button" aria-label="${esc(k.name)}" transform="rotate(${t} ${(x+w/2).toFixed(1)} ${(y+hh/2).toFixed(1)})"><title>${esc(k.name)}${m?'':' (not tied to a panel code yet)'}</title>`+cap(x,y,w,hh,hh*(oval?.5:.36))+
      `<text x="${x+w/2}" y="${(y+hh/2+fs*.36).toFixed(1)}" font-size="${fs.toFixed(1)}" fill="${INK}" text-anchor="middle" font-weight="600">${esc(k.name)}</text></g></g>`; }
  const LY={'ANT 1/2':-5,'M.IN':-8,'M▸VFO':-6,'M/V':-1,SPLIT:-6}, LX={'ANT 1/2':4,NAR:3,'CW.T':6};
  for(const l of L.labels){ const w=['AF','SQL','MULTI','IF','SHIFT','TF-SET'].includes(l.t), tt=l.t==='4 DELAY'?'6 DELAY':l.t, z=l.t==='ANT 1/2'?16:LY[l.t]!=null?18:21, x=u(l.x)+(LX[l.t]||0), y=u(l.y)+(LY[l.t]??-3)+z*.35;
    h+=`<text x="${x}" y="${y.toFixed(1)}" font-size="${z}" fill="${w?MODEL:FN}" text-anchor="middle" font-weight="600"${l.t==='ANT 1/2'?` transform="rotate(12 ${x} ${y})"`:''}>${esc(tt)}</text>`; }
  for(const [x,y,w] of [[131,499,17],[1666,508,17]]) h+=`<path d="M${x-w} ${y}H${x+w}" stroke="${MODEL}" stroke-width="2.6"/><circle cx="${x}" cy="${y}" r="8.5" fill="none" stroke="${MODEL}" stroke-width="2.6"/><circle cx="${x}" cy="${y}" r="3.6" fill="${MODEL}"/>`;
  // power key and the band up/down keys
  const pw=L.power, px=u(pw.x), py=u(pw.y), pr=u(pw.r); h+=`<g class="key" data-k="POWER" role="button" aria-label="Power"><title>Power (hold)</title><circle cx="${px}" cy="${py+1}" r="${pr+7}" fill="${PIT}"/><g class="cap"><circle cx="${px}" cy="${py}" r="${pr}" fill="url(#t480-cap)"/>`+
    `<path d="M${px-9} ${py-8}A13 13 0 1 0 ${px+9} ${py-8}M${px} ${py-17}V${py}" fill="none" stroke="${INK}" stroke-width="4.6" stroke-linecap="round"/></g></g>`;
  L.updown.forEach((b,i)=>{ const x=u(b.x),y=u(b.y),w=u(b.w),hh=u(b.h),mx=x+w/2,my=y+hh/2,d=i?-1:1;
    h+=`<g class="key" data-k="${i?'UP':'DOWN'}" role="button" aria-label="Band ${i?'up':'down'}" transform="rotate(-4 ${mx} ${my})"><title>Band ${i?'up':'down'}</title>`+cap(x,y,w,hh,20)+
      `<path d="M${mx-19} ${my-7*d}L${mx} ${my+7*d}L${mx+19} ${my-7*d}" fill="none" stroke="${INK}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/></g></g>`; });
  // knobs: rubber ring with grip lobes, then the turning centre (.rot)
  const K=L.knobs, shadow=(x,y,r)=>`<ellipse cx="${x+4}" cy="${y+13}" rx="${r+5}" ry="${r+3}" fill="#000" opacity=".6" filter="url(#t480-soft)"/>`;
  { const X=u(K.main[0].x),Y=u(K.main[0].y),R=u(K.main[0].r),r=u(K.main[1].r); let w=''; const N=72;       // spun metal: thin wedges, bright where the light falls
    for(let i=0;i<N;i++){ const a=i/N*2*Math.PI,b=(i+1.15)/N*2*Math.PI, s=Math.pow(Math.abs(Math.cos(a-.55)),7)*.85+Math.pow(Math.abs(Math.cos(a-2.05)),16)*.35, dark=Math.pow(Math.abs(Math.sin(a-.55)),3)*.5;
      const d=`M${X} ${Y}L${(X+Math.sin(a)*r*.965).toFixed(1)} ${(Y-Math.cos(a)*r*.965).toFixed(1)}L${(X+Math.sin(b)*r*.965).toFixed(1)} ${(Y-Math.cos(b)*r*.965).toFixed(1)}Z`; w+=`<path d="${d}" fill="#fff" opacity="${(s*.75).toFixed(2)}"/><path d="${d}" fill="#000" opacity="${dark.toFixed(2)}"/>`; }
    h+=`<g class="knob" id="t480-main" data-knob="main"><title>Main dial: drag round or scroll</title>${shadow(X,Y,R)}<path d="${lobes(X,Y,R,12,13)}" fill="url(#t480-rub)" stroke="#000" stroke-width="3"/><path d="${lobes(X,Y,R-13,12,9)}" fill="none" stroke="#fff" stroke-width="2" opacity=".13"/><circle cx="${X}" cy="${Y}" r="${r+7}" fill="#000"/><circle cx="${X}" cy="${Y}" r="${r}" fill="url(#t480-metal)"/><g pointer-events="none">${w}</g>`+
      `<g class="rot"><circle cx="${X}" cy="${Y}" r="${r}" fill="#000" opacity="0"/><circle cx="${X}" cy="${Y-84}" r="60" fill="${TRIMD}"/><circle cx="${X}" cy="${Y-84}" r="60" fill="url(#t480-dimple)" stroke="#fff" stroke-opacity=".35" stroke-width="1.6"/></g></g>`; }
  const knob=(id,o,i,title)=>{ const X=u(o.x),Y=u(o.y),R=u(o.r),r=u(i.r)+5; return `<g class="knob" id="t480-${id}" data-knob="${id}"><title>${title}</title>${shadow(X,Y,R)}<path d="${lobes(X,Y,R,8,9)}" fill="url(#t480-rub)" stroke="#000" stroke-width="3"/><path d="${lobes(X,Y,R-10,8,7)}" fill="none" stroke="#fff" stroke-width="1.8" opacity=".14"/>`+
      `<path d="M${X} ${Y-R+4}V${Y-R+20}" stroke="${MARK}" stroke-width="4" opacity=".8"/><circle cx="${X}" cy="${Y+2}" r="${r+9}" fill="#000" opacity=".75"/><g class="rot"><path d="${lobes(X,Y,r+5,24,3.5)}" fill="url(#t480-rub)" stroke="#000" stroke-width="1.5"/><circle cx="${X}" cy="${Y}" r="${r-8}" fill="${CASED}" stroke="#fff" stroke-opacity=".16" stroke-width="1.6"/><path d="M${X} ${Y-r+2}V${Y-12}" stroke="${MARK}" stroke-width="5.5" stroke-linecap="round"/></g></g>`; };
  h+=knob('af',K.afsql[0],K.afsql[1],'AF (volume): drag or scroll the centre. Outer ring: SQL')+knob('multi',K.multi[0],K.multi[1],'MULTI/CH: drag or scroll the centre. Outer ring: IF SHIFT')+knob('rit',K.rit[0],K.rit[1],'RIT/XIT knob: drag or scroll (works with RIT or XIT on)');
  h+=`<rect x="966" y="394" width="36" height="17" rx="8.5" fill="#000" transform="rotate(12 984 402)"/><rect id="t480-led" x="970" y="397" width="28" height="11" rx="5.5" class="led" transform="rotate(12 984 402)"/>`;
  box.innerHTML=THEME.attr(`<svg id="radio" viewBox="0 0 ${W} ${H}" xmlns="http://www.w3.org/2000/svg" font-family="'Helvetica Neue',Arial,'Liberation Sans',sans-serif" role="application" aria-label="TS-480 control panel"><defs>${defs}</defs>${h}</svg>`);
  svg=box.firstChild; wire(); }
function wire(){ const pt=e=>{ const r=svg.getBoundingClientRect(); return [(e.clientX-r.left)*W/r.width,(e.clientY-r.top)*H/r.height]; };
  svg.addEventListener('pointerdown',e=>{ const k=e.target.closest('.key'); if(!k) return; e.preventDefault(); k.classList.add('dn'); const n=k.dataset.k;
    if(n==='POWER') post({t:'power',down:true}); else post({t:'key',k:n,down:true});
    const up=()=>{ k.classList.remove('dn'); if(n==='POWER') post({t:'power',down:false}); else post({t:'key',k:n,down:false}); removeEventListener('pointerup',up); removeEventListener('pointercancel',up); };
    addEventListener('pointerup',up); addEventListener('pointercancel',up); });
  let ifs=512, sql=0; const turn=(id,steps,ring)=>{ if(ring&&id==='multi'){ ifs=Math.max(0,Math.min(1023,ifs+steps*16)); post({t:'pot',k:'IFSHIFT',v:ifs}); return; } if(ring&&id==='af'){ sql=Math.max(0,Math.min(255,sql+steps*8)); post({t:'sql',v:sql}); return; } if(id==='main') post({t:'encoder',steps}); else if(id==='multi') post({t:'knob',steps}); else if(id==='rit') post({t:'rit',steps}); else if(id==='af'){ vol=Math.max(0,Math.min(200,vol+steps*4)); post({t:'volume',v:vol}); rot.af=vol*1.35-135; } rot[id]=(rot[id]||0)+(id==='af'?0:steps*(id==='main'?0.72:15)); spin(id); };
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
// menu 00-60 short labels: our own words after the instruction manual's menu list. The main CPU does not send menu text (field '<' blank in menu mode, measured);
// on the radio the panel's own program (not in the updater) presumably draws it. Value ranges by CAT EX (tools/menu_range.py, V1.02 = V1.07, SAT = HX).
const MENUS=["DIMMER","KEY LITE","AUTO MD","DIAL ADJ","MULTI ST","ROUND","AM BC ST","MCH EDIT","SLOW SCN","SLOW WID","SCAN HLD","SCAN RES","BEEP LVL","SIDETONE","VGS PLAY","VGS ANN","VGS SPD","CW F SSB","RX EQ","TX EQ","TX FIL W","PWR CTRL","TOT","TX FREQ","TUNE PWR","AT HOLD","AT IN RX","EXT AT","LIN HF","LIN 50","VGS REC","VGS RPT","RPT TIME","KEY PRIO","CW PITCH","CW WEIGH","CW REV","BUG KEY","PADDLE","SSB CW","CW TUNE","FSK SHFT","FSK POL","FSK TONE","FM MIC","DATA FIL","DATA IN","DATA OUT","PF KEY","MIC PF1","MIC PF2","MIC PF3","MIC PF4","SPLIT TX","SPLIT WR","TX INHIB","COM BAUD","DTS POL","BUSY LO","APO","VOX SRC"];
// SWR meter count -> SWR (the firmware's table at 0x28C7C, V1.07: count = thresholds passed by 256 x SWR; 10 = reflected >= forward)
const SWRT=['-','1.0','1.3','1.6','1.8','2.0','2.3','2.6','4','8','>12'];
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
  const menu=str('2').trim()==='E'&&/^\d\d$/.test(str(':'));   // menu mode (MENU = 'G', measured): field ':' = menu number, '4' = value, '2' = 'E'
  const v=svg.getElementById('t480-vfo'); v.textContent=menu?'MENU '+str(':'):str(':').trim()?'M.CH '+str(':').trim():(d===0x82?'VFO B':d?'VFO A':''); on('t480-vfo',v.textContent);
  const s=svg.getElementById('t480-sub'); s.textContent=menu?(MENUS[+str(':')]||''):str('<').trim(); on('t480-sub',s.textContent);
  mc=parseInt(str('=').slice(0,2),10)||0; meter(mc);
  // second meter (MTR, field '>' 71/72/73, measured; 72 only with PROC on): last two digits of '='. 71 = ALC (A/D AYC at switch state 2, measured), 72 = COMP, 73 = SWR (provisional)
  const m2=svg.getElementById('t480-m2'), ms=({'71':'ALC','72':'COMP','73':'SWR'})[str('>').trim()]; const m2c=parseInt(str('=').slice(2,4),10)||0; m2.textContent=txs&&ms?ms+' '+(ms==='SWR'?SWRT[Math.max(0,Math.min(10,m2c))]:m2c):''; on('t480-m2',m2.textContent);
  const fn=svg.getElementById('t480-fn'), fl=str('2'), fv=parseInt(str('4'),16)||0;   // field '4' = 2 hex digits (PWR 64 = 100 W, MIC 32 = 50; menu value)
  fn.textContent=menu?String(fv):/^[A-Z]$/.test(fl.trim())?({Q:'PWR',N:'MIC'}[fl.trim()]||fl.trim())+' '+fv:''; on('t480-fn',fn.textContent); }
// meter field '=' (measured): 2 digits meter count 0..20 (receive: S-meter, S9 = 11; transmit: power) + 2 digits of the second meter. The count -> bar mapping
// below is ours (S9 on the bar under the '9' of the scale, 20 = the last bar); the real panel CPU's own mapping is not known.
// Transmit: the firmware's power count is 0..7 (its table has 7 points: measured); with our power adjustment stand-in count 2 = a tenth, 4 = half, 7 = full power,
// drawn on the PWR scale under 10 / 50 / 100 W (bars 4 / 12 / 21; ours).
let mc=0,txs=false; const PWRB=[0,1,4,8,12,15,18,21];
function meter(c){ const n=txs?PWRB[Math.max(0,Math.min(7,c))]:(c=Math.max(0,Math.min(20,c)),c<=11?Math.round(c*13/11):Math.round(13+(c-11)*17/9)); for(let i=0;i<30;i++) on('t480-b'+i,i<n); }
function led(tx){ const e=svg&&svg.getElementById('t480-led'); if(e){ e.classList.toggle('r',!!tx); } if(!!tx!==txs){ txs=!!tx; if(svg) meter(mc); } }
function lit(onoff){ if(svg) svg.getElementById('t480-lcdink').style.opacity=onoff?1:.0; }
return {build,show,led,lit,MAP}; })();
