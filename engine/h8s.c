/* H8S/2600 interpreter, written from the instruction-set definition. Advanced mode, big-endian. */
#include "h8s.h"
#include <string.h>
Cpu cpu; int intm2;
#define ER cpu.er
#define CCR cpu.ccr
static inline u8 g8(int r){ u32 v=ER[r&7]; return r&8 ? v : v>>8; }
static inline void p8(int r,u8 x){ u32*p=&ER[r&7]; if(r&8)*p=(*p&~0xffu)|x; else *p=(*p&~0xff00u)|((u32)x<<8); }
static inline u16 g16(int r){ return r&8 ? ER[r&7]>>16 : ER[r&7]; }
static inline void p16(int r,u16 x){ u32*p=&ER[r&7]; if(r&8)*p=(*p&0xffff)|((u32)x<<16); else *p=(*p&0xffff0000u)|x; }
static inline u16 fetch(void){ u32 a=cpu.pc&0xffffff; cpu.pc=a+2; cpu.cyc++; if(a<0x3ffff) return rom[a]<<8|rom[a+1]; return rd16(a); }
static inline u32 fetch32(void){ u32 h=fetch(); return h<<16|fetch(); }
#define A24(x) ((x)&0xffffff)
static u32 rd32(u32 a){ u32 h=rd16(a); return h<<16|rd16(a+2); }
static void wr32(u32 a,u32 v){ wr16(a,v>>16); wr16(a+2,v); }
static void push16(u16 v){ ER[7]-=2; wr16(A24(ER[7]),v); }
static void push32(u32 v){ ER[7]-=4; wr32(A24(ER[7]),v); }
static u32 pop32(void){ u32 v=rd32(A24(ER[7])); ER[7]+=4; return v; }
static inline void setf(int m,int v){ if(v)CCR|=m; else CCR&=~m; }
/* size: 0=B 1=W 2=L */
static const u32 MSK[3]={0xff,0xffff,0xffffffffu}, SGN[3]={0x80,0x8000,0x80000000u}, HB[3]={0x10,0x1000,0x10000000u};
static inline void nz(int s,u32 v){ CCR&=~(NF|ZF|VF); if(!(v&MSK[s]))CCR|=ZF; if(v&SGN[s])CCR|=NF; }
static inline u32 add(int s,u32 a,u32 b){ u32 r=(a+b)&MSK[s]; u32 c=(a&b)|((a|b)&~r); u8 f=CCR&~(HF|NF|ZF|VF|CF);
  if(c&(HB[s]>>1))f|=HF; if(c&SGN[s])f|=CF; if(~(a^b)&(a^r)&SGN[s])f|=VF; if(!r)f|=ZF; if(r&SGN[s])f|=NF; CCR=f; return r; }
static inline u32 sub(int s,u32 a,u32 b){ u32 r=(a-b)&MSK[s]; u32 c=(~a&b)|((~a|b)&r); u8 f=CCR&~(HF|NF|ZF|VF|CF);
  if(c&(HB[s]>>1))f|=HF; if(c&SGN[s])f|=CF; if((a^b)&(a^r)&SGN[s])f|=VF; if(!r)f|=ZF; if(r&SGN[s])f|=NF; CCR=f; return r; }
static u8 addx(u8 a,u8 b){ int ci=CCR&CF; u32 r=a+b+ci; u8 f=CCR&~(HF|NF|VF|CF); if((a&15)+(b&15)+ci>15)f|=HF; if(r>255)f|=CF;
  if(~(a^b)&(a^r)&0x80)f|=VF; if(r&0xff)f&=~ZF; if(r&0x80)f|=NF; CCR=f; return r; }
static u8 subx(u8 a,u8 b){ int ci=CCR&CF; u32 r=a-b-ci; u8 f=CCR&~(HF|NF|VF|CF); if((a&15)<(b&15)+ci)f|=HF; if(a<b+ci)f|=CF;
  if((a^b)&(a^r)&0x80)f|=VF; if(r&0xff)f&=~ZF; if(r&0x80)f|=NF; CCR=f; return r; }
static inline u32 incr(int s,u32 a,int n){ u32 r=(a+n)&MSK[s]; int v = n>0 ? (!(a&SGN[s])&&(r&SGN[s])) : ((a&SGN[s])&&!(r&SGN[s])); nz(s,r); setf(VF,v); return r; }
static inline int cond(int c){ int C=CCR&1,V=CCR>>1&1,Z=CCR>>2&1,N=CCR>>3&1; switch(c){
  case 0:return 1;case 1:return 0;case 2:return !(C|Z);case 3:return C|Z;case 4:return !C;case 5:return C;case 6:return !Z;case 7:return Z;
  case 8:return !V;case 9:return V;case 10:return !N;case 11:return N;case 12:return !(N^V);case 13:return N^V;case 14:return !(Z|(N^V));default:return Z|(N^V);} }
/* shifts: op 0x10..0x13, code = high nibble of byte 2 */
static u32 shift(int op,int code,u32 v,int *sz){
  int s=code&3; s = s==3?2:s; *sz=s; int two=code>>2&1, alt=code>>3&1; v&=MSK[s]; u32 top=SGN[s]; int bits=8<<s;
  int C=CCR&CF, V=0;
  for(int i=0;i<=two;i++){ int o; switch(op){
    case 0x10: o=!!(v&top); v=(v<<1)&MSK[s]; if(alt && (!!(v&top))!=o) V=1; C=o; break;
    case 0x11: o=v&1; v = alt ? (v>>1)|(v&top) : v>>1; C=o; break;
    case 0x12: o=!!(v&top); v=((v<<1)|(alt?o:C))&MSK[s]; C=o; break;
    default:   o=v&1; v=(v>>1)|((alt?(u32)o:(u32)C)<<(bits-1)); C=o; break; } }
  nz(s,v); setf(CF,C); setf(VF,V); return v; }
/* bit operations on a value; returns 1 if value must be written back */
static int bitop(int hi,int n,int inv,u8*v){ u8 m=1<<n; int b=(*v&m)!=0; switch(hi){
  case 0x70: case 0x60: *v|=m; return 1;
  case 0x71: case 0x61: *v^=m; return 1;
  case 0x72: case 0x62: *v&=~m; return 1;
  case 0x73: case 0x63: setf(ZF,!b); return 0;
  case 0x67: b=(CCR&CF)^inv; *v = b? *v|m : *v&~m; return 1;
  case 0x74: setf(CF,(CCR&CF)|(b^inv)); return 0;
  case 0x75: setf(CF,(CCR&CF)^(b^inv)); return 0;
  case 0x76: setf(CF,(CCR&CF)&(b^inv)); return 0;
  case 0x77: setf(CF,b^inv); return 0; } return -1; }
static void bitmem(u32 a,u32 pc0){ u16 op=fetch(); int hi=op>>8, y=op>>4&15; u8 v=rd8(a); int n,inv=0;
  if(hi>=0x60&&hi<=0x63) n=g8(y)&7; else { n=y&7; inv=y>>3; }
  int r=bitop(hi,n,inv,&v); if(r<0) illegal(pc0,op); else if(r) wr8(a,v); cpu.cyc++; }
static inline u32 abs8(u8 a){ return 0xffff00|a; }
static inline u32 abs16(u16 a){ return a&0x8000 ? 0xff0000|a : a; }
static inline u32 alu_imm(int k,int s,u32 a,u32 b,int*w){ *w=1; u32 r; switch(k){
  case 0: nz(s,b); return b; case 1: return add(s,a,b); case 2: *w=0; return sub(s,a,b); case 3: return sub(s,a,b);
  case 4: r=a|b; break; case 5: r=a^b; break; case 6: r=a&b; break; default: *w=-1; return a; } nz(s,r); return r; }
/* generic MOV memory forms. s=size, op=second opcode word 0x68..0x6f family */
static void mov_mem(int s,int hi,int lo,u32 pc0){ int y=lo>>4, r=lo&15; u32 a; int store=y&8;
  int stp=1<<s;
  switch(hi){
    case 0x68: case 0x69: a=ER[y&7]; break;
    case 0x6a: case 0x6b: a = (y&2)? fetch32() : abs16(fetch()); if(y&5) { illegal(pc0,hi<<8|lo); return; } break;
    case 0x6c: case 0x6d: if(store){ ER[y&7]-=stp; a=ER[y&7]; } else { a=ER[y&7]; ER[y&7]+=stp; } cpu.cyc++; break;
    default: /*6e 6f*/ a=ER[y&7]+(s32)(s16)fetch(); break; }
  a=A24(a);
  if(store){ u32 v = s==0?g8(r): s==1?g16(r):ER[r&7]; nz(s,v); if(s==0)wr8(a,v); else if(s==1)wr16(a,v); else wr32(a,v); }
  else { u32 v = s==0?rd8(a): s==1?rd16(a):rd32(a); nz(s,v); if(s==0)p8(r,v); else if(s==1)p16(r,v); else ER[r&7]=v; } }
static void mov_d32(int s,int lo1,u32 pc0){ u16 op=fetch(); u32 d=fetch32(); u32 a=A24(ER[lo1>>4&7]+d); int store=op&0x80, r=op&15;
  int h=op>>8; if(h==0x6a) s=0; else if(h!=0x6b){ illegal(pc0,op); return; }
  if(store){ u32 v= s==0?g8(r):s==1?g16(r):ER[r&7]; nz(s,v); if(s==0)wr8(a,v); else if(s==1)wr16(a,v); else wr32(a,v); }
  else { u32 v= s==0?rd8(a):s==1?rd16(a):rd32(a); nz(s,v); if(s==0)p8(r,v); else if(s==1)p16(r,v); else ER[r&7]=v; } }
void h8s_reset(void){ memset(&cpu,0,sizeof cpu); cpu.ccr=IF_; cpu.exr=0x7f; cpu.pc=(rom[0]<<24|rom[1]<<16|rom[2]<<8|rom[3])&0xffffff; }
void h8s_exception(int vec,int level){ cpu.sleeping=0; push32((u32)CCR<<24|A24(cpu.pc)); if(intm2){ push16(cpu.exr<<8|cpu.exr); if(level>=0) cpu.exr=(cpu.exr&0x78)|level; else {} cpu.exr&=0x7f; }
  if(!intm2||level<0) CCR|=IF_; cpu.pc=A24(rd32(vec*4)); cpu.cyc+=6; }
static void op01(int lo,u32 pc0){
  if(lo==0x80){ cpu.sleeping=1; return; }
  if(lo==0xa0){ cpu.mach=cpu.macl=0; return; }
  u16 op=fetch(); int hi=op>>8, b=op&0xff, y=b>>4, r=b&15;
  switch(lo){
  case 0x00: if(hi==0x78) mov_d32(2,b,pc0); else if(hi==0x69||hi==0x6b||hi==0x6d||hi==0x6f) mov_mem(2,hi,b,pc0); else illegal(pc0,op); return;
  case 0x10: case 0x20: case 0x30: { int n=lo>>4; if(hi!=0x6d) break; if((b&0xf8)==0xf0){ for(int i=0;i<=n;i++) push32(ER[(r&7)+i]); } else if((b&0xf8)==0x70){ for(int i=0;i<=n;i++) ER[(r&7)-i]=pop32(); } else break; return; }
  case 0x40: case 0x41: { u8*cr=lo&1?&cpu.exr:&cpu.ccr;
    if(hi==4){*cr|=b;return;} if(hi==5){*cr^=b;return;} if(hi==6){*cr&=b;return;} if(hi==7){*cr=b;return;}
    u32 a; int st=b&0x80; if(hi==0x78){ op=fetch(); a=ER[y&7]+fetch32(); st=op&0x80; }
    else if(hi==0x69) a=ER[y&7]; else if(hi==0x6f) a=ER[y&7]+(s32)(s16)fetch(); else if(hi==0x6b) a=(y&2)?fetch32():abs16(fetch());
    else if(hi==0x6d){ if(st){ER[y&7]-=2;a=ER[y&7];}else{a=ER[y&7];ER[y&7]+=2;} } else break;
    a=A24(a); if(st) wr16(a,*cr<<8|*cr); else *cr=rd16(a)>>8; return; }
  case 0x60: if(hi==0x6d){ s16 p,q; p=rd16(A24(ER[y&7])); ER[y&7]+=2; q=rd16(A24(ER[r&7])); ER[r&7]+=2; s64 m=((s64)(s32)(cpu.mach<<22)>>22<<32|cpu.macl)+(s64)p*q; cpu.macl=m; cpu.mach=(m>>32)&0x3ff; return; } break;
  case 0xc0: if(hi==0x50){ s32 v=(s8)g8(y)*(s8)g16(r); p16(r,v); setf(ZF,!(v&0xffff)); setf(NF,v<0); cpu.cyc+=3; return; }
             if(hi==0x52){ s32 v=(s16)g16(y)*(s16)ER[r&7]; ER[r&7]=v; setf(ZF,!v); setf(NF,v<0); cpu.cyc+=4; return; } break;
  case 0xd0: if(hi==0x51){ s8 d=g8(y); s16 n=g16(r); setf(ZF,d==0); setf(NF,(d<0)!=(n<0)); if(d){ setf(NF,n/d<0); p16(r,(u8)(n/d)|(u8)(n%d)<<8); }   /* N = quotient negative (manual; GNU sim agrees; as DIVXS.W) */ cpu.cyc+=12; return; }
             if(hi==0x53){ s16 d=g16(y); s32 n=ER[r&7]; setf(ZF,d==0); setf(NF,(d<0)!=(n<0)); if(d){ s64 q=(s64)n/d,m=(s64)n%d; setf(NF,q<0); ER[r&7]=(u32)(u16)m<<16|(u16)q; } cpu.cyc+=20; return; } break;
  case 0xe0: if(hi==0x7b&&r==0xc){ u32 a=A24(ER[y&7]); u8 v=rd8(a); nz(0,v); wr8(a,v|0x80); return; } break;
  case 0xf0: { u32 v; if(hi==0x64) v=ER[r&7]|ER[y&7]; else if(hi==0x65) v=ER[r&7]^ER[y&7]; else if(hi==0x66) v=ER[r&7]&ER[y&7]; else break; ER[r&7]=v; nz(2,v); return; } }
  illegal(pc0,op); }
void h8s_step(void){
  u32 pc0=cpu.pc; u16 op=fetch(); int hi=op>>8, lo=op&0xff, y=lo>>4, r=lo&15; u32 v; int w;
  if(hi>=0x80){ u8 a=g8(hi&15); switch(hi>>4){ case 8: p8(hi&15,add(0,a,lo)); break; case 9: p8(hi&15,addx(a,lo)); break; case 10: sub(0,a,lo); break; case 11: p8(hi&15,subx(a,lo)); break;
    case 12: a|=lo; nz(0,a); p8(hi&15,a); break; case 13: a^=lo; nz(0,a); p8(hi&15,a); break; case 14: a&=lo; nz(0,a); p8(hi&15,a); break; default: nz(0,lo); p8(hi&15,lo); } return; }
  switch(hi){
  case 0x00: if(lo) goto bad; return;
  case 0x01: op01(lo,pc0); return;
  case 0x02: if(y==0)p8(r,CCR); else if(y==1)p8(r,cpu.exr); else if(y==2)ER[r&7]=(s32)(cpu.mach<<22)>>22; else if(y==3)ER[r&7]=cpu.macl; else goto bad; return;
  case 0x03: if(y==0)CCR=g8(r); else if(y==1)cpu.exr=g8(r); else if(y==2)cpu.mach=ER[r&7]&0x3ff; else if(y==3)cpu.macl=ER[r&7]; else goto bad; return;
  case 0x04: CCR|=lo; return; case 0x05: CCR^=lo; return; case 0x06: CCR&=lo; return; case 0x07: CCR=lo; return;
  case 0x08: p8(r,add(0,g8(r),g8(y))); return;
  case 0x09: p16(r,add(1,g16(r),g16(y))); return;
  case 0x0a: if(y==0) p8(r,incr(0,g8(r),1)); else if(y&8) ER[r&7]=add(2,ER[r&7],ER[y&7]); else goto bad; return;
  case 0x1a: if(y==0) p8(r,incr(0,g8(r),-1)); else if(y&8) ER[r&7]=sub(2,ER[r&7],ER[y&7]); else goto bad; return;
  case 0x0b: case 0x1b: { int g=hi==0x0b?1:-1; switch(y){ case 0: ER[r&7]+=g; return; case 8: ER[r&7]+=2*g; return; case 9: ER[r&7]+=4*g; return;
    case 5: p16(r,incr(1,g16(r),g)); return; case 13: p16(r,incr(1,g16(r),2*g)); return; case 7: ER[r&7]=incr(2,ER[r&7],g); return; case 15: ER[r&7]=incr(2,ER[r&7],2*g); return; } goto bad; }
  case 0x0c: v=g8(y); nz(0,v); p8(r,v); return;
  case 0x0d: v=g16(y); nz(1,v); p16(r,v); return;
  case 0x0e: p8(r,addx(g8(r),g8(y))); return;
  case 0x1e: p8(r,subx(g8(r),g8(y))); return;
  case 0x0f: if(y&8){ v=ER[y&7]; nz(2,v); ER[r&7]=v; return; } if(y) goto bad;
    { u8 a=g8(r); int c=CCR&CF; u8 k=0; if((a&15)>9||(CCR&HF))k=6; if(a>0x99||c){k|=0x60;c=1;} a+=k; nz(0,a); setf(CF,c); p8(r,a); return; }
  case 0x1f: if(y&8){ sub(2,ER[r&7],ER[y&7]); return; } if(y) goto bad;
    { u8 a=g8(r); u8 k=0; if(CCR&HF)k=6; if(CCR&CF)k|=0x60; a-=k; nz(0,a); p8(r,a); return; }
  case 0x10: case 0x11: case 0x12: case 0x13: { int s,c=y&3; if(c==2) goto bad; v = c==0?g8(r):c==1?g16(r):ER[r&7]; v=shift(hi,y,v,&s); if(s==0)p8(r,v); else if(s==1)p16(r,v); else ER[r&7]=v; return; }
  case 0x14: v=g8(r)|g8(y); nz(0,v); p8(r,v); return;
  case 0x15: v=g8(r)^g8(y); nz(0,v); p8(r,v); return;
  case 0x16: v=g8(r)&g8(y); nz(0,v); p8(r,v); return;
  case 0x17: switch(y){ case 0: v=~g8(r)&0xff; nz(0,v); p8(r,v); return; case 1: v=~g16(r)&0xffff; nz(1,v); p16(r,v); return; case 3: v=~ER[r&7]; nz(2,v); ER[r&7]=v; return;
    case 5: v=g16(r)&0xff; nz(1,v); p16(r,v); return; case 7: v=ER[r&7]&0xffff; nz(2,v); ER[r&7]=v; return;
    case 8: p8(r,sub(0,0,g8(r))); return; case 9: p16(r,sub(1,0,g16(r))); return; case 11: ER[r&7]=sub(2,0,ER[r&7]); return;
    case 13: v=(u16)(s16)(s8)g16(r); nz(1,v); p16(r,v); return; case 15: v=(s32)(s16)ER[r&7]; nz(2,v); ER[r&7]=v; return; } goto bad;
  case 0x18: p8(r,sub(0,g8(r),g8(y))); return;
  case 0x19: p16(r,sub(1,g16(r),g16(y))); return;
  case 0x1c: sub(0,g8(r),g8(y)); return;
  case 0x1d: sub(1,g16(r),g16(y)); return;
  case 0x50: v=(g16(r)&0xff)*g8(y); p16(r,v); cpu.cyc+=2; return;
  case 0x51: { u8 d=g8(y); u16 n=g16(r); setf(ZF,!d); setf(NF,d&0x80); if(d) p16(r,(u8)(n/d)|(u16)(u8)(n%d)<<8); cpu.cyc+=11; return; }
  case 0x52: ER[r&7]=(ER[r&7]&0xffff)*(u32)g16(y); cpu.cyc+=3; return;
  case 0x53: { u16 d=g16(y); u32 n=ER[r&7]; setf(ZF,!d); setf(NF,d&0x8000); if(d) ER[r&7]=(u32)(u16)(n%d)<<16|(u16)(n/d); cpu.cyc+=19; return; }
  case 0x54: if(lo!=0x70) goto bad; cpu.pc=A24(pop32()); cpu.cyc+=2; return;
  case 0x56: if(lo!=0x70) goto bad; if(intm2){ cpu.exr=rd16(A24(ER[7]))>>8; ER[7]+=2; } v=pop32(); CCR=v>>24; cpu.pc=A24(v); cpu.cyc+=2; return;
  case 0x57: h8s_exception(8+(y&3),-1); return;
  case 0x55: push32(cpu.pc); cpu.pc=A24(cpu.pc+(s8)lo); cpu.cyc++; return;
  case 0x5c: { s16 d=fetch(); push32(cpu.pc); cpu.pc=A24(cpu.pc+d); cpu.cyc++; return; }
  case 0x58: { s16 d=fetch(); if(cond(y)) cpu.pc=A24(cpu.pc+d); cpu.cyc++; return; }
  case 0x59: cpu.pc=A24(ER[y&7]); cpu.cyc++; return;
  case 0x5a: cpu.pc=(u32)lo<<16|fetch(); cpu.cyc++; return;
  case 0x5b: cpu.pc=A24(rd32(lo)); cpu.cyc+=2; return;
  case 0x5d: v=A24(ER[y&7]); push32(cpu.pc); cpu.pc=v; cpu.cyc++; return;
  case 0x5e: v=(u32)lo<<16|fetch(); push32(cpu.pc); cpu.pc=v; cpu.cyc++; return;
  case 0x5f: push32(cpu.pc); cpu.pc=A24(rd32(lo)); cpu.cyc+=2; return;
  case 0x60: case 0x61: case 0x62: case 0x63: { u8 b=g8(r); if(bitop(hi,g8(y)&7,0,&b)) p8(r,b); return; }
  case 0x67: case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77: { u8 b=g8(r); if(bitop(hi,y&7,y>>3,&b)) p8(r,b); return; }
  case 0x64: v=g16(r)|g16(y); nz(1,v); p16(r,v); return;
  case 0x65: v=g16(r)^g16(y); nz(1,v); p16(r,v); return;
  case 0x66: v=g16(r)&g16(y); nz(1,v); p16(r,v); return;
  case 0x6a: if(lo==0x10||lo==0x18){ bitmem(abs16(fetch()),pc0); return; } if(lo==0x30||lo==0x38){ bitmem(A24(fetch32()),pc0); return; } /* fallthrough */
  case 0x68: case 0x6c: case 0x6e: mov_mem(0,hi,lo,pc0); return;
  case 0x69: case 0x6b: case 0x6d: case 0x6f: mov_mem(1,hi,lo,pc0); return;
  case 0x78: mov_d32(1,lo,pc0); return;
  case 0x79: v=fetch(); v=alu_imm(y,1,g16(r),v,&w); if(w<0) goto bad; if(w)p16(r,v); return;
  case 0x7a: v=fetch32(); v=alu_imm(y,2,ER[r&7],v,&w); if(w<0) goto bad; if(w)ER[r&7]=v; return;
  case 0x7b: { fetch(); if(lo==0x5c){ while(ER[4]&0xff){ wr8(A24(ER[6]++),rd8(A24(ER[5]++))); p8(12,g8(12)-1); cpu.cyc++; } } else if(lo==0xd4){ while(ER[4]&0xffff){ wr8(A24(ER[6]++),rd8(A24(ER[5]++))); p16(4,g16(4)-1); cpu.cyc++; } } else goto bad; return; }
  case 0x7c: case 0x7d: bitmem(A24(ER[y&7]),pc0); return;
  case 0x7e: case 0x7f: bitmem(abs8(lo),pc0); return;
  }
  if(hi>>4==2){ v=rd8(abs8(lo)); nz(0,v); p8(hi&15,v); return; }
  if(hi>>4==3){ v=g8(hi&15); nz(0,v); wr8(abs8(lo),v); return; }
  if(hi>>4==4){ if(cond(hi&15)) cpu.pc=A24(cpu.pc+(s8)lo); cpu.cyc++; return; }
bad: illegal(pc0,op); }
