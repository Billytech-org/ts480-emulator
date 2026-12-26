// Themes (same ids and names on every radio of the site; scheme taken over from our TS-2000 emulator): every themable colour of the drawing is a CSS variable whose fallback is today's colour, so the look "Like the radio"
// sets no variable at all. A theme gives one colour per group; each shade of that group follows it, keeping its lightness step.
// The choice and the operator's own colours stay in this browser (localStorage), nothing is sent anywhere.
const THEME=(()=>{
// group: [name in the Colours panel, the group's base colour in the drawing]
const G={case:['Body and knobs','#2b2d30'],deck:['Display frame','#0c0d0e'],key:['Keys','#b7c4cf'],ink:['Main legends','#1b2126'],fn:['Second legends','#e2863c'],
  trim:['Main dial','#8d9096'],mark:['Knob marks','#e9e9ee'],model:['Model name','#c9ccd1'],plate:['Key pits','#0a0b0c'],lcd:['Display light','#fbc02f'],lcdink:['Display ink','#20120a'],page:['Page','#16181b']};
const LIST=[
 {id:'radio',name:'Like the radio'},
 {id:'franken',name:'FrankenVerter',vars:{case:'#17191c',deck:'#101214',key:'#1a1d21',ink:'#fb923c',fn:'#2dd4bf',trim:'#5b6068',mark:'#2dd4bf',model:'#f97316',plate:'#0f766e',lcd:'#0b1214',lcdink:'#2dd4bf',page:'#08090a'}},
 {id:'franken-real',name:'FrankenVerter colours',vars:{case:'#17191c',deck:'#101214',key:'#1a1d21',ink:'#fb923c',fn:'#2dd4bf',trim:'#5b6068',mark:'#2dd4bf',model:'#f97316',plate:'#0f766e'}},
 {id:'night',name:'Night red',vars:{case:'#140c0c',deck:'#0d0808',key:'#170c0c',ink:'#e5383b',fn:'#a4161a',trim:'#3a1414',mark:'#e5383b',model:'#ba181b',plate:'#660708',lcd:'#1c0404',lcdink:'#e5383b',page:'#050202'}},
 {id:'olive',name:'Olive',vars:{case:'#4b5239',deck:'#33382a',key:'#22251c',ink:'#f1efdc',fn:'#e0b04a',trim:'#8c8a63',mark:'#e0b04a',model:'#d9d6b0',plate:'#6b7a3a',lcd:'#c3cc88',lcdink:'#1f2410'}},
 {id:'sand',name:'Sand',vars:{case:'#b39a72',deck:'#7e6a4b',key:'#3a3226',ink:'#fff7e6',fn:'#ffc861',trim:'#5c4d36',mark:'#c8431f',model:'#f6e7c8',plate:'#8a5a3c'}},
 {id:'arctic',name:'Arctic white',vars:{case:'#d3d7db',deck:'#b4bac0',key:'#f1f3f5',ink:'#1b1f24',fn:'#1769aa',trim:'#7d8790',mark:'#d8372a',model:'#2a3036',plate:'#1769aa',lcd:'#cfe3f2',lcdink:'#0d2233'}},
 {id:'hiviz',name:'Rescue orange',vars:{case:'#d9591c',deck:'#2a2523',key:'#171514',ink:'#ffffff',fn:'#ffb347',trim:'#d9591c',mark:'#ffffff',model:'#ffb347',plate:'#3a6ea5'}}];
const seen=new Map(), KEY='ts480-theme';
// a colour of group g that is `hex` in the drawing of the real radio
function v(g,hex){ hex=hex.toLowerCase(); const n=`--${g}-${hex.slice(1)}`; seen.set(n,[g,hex]); return `var(${n},${hex})`; }
// SVG presentation attributes cannot hold var(): move such colours into one style attribute per element
const attr=s=>s.replace(/<[a-zA-Z][^>]*>/g,t=>{ const p=[]; t=t.replace(/\s(fill|stroke|stop-color)="(var\([^"]*\))"/g,(_,k,x)=>{ p.push(k+':'+x); return ''; }); return p.length?t.replace(/^<([a-zA-Z]+)/,`<$1 style="${p.join(';')}"`):t; });
for(const h of ['#3a3f45','#16181b','#0b0c0e']) v('page',h);   // the page background in style.css
const rgb=h=>[1,3,5].map(i=>parseInt(h.substr(i,2),16)), hx=a=>'#'+a.map(x=>Math.round(Math.max(0,Math.min(255,x))).toString(16).padStart(2,'0')).join('');
// keep the lightness step between `hex` and the base: towards white or black by the same share of the way
function derive(hex,base,want){ const a=rgb(hex),b=rgb(base),w=rgb(want),la=(a[0]+a[1]+a[2])/3,lb=(b[0]+b[1]+b[2])/3;
  const f=la>=lb?(lb>=255?0:(la-lb)/(255-lb)):(lb<=0?0:(la-lb)/lb); return hx(w.map(x=>f>=0?x+(255-x)*f:x*(1+f))); }
let cur={id:'radio',vars:{}};
function apply(t,own){ const root=document.documentElement.style, want={}; for(const g in G) want[g]=((own||{})[g]||(t.vars||{})[g]||G[g][1]).toLowerCase();
  for(const [n,[g,hex]] of seen){ if(want[g]===G[g][1]) root.removeProperty(n); else root.setProperty(n,derive(hex,G[g][1],want[g])); }
  document.body.dataset.theme=t.id; return want; }
function set(id,own){ const t=LIST.find(x=>x.id===id)||LIST[0]; cur={id:t.id,vars:own||{}}; const want=apply(t,cur.vars); try { localStorage.setItem(KEY,JSON.stringify(cur)); } catch {}
  const sel=document.getElementById('theme'); if(sel) sel.value=t.id; panel(want); }
function panel(want){ const box=document.getElementById('theme-colors'); if(!box) return; box.textContent='';
  for(const g in G){ const l=document.createElement('label'),i=document.createElement('input'); i.type='color'; i.value=want[g]; i.dataset.g=g;
    i.oninput=()=>{ cur.vars[g]=i.value; apply(LIST.find(x=>x.id===cur.id)||LIST[0],cur.vars); try { localStorage.setItem(KEY,JSON.stringify(cur)); } catch {} }; l.append(i,' '+G[g][0]); box.append(l); }
  const b=document.createElement('button'); b.textContent='Reset colours'; b.id='theme-reset'; b.onclick=()=>set(cur.id,{}); box.append(b); }
function init(){ const sel=document.getElementById('theme'); if(sel){ for(const t of LIST) sel.append(new Option(t.name,t.id)); sel.onchange=()=>set(sel.value,{}); }
  const ed=document.getElementById('theme-edit'); if(ed) ed.onclick=()=>{ const box=document.getElementById('theme-colors'); box.hidden=!box.hidden; ed.classList.toggle('on',!box.hidden); };
  let c={}; try { c=JSON.parse(localStorage.getItem(KEY)||'{}')||{}; } catch {} set(c.id||'radio',c.vars||{}); }
return {v,attr,init,set,derive,LIST,G,get current(){ return cur; },seen}; })();
