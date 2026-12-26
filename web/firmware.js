// Finds the TS-480 main-CPU firmware inside a file the user picks. Everything happens on the user's own machine; nothing is uploaded.
// Accepts: Kenwood's updater .zip, the updater .exe, the older LHA self-extracting .exe (V1.02, V1.03), or a plain 256 KB image.
// importUpdater(ArrayBuffer|File) -> Promise<{model, version, kind, image}>. One firmware serves both TS-480SAT and TS-480HX.
const FW=(()=>{
// 16-bit byte sums from Kenwood's public revision history. A match proves the image is complete and unmodified.
const KNOWN={0x459A:'1.00',0x7CC0:'1.01',0x4F70:'1.02',0x5495:'1.03',0x77DA:'1.04',0xC25A:'1.05',0x0F93:'1.06',0x996F:'1.07'};
const SIZE=0x40000, u16=(b,o)=>b[o]|b[o+1]<<8, u32=(b,o)=>(b[o]|b[o+1]<<8|b[o+2]<<16|b[o+3]<<24)>>>0;
const sum=b=>{ let s=0; for(let i=0;i<b.length;i++) s+=b[i]; return s&0xffff; };
// raw deflate decoder (RFC 1951). Throws on bad data. Returns {data, used}
function inflate(b,p=0,end=b.length){ let bit=0,n=0,out=new Uint8Array(65536),o=0; const need=k=>{ while(n<k){ if(p>=end+4) throw Error('deflate: out of data'); bit|=(p<end?b[p]:0)<<n; p++; n+=8; } }, get=k=>{ if(!k) return 0; need(k); const v=bit&((1<<k)-1); bit>>>=k; n-=k; return v; };
  const put=v=>{ if(o===out.length){ const q=new Uint8Array(o*2); q.set(out); out=q; } out[o++]=v; };
  const tree=l=>{ const c=new Uint16Array(16),f=new Uint16Array(16),s=new Uint16Array(l.length); for(const x of l) c[x]++; c[0]=0; for(let i=1;i<16;i++) f[i]=f[i-1]+c[i-1]; l.forEach((x,i)=>{ if(x) s[f[x]++]=i; }); return {c,s}; };
  const sym=t=>{ let code=0,first=0,idx=0; for(let l=1;l<16;l++){ code|=get(1); const c=t.c[l]; if(code-c<first) return t.s[idx+code-first]; idx+=c; first=(first+c)<<1; code<<=1; } throw Error('deflate: bad code'); };
  const LB=[3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258],LE=[0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0],DB=[1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577],DE=[0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13];
  let last; do { last=get(1); const type=get(2);
    if(type===0){ p-=n>>3; bit=n=0; const l=u16(b,p); if((l^u16(b,p+2))!==0xffff) throw Error('deflate: stored block'); p+=4; if(p+l>end) throw Error('deflate: out of data'); for(let i=0;i<l;i++) put(b[p++]); continue; }
    if(type===3) throw Error('deflate: block type'); let lt,dt;
    if(type===1){ lt=tree([...Array(288).keys()].map(i=>i<144?8:i<256?9:i<280?7:8)); dt=tree(Array(30).fill(5)); }
    else { const hl=get(5)+257,hd=get(5)+1,hc=get(4)+4,cl=Array(19).fill(0); [16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15].slice(0,hc).forEach(i=>cl[i]=get(3)); const ct=tree(cl),l=[]; while(l.length<hl+hd){ const s=sym(ct); if(s<16) l.push(s); else { const v=s===16?l[l.length-1]:0; if(v===undefined) throw Error('deflate: lengths'); let r=s===16?3+get(2):s===17?3+get(3):11+get(7); while(r--) l.push(v); } } lt=tree(l.slice(0,hl)); dt=tree(l.slice(hl,hl+hd)); }
    for(;;){ const s=sym(lt); if(s<256) put(s); else if(s===256) break; else { if(s>285) throw Error('deflate: length'); const len=LB[s-257]+get(LE[s-257]),d=sym(dt); if(d>29) throw Error('deflate: distance'); const dist=DB[d]+get(DE[d]); if(dist>o) throw Error('deflate: distance'); for(let i=0;i<len;i++) put(out[o-dist]); } }
  } while(!last); return {data:out.slice(0,o),used:p-(n>>3)}; }
// LHA -lh5- decoder (static Huffman blocks, 8 KB window), written from the published LHA format description.
function lh5(b,p,end,size){ const out=new Uint8Array(size); let o=0,bit=0,n=0;
  const get=k=>{ let v=0; while(k--){ if(n===0){ bit=p<end?b[p]:0; p++; n=8; } n--; v=v<<1|(bit>>n&1); } return v; };
  const tree=l=>{ const c=new Uint16Array(17),f=new Uint16Array(17),s=new Uint16Array(l.length); let one=-1,cnt=0; l.forEach((x,i)=>{ if(x){ c[x]++; cnt++; one=i; } }); for(let i=1;i<17;i++) f[i]=f[i-1]+c[i-1]; l.forEach((x,i)=>{ if(x) s[f[x]++]=i; }); return {c,s,one:cnt===1?one:-1}; };
  const sym=t=>{ if(t.fixed!==undefined) return t.fixed; let code=0,first=0,idx=0; for(let l=1;l<17;l++){ code|=get(1); const c=t.c[l]; if(code-c<first) return t.s[idx+code-first]; idx+=c; first=(first+c)<<1; code<<=1; } throw Error('LHA: bad code'); };
  const pt=(nn,nb,sp)=>{ const k=get(nb); if(k===0) return {fixed:get(nb)}; if(k>nn) throw Error('LHA: table'); const l=new Array(nn).fill(0); let i=0; while(i<k){ let c=get(3); if(c===7) while(get(1)) c++; l[i++]=c; if(i===sp){ let z=get(2); while(z--&&i<nn) l[i++]=0; } } return tree(l); };
  while(o<size){ let blk=get(16); const t=pt(19,5,3); let ct; const k=get(9);
    if(k===0) ct={fixed:get(9)}; else { const l=new Array(510).fill(0); let i=0; while(i<k){ let c=sym(t); if(c<=2){ c=c===0?1:c===1?get(4)+3:get(9)+20; while(c--&&i<510) l[i++]=0; } else l[i++]=c-2; } ct=tree(l); }
    const pp=pt(14,4,-1);
    while(blk--&&o<size){ const c=sym(ct); if(c<256){ out[o++]=c; continue; } const len=c-253; let j=sym(pp); if(j) j=(1<<(j-1))+get(j-1); const d=j+1; if(d>o) throw Error('LHA: distance'); for(let i=0;i<len&&o<size;i++,o++) out[o]=out[o-d]; } }
  return out; }
function* lha(b){ for(let i=2;i+20<b.length;i++){ if(b[i]!==45||b[i+1]!==108||b[i+2]!==104||b[i+4]!==45||b[i-2+20]!==2) continue; const h=i-2,hs=u16(b,h),ps=u32(b,h+7),os=u32(b,h+11),m=b[i+3];
    if(hs<26||os>64e6||h+hs+ps>b.length) continue; const d=b.subarray(h+hs,h+hs+ps); if(m===48) yield d.slice(); else if(m===53) yield lh5(b,h+hs,h+hs+ps,os); } }
const cat=a=>{ const r=new Uint8Array(a.reduce((n,x)=>n+x.length,0)); let o=0; for(const x of a){ r.set(x,o); o+=x.length; } return r; };
// plain image: reset vector 0x000200, the next 15 vectors unused (FF)
function plain(b,any){ for(let i=0;i+SIZE<=b.length;i++){ if(b[i]||b[i+1]||b[i+2]!==2||b[i+3]) continue; let k=4; while(k<64&&b[i+k]===255) k++; if(k<64) continue; const r=b.slice(i,i+SIZE),s=sum(r),v=KNOWN[s]; if(v) return {image:r,version:v,sum:s,kind:'stock'}; if(any) return {image:r,version:'unknown',sum:s,kind:'modified'}; } return null; }
function* zip(b){ let e=b.length-22; while(e>=0&&u32(b,e)!==0x06054b50) e--; if(e<0) return; let p=u32(b,e+16); for(let i=u16(b,e+10);i--&&u32(b,p)===0x02014b50;){ const m=u16(b,p+10),cs=u32(b,p+20),us=u32(b,p+24),nl=u16(b,p+28),h=u32(b,p+42),name=String.fromCharCode(...b.subarray(p+46,p+46+nl)); p+=46+nl+u16(b,p+30)+u16(b,p+32); if(us>64e6) continue; const s=h+30+u16(b,h+26)+u16(b,h+28); if(m===0) yield [name,b.slice(s,s+cs)]; else if(m===8) yield [name,inflate(b,s,s+cs).data]; } }
function extract(b,depth=0){ if(b.length>64e6) throw Error('That file is too big to be a TS-480 updater.');
  let r=plain(b); if(r) return r;
  if(u32(b,0)===0x04034b50&&depth<2){ for(const [,d] of zip(b)) if((r=extract(d,depth+1))) return r; return null; }
  if(b[0]===77&&b[1]===90&&depth<2) for(const d of lha(b)) if(d.length>=SIZE&&(r=extract(d,depth+1))) return r;
  return depth?null:plain(b,true); }
async function importUpdater(f){ const b=new Uint8Array(f instanceof ArrayBuffer?f:await f.arrayBuffer());
  let r; try { r=extract(b); } catch(e){ throw Error('This file could not be unpacked ('+e.message+'). Pick the TS-480 updater from Kenwood (.zip or .exe) or a 256 KB image.'); }
  if(!r) throw Error('No TS-480 main-CPU firmware was found in this file. Pick the TS-480 updater from Kenwood (.zip or .exe) or a 256 KB image.');
  return {model:'TS-480',version:r.version,kind:r.kind,sum:r.sum,image:r.image}; }
return {importUpdater,extract,sum,KNOWN,inflate,lh5}; })();
const importUpdater=FW.importUpdater;
if(typeof module!=='undefined') module.exports=FW;
