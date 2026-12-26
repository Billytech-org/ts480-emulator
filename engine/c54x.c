/* TMS320C54x CPU core (work in progress), written from TI's public SPRU131 (CPU and peripherals) and SPRU172 (mnemonic instruction set).
   Data and program share the 64K-word on-chip RAM image (C5402 with OVLY=1); memory-mapped registers 00-1F are the CPU registers.
   An instruction not yet written stops the core: c54.bad holds its address and opcode. */
#include "c54x.h"
#include <string.h>
C54 c54;
#define M c54.mem
#define ST0 c54.st0
#define ST1 c54.st1
/* status bits */
#define TCb (1<<12)
#define Cb (1<<11)
#define OVA (1<<10)
#define OVB (1<<9)
#define DPm 0x1ff
#define BRAF (1<<15)
#define CPL (1<<14)
#define INTM (1<<11)
#define OVM (1<<9)
#define SXM (1<<8)
#define C16 (1<<7)
#define FRCT (1<<6)
#define ASMm 0x1f
static inline s64 sx40(s64 v){ return (v<<24)>>24; }
static inline s64 *acc(int b){ return b?&c54.b:&c54.a; }
static inline int asmv(void){ int v=ST1&ASMm; return v&0x10?v-32:v; }
/* ---- registers through memory-mapped addresses ---- */
static u16 mmr_rd(int a){ switch(a){ case 0:return c54.imr; case 1:return c54.ifr; case 6:return ST0; case 7:return ST1;
  case 8:return c54.a; case 9:return c54.a>>16; case 10:return (c54.a>>32)&0xff; case 11:return c54.b; case 12:return c54.b>>16; case 13:return (c54.b>>32)&0xff;
  case 14:return c54.t; case 15:return c54.trn; case 0x18:return c54.ar[8]; case 0x19:return c54.bk; case 0x1a:return c54.brc; case 0x1b:return c54.rsa; case 0x1c:return c54.rea;
  case 0x1d:return c54.pmst; case 0x1e:return c54.xpc; }
  if(a>=0x10&&a<=0x17) return c54.ar[a-0x10]; return M[a]; }
static void setacc(s64 *x,int part,u16 v){ u64 u=(u64)*x&0xffffffffffull; if(part==0) u=(u&~0xffffull)|v; else if(part==1) u=(u&~0xffff0000ull)|((u64)v<<16); else u=(u&0xffffffffull)|((u64)(v&0xff)<<32); *x=sx40(u); }
static void mmr_wr(int a,u16 v){ switch(a){ case 0:c54.imr=v;return; case 1:c54.ifr&=~v;return; case 6:ST0=v;return; case 7:ST1=v;return;
  case 8:setacc(&c54.a,0,v);return; case 9:setacc(&c54.a,1,v);return; case 10:setacc(&c54.a,2,v);return; case 11:setacc(&c54.b,0,v);return; case 12:setacc(&c54.b,1,v);return; case 13:setacc(&c54.b,2,v);return;
  case 14:c54.t=v;return; case 15:c54.trn=v;return; case 0x18:c54.ar[8]=v;return; case 0x19:c54.bk=v;return; case 0x1a:c54.brc=v;return; case 0x1b:c54.rsa=v;return; case 0x1c:c54.rea=v;return;
  case 0x1d:c54.pmst=v;return; case 0x1e:c54.xpc=v;return; }
  if(a>=0x10&&a<=0x17){ c54.ar[a-0x10]=v; return; } M[a]=v; if(c54.io_wr) c54.io_wr(a,v); }
/* debug: data-access watch (native CLI 'dspwatch LO N'): counts per (PC, address, read/write) */
u16 dw_lo=1,dw_hi=0; struct dwent { u16 pc,a; u8 w; u32 n; u16 v; } dw_tab[256]; int dw_n; u16 c54_pc0;
static void dw_hit(u16 a,int w,u16 v){ for(int i=0;i<dw_n;i++) if(dw_tab[i].pc==c54_pc0&&dw_tab[i].a==a&&dw_tab[i].w==w){ dw_tab[i].n++; dw_tab[i].v=v; return; } if(dw_n<256){ dw_tab[dw_n].pc=c54_pc0; dw_tab[dw_n].a=a; dw_tab[dw_n].w=w; dw_tab[dw_n].n=1; dw_tab[dw_n].v=v; dw_n++; } }
#ifdef TS480_WEB
#define DW(a,w,v) ((void)0)
#else
#define DW(a,w,v) do{ if((a)>=dw_lo&&(a)<=dw_hi) dw_hit(a,w,v); }while(0)
#endif
u16 c54_rd(u16 a){ DW(a,0,M[a]); if(a<0x20) return mmr_rd(a); if(a<0x60&&c54.io_rd) return c54.io_rd(a); return M[a]; }
void c54_wr(u16 a,u16 v){ c54.nwr++; DW(a,1,v); if(a<0x60){ mmr_wr(a,v); return; } M[a]=v; }
static inline u16 prd(u16 a){ return M[a]; }   /* program space = the same RAM (OVLY), external program memory not modelled */
static inline u16 fetch(void){ u16 w=prd(c54.pc); c54.pc++; c54.cyc++; return w; }
/* ---- addressing ---- */
#define ARP ((ST0>>13)&7)
#define AR c54.ar
static int lastlk; /* set when an Smem used a long-offset word */
static u16 circ(u16 ar,int step){ u16 bk=c54.bk; if(!bk) return ar+step; u16 n=1; while(n<bk&&n) n<<=1; u16 base=ar&~(n-1),idx=ar&(n-1); int i=(int)idx+step; while(i>=bk) i-=bk; while(i<0) i+=bk; return base|i; }
static u16 brev(u16 ar,int add){ /* reverse-carry add of AR0 */ u16 r=0,a=ar,b=AR[0]; for(int i=15;i>=0;i--){ int s=(a>>i&1)+(b>>i&1)*(add?1:-1); (void)s; } if(add){ u16 x=0,c=0; for(int i=15;i>=0;i--){ int s=(a>>i&1)+(b>>i&1)+c; x|=(s&1)<<i; c=s>>1; } r=x; } else { u16 x=0,c=0; for(int i=15;i>=0;i--){ int s=(a>>i&1)-(b>>i&1)-c; x|=(s&1)<<i; c=s<0; } r=x; } return r; }
/* Smem: returns the data address; step is 1 for single words, 2 for long words. arpupdate: the indirect ARF becomes ARP when CMPT=0 (not used here) */
static u16 smem(u8 f,int step){ lastlk=0;
  if(!(f&0x80)){ u16 off=f&0x7f; return (ST1&CPL)? (u16)(AR[8]+off) : (u16)(((ST0&DPm)<<7)|off); }
  int mod=f>>3&15,n=f&7; u16 a=AR[n];
  switch(mod){ case 0: return a; case 1: AR[n]=a-step; return a; case 2: AR[n]=a+step; return a; case 3: AR[n]=a+step; return AR[n];
    case 4: AR[n]=brev(a,0); return a; case 5: AR[n]=a-AR[0]; return a; case 6: AR[n]=a+AR[0]; return a; case 7: AR[n]=brev(a,1); return a;
    case 8: AR[n]=circ(a,-step); return a; case 9: AR[n]=circ(a,-(s16)AR[0]); return a; case 10: AR[n]=circ(a,step); return a; case 11: AR[n]=circ(a,AR[0]); return a;
    case 12: { u16 k=fetch(); lastlk=1; return a+k; } case 13: { u16 k=fetch(); lastlk=1; AR[n]=a+k; return AR[n]; }
    case 14: { u16 k=fetch(); lastlk=1; AR[n]=circ(a,(s16)k); return AR[n]; } default: { u16 k=fetch(); lastlk=1; return k; } } }
/* Xmem/Ymem: 2-bit mode, AR2..AR5 */
static u16 xmem(int f){ int mod=f>>2&3,n=(f&3)+2; u16 a=AR[n]; switch(mod){ case 0: return a; case 1: AR[n]=a-1; return a; case 2: AR[n]=a+1; return a; default: AR[n]=circ(a,AR[0]); return a; } }
/* ---- arithmetic helpers ---- */
static void ovf(int d){ ST0|=d?OVB:OVA; }
static s64 sat(int d,s64 v){ /* v: exact result; store to 40 bits, flag overflow beyond 40 bits... C54x flags overflow beyond 32 bits when OVM, beyond 40 always */
  if(v>0x7fffffffffll||v< -0x8000000000ll){ ovf(d); }
  if(v>0x7fffffffll||v< -0x80000000ll){ if(ST1&OVM){ ovf(d); return v>0?0x7fffffff:-0x80000000ll; } }
  return sx40(v); }
static s64 ld16(u16 v,int sh){ s64 x=(ST1&SXM)?(s64)(s16)v:(s64)v; return sh>=0? sx40(x<<sh) : x>>(-sh); }
static s64 addc(int d,s64 a,s64 b){ s64 r=a+b; u64 ua=(u64)a&0xffffffffffull,ub=(u64)b&0xffffffffffull; if((ua+ub)>>40&1) ST0|=Cb; else ST0&=~Cb; return sat(d,r); }
static s64 subc(int d,s64 a,s64 b){ s64 r=a-b; u64 ua=(u64)a&0xffffffffffull,ub=(u64)b&0xffffffffffull; if(ua>=ub) ST0|=Cb; else ST0&=~Cb; return sat(d,r); }
static s64 mul(s16 x,s16 y){ s64 p=(s64)x*y; if(ST1&FRCT){ p<<=1; if(x==-32768&&y==-32768&&(c54.pmst&2)) p=0x7fffffff; } return p; }
static s64 mulu(u16 x,u16 y){ s64 p=(s64)x*y; if(ST1&FRCT) p<<=1; return p; }
static s64 rnd(s64 v,int r){ return r? (v+0x8000)&~0xffffll : v; }
static int cmpacc(s64 v,int c){ switch(c){ case 5:return v==0; case 4:return v!=0; case 6:return v>0; case 2:return v>=0; case 3:return v<0; case 7:return v<=0; } return 1; }
static int cond(u8 c){ if(!c) return 1; if(c&0x40){ int b=c>>3&1; s64 v=*acc(b); int ok=1; if((c&7)&&!cmpacc(v,c&7)) ok=0;
    int o=c>>4&3; if(o==3){ int f=b?OVB:OVA; if(!(ST0&f)) ok=0; ST0&=~f; } else if(o==2){ int f=b?OVB:OVA; if(ST0&f) ok=0; } return ok; }
  int ok=1,t=c>>4&3,cc=c>>2&3,bio=c&3; if(t==3&&!(ST0&TCb)) ok=0; if(t==2&&(ST0&TCb)) ok=0; if(cc==3&&!(ST0&Cb)) ok=0; if(cc==2&&(ST0&Cb)) ok=0; if(bio) c54.biopoll=1; if(bio==3&&c54.bio) ok=0; if(bio==2&&!c54.bio) ok=0; return ok; }   /* BIO: true while the pin is low */
static void push(u16 v){ AR[8]--; c54_wr(AR[8],v); }
static u16 pop(void){ u16 v=c54_rd(AR[8]); AR[8]++; return v; }
/* delayed branches: the next two words execute first */
static int dly; static u16 dlyto;
static void jump(u16 to,int delayed){ if(delayed){ dly=2; dlyto=to; } else c54.pc=to; }
static void bad(u16 pc,u16 op){ c54.bad=0x80000000u|((u32)pc<<16)|op; c54.halt=1; }
/* status bit set/reset: N selects ST0 or ST1 */
static void sbit(int n,int b,int v){ u16 *s=n?&ST1:&ST0; if(v)*s|=1<<b; else *s&=~(1<<b); }
static int rpt_on; static u16 rpt_pc;
void c54_reset(void){ u16 *m=c54.mem; memset(&c54,0,sizeof c54); c54.mem=m; c54.pmst=0xffe0|0x20; c54.st1=0x2900; c54.st0=0; c54.ar[8]=0; c54.pc=0xff80; c54.rc=-1; dly=0; rpt_on=0; }
/* one instruction */
void c54_step(void){ u16 pc0=c54.pc; c54_pc0=pc0; u16 op=fetch(); int hi=op>>8, d, s; u16 a,w; s64 x;
  switch(op>>12){
  case 0x0: s=op>>8&1; a=smem(op,1); w=c54_rd(a); switch(op>>9&7){
      case 0: *acc(s)=addc(s,*acc(s),ld16(w,0)); break;                       /* ADD Smem,src */
      case 1: *acc(s)=addc(s,*acc(s),(s64)w); break;                          /* ADDS */
      case 2: *acc(s)=addc(s,*acc(s),ld16(w,(s8)(c54.t<<2)>>2&0x3f?((int)((s16)(c54.t<<10))>>10):0)); break; /* ADD Smem,TS */
      case 3: { s64 r=*acc(s)+(s64)w+((ST0&Cb)?1:0); u64 ua=(u64)*acc(s)&0xffffffffffull; if((ua+w+((ST0&Cb)?1:0))>>40&1)ST0|=Cb; else ST0&=~Cb; *acc(s)=sat(s,r); break; } /* ADDC */
      case 4: *acc(s)=subc(s,*acc(s),ld16(w,0)); break;                       /* SUB */
      case 5: *acc(s)=subc(s,*acc(s),(s64)w); break;                          /* SUBS */
      case 6: *acc(s)=subc(s,*acc(s),ld16(w,((int)((s16)(c54.t<<10))>>10))); break;
      default: { s64 r=*acc(s)-(s64)ld16(w,0)-((ST0&Cb)?0:1); *acc(s)=sat(s,r); break; } }   /* SUBB */
    return;
  case 0x1: d=op>>8&1; a=smem(op,1); w=c54_rd(a); switch(op>>9&7){
      case 0: *acc(d)=ld16(w,0); break; case 1: *acc(d)=w; break; case 2: *acc(d)=ld16(w,((int)((s16)(c54.t<<10))>>10)); break; case 3: *acc(d)=rnd(ld16(w,16),1); break;
      case 4: *acc(d)&=(s64)w; break; case 5: *acc(d)|=(s64)w; break; case 6: *acc(d)^=(s64)w; break;
      default: { s64 v=*acc(d)-((s64)w<<15); if(v>=0) *acc(d)=(v<<1)+1; else *acc(d)=*acc(d)<<1; *acc(d)=sx40(*acc(d)); } }   /* SUBC */
    return;
  case 0x2: d=op>>8&1; a=smem(op,1); w=c54_rd(a); switch(op>>9&7){
      case 0: case 1: c54.t=c54.t; *acc(d)=sat(d,rnd(mul((s16)c54.t,(s16)w),op>>9&1)); break;        /* MPY[R] Smem,dst */
      case 2: *acc(d)=mulu(c54.t,w); break;                                                       /* MPYU */
      case 3: c54.t=w; *acc(d)=mul((s16)w,(s16)w); break;                                         /* SQUR */
      case 4: case 5: c54.t=c54.t; *acc(d)=sat(d,rnd(*acc(d)+mul((s16)c54.t,(s16)w),op>>9&1)); break; /* MAC[R] */
      default: *acc(d)=sat(d,rnd(*acc(d)-mul((s16)c54.t,(s16)w),op>>9&1)); }                       /* MAS[R] */
    return;
  case 0x3: switch(op>>8&15){
      case 0: c54.t=c54_rd(smem(op,1)); return;                                                    /* LD Smem,T */
      case 1: a=smem(op,1); c54.t=c54_rd(a); c54.b=sat(1,c54.b+mul((s16)c54.t,(s16)(c54.a>>16))); return; /* MPYA Smem */
      case 2: ST1=(ST1&~ASMm)|(c54_rd(smem(op,1))&ASMm); return;                                   /* LD Smem,ASM */
      case 4: a=smem(op,1); w=c54_rd(a); if(w>>(15-(c54.t&15))&1) ST0|=TCb; else ST0&=~TCb; return; /* BITT */
      case 6: a=smem(op,1); w=c54_rd(a); { s64 p=mul((s16)(c54.a>>16),(s16)c54.t); c54.a=sat(0,rnd(p+c54.b,1)); c54.b=ld16(w,16); } return; /* POLY */
      case 8: case 9: s=op>>8&1; a=smem(op,1); w=c54_rd(a); c54.t=w; *acc(s)=sat(s,*acc(s)+mul((s16)w,(s16)w)); return; /* SQURA */
      case 10: case 11: s=op>>8&1; a=smem(op,1); w=c54_rd(a); c54.t=w; *acc(s)=sat(s,*acc(s)-mul((s16)w,(s16)w)); return; /* SQURS */
      case 12: case 13: case 14: case 15: s=op>>9&1; d=op>>8&1; a=smem(op,1); *acc(d)=addc(d,*acc(s),ld16(c54_rd(a),16)); return; /* ADD Smem,16 */
    } break;
  case 0x4: switch(op>>8&15){
      case 0: case 1: case 2: case 3: s=op>>9&1; d=op>>8&1; a=smem(op,1); *acc(d)=subc(d,*acc(s),ld16(c54_rd(a),16)); return; /* SUB Smem,16 */
      case 4: case 5: d=op>>8&1; *acc(d)=ld16(c54_rd(smem(op,1)),16); return;                   /* LD Smem,16 */
      case 6: ST0=(ST0&~DPm)|(c54_rd(smem(op,1))&DPm); return;                                    /* LD Smem,DP */
      case 7: c54.rc=c54_rd(smem(op,1)); rpt_on=2; rpt_pc=c54.pc; return;                       /* RPT Smem */
      case 8: case 9: d=op>>8&1; *acc(d)=c54_rd(op&0x7f); return;                                 /* LDM MMR,dst */
      case 10: push(c54_rd(op&0x7f)); return;                                                     /* PSHM */
      case 11: push(c54_rd(smem(op,1))); return;                                                  /* PSHD */
      case 12: a=smem(op,1); w=c54_rd(a); c54.t=w; c54_wr(a+1,w); return;                        /* LTD */
      case 13: a=smem(op,1); c54_wr(a+1,c54_rd(a)); return;                                       /* DELAY */
      case 14: case 15: s=op>>8&1; a=smem(op,2); { u32 v=(u32)*acc(s); if(a&1){ c54_wr(a,v>>16); c54_wr(a-1,v); } else { c54_wr(a,v>>16); c54_wr(a+1,v); } } return; /* DST */
    } break;
  case 0x5: { a=smem(op,2); u16 h=c54_rd(a&~1),l=c54_rd(a|1); s64 L=(s64)(s32)((u32)h<<16|l); int sub=op>>10&3; (void)sub;
      switch(op>>9&7){
        case 0: case 1: s=op>>9&1; d=op>>8&1; if(ST1&C16){ s64 v=*acc(s); s16 hi16=(s16)h+(s16)(v>>16),lo16=(s16)l+(s16)v; *acc(d)=sx40((s64)hi16<<16|(u16)lo16); } else *acc(d)=addc(d,*acc(s),L); return; /* DADD */
        case 2: s=op>>8&1; if(ST1&C16){ s64 v=*acc(s); s16 hi16=(s16)(v>>16)-(s16)h,lo16=(s16)v-(s16)l; *acc(s)=sx40((s64)hi16<<16|(u16)lo16); } else *acc(s)=subc(s,*acc(s),L); return; /* DSUB */
        case 3: d=op>>8&1; *acc(d)=(ST1&C16)? sx40((s64)(s16)h<<16|l) : L; return;              /* DLD */
        case 4: s=op>>8&1; *acc(s)=subc(s,L,*acc(s)); return;                                   /* DRSUB */
      } break; }
  case 0x6: switch(op>>8&15){
      case 0: a=smem(op,1); w=fetch(); if(c54_rd(a)==w) ST0|=TCb; else ST0&=~TCb; return;          /* CMPM */
      case 1: a=smem(op,1); w=fetch(); if(c54_rd(a)&w) ST0|=TCb; else ST0&=~TCb; return;           /* BITF */
      case 2: case 3: d=op>>8&1; a=smem(op,1); w=fetch(); c54.t=c54_rd(a); *acc(d)=mul((s16)c54.t,(s16)w); return; /* MPY Smem,#lk */
      case 4: case 5: case 6: case 7: s=op>>9&1; d=op>>8&1; a=smem(op,1); w=fetch(); c54.t=c54_rd(a); *acc(d)=sat(d,*acc(s)+mul((s16)c54.t,(s16)w)); return; /* MAC Smem,#lk */
      case 8: a=smem(op,1); w=fetch(); c54_wr(a,c54_rd(a)&w); return;                             /* ANDM */
      case 9: a=smem(op,1); w=fetch(); c54_wr(a,c54_rd(a)|w); return;                             /* ORM */
      case 10: a=smem(op,1); w=fetch(); c54_wr(a,c54_rd(a)^w); return;                            /* XORM */
      case 11: { a=smem(op,1); w=fetch(); s64 v=ld16(c54_rd(a),0)+(s64)(s16)w; c54_wr(a,(u16)v); return; }  /* ADDM */
      case 13: smem(op,1); return;                                                                /* MAR */
      case 12: case 14: { int z=op>>9&1; int n=(op&0x80)?(op&7):-1; u16 before=n>=0?AR[n]:1; smem(op,1); w=fetch(); if(before) jump(w,z); return; }   /* BANZ[D] pmad,Sind: AR tested before its update */
      case 15: { a=smem(op,1); u16 e=fetch(); int sh=e&0x1f; sh=sh&0x10?sh-32:sh; int k=e>>5&7, sd=e>>8&3;
          switch(k){ case 2: *acc(e>>8&1)=ld16(c54_rd(a),sh); return;                         /* LD Smem,SHIFT,dst */
            case 3: { s64 v=*acc(e>>8&1); v= sh>=0? v<<sh : v>>-sh; c54_wr(a,(u16)(v>>16)); return; }  /* STH */
            case 4: { s64 v=*acc(e>>8&1); v= sh>=0? v<<sh : v>>-sh; c54_wr(a,(u16)v); return; }        /* STL */
            case 0: *acc(sd&1)=addc(sd&1,*acc(sd>>1),ld16(c54_rd(a),sh)); return;               /* ADD Smem,SHIFT */
            case 1: *acc(sd&1)=subc(sd&1,*acc(sd>>1),ld16(c54_rd(a),sh)); return; }            /* SUB Smem,SHIFT */
          break; }
    } break;
  case 0x7: switch(op>>8&15){
      case 0: a=smem(op,1); w=fetch(); c54_wr(a,c54_rd(w+c54.rptn)); return;                     /* MVKD dmad,Smem */
      case 1: a=smem(op,1); w=fetch(); c54_wr(w+c54.rptn,c54_rd(a)); return;                     /* MVDK Smem,dmad */
      case 2: w=fetch(); c54_wr(op&0x7f,c54_rd(w)); return;                                       /* MVDM dmad,MMR */
      case 3: w=fetch(); c54_wr(w,c54_rd(op&0x7f)); return;                                       /* MVMD MMR,dmad */
      case 4: a=smem(op,1); w=fetch(); c54_wr(a,c54.port_rd?c54.port_rd(w):0); return;            /* PORTR */
      case 5: a=smem(op,1); w=fetch(); if(c54.port_wr) c54.port_wr(w,c54_rd(a)); return;          /* PORTW */
      case 6: a=smem(op,1); w=fetch(); c54_wr(a,w); return;                                       /* ST #lk,Smem */
      case 7: w=fetch(); c54_wr(op&0x7f,w); return;                                               /* STM #lk,MMR */
      case 8: case 9: s=op>>8&1; a=smem(op,1); w=fetch(); c54.t=c54_rd(a); *acc(s)=sat(s,*acc(s)+mul((s16)c54.t,(s16)prd(w))); return; /* MACP (single, no repeat increment) */
      case 10: case 11: s=op>>8&1; a=smem(op,1); w=fetch(); c54.t=c54_rd(a); *acc(s)=sat(s,*acc(s)+mul((s16)c54.t,(s16)prd(w))); c54_wr(a+1,c54.t); return; /* MACD */
      case 12: a=smem(op,1); w=fetch(); c54_wr(a,prd(w+c54.rptn)); return;                        /* MVPD pmad,Smem */
      case 13: a=smem(op,1); w=fetch(); M[(u16)(w+c54.rptn)]=c54_rd(a); c54.nwr++; return;                  /* MVDP */
      case 14: a=smem(op,1); c54_wr(a,prd((u16)c54.a)); return;                                   /* READA */
      case 15: a=smem(op,1); M[(u16)c54.a]=c54_rd(a); c54.nwr++; return;                                     /* WRITA */
    } break;
  case 0x8: s=op>>8&1; switch(op>>9&7){
      case 0: a=smem(op,1); c54_wr(a,(u16)*acc(s)); return;                                       /* STL */
      case 1: a=smem(op,1); c54_wr(a,(u16)(*acc(s)>>16)); return;                                 /* STH */
      case 2: { a=smem(op,1); int sh=asmv(); s64 v=*acc(s); v= sh>=0?v<<sh:v>>-sh; c54_wr(a,(u16)v); return; }
      case 3: { a=smem(op,1); int sh=asmv(); s64 v=*acc(s); v= sh>=0?v<<sh:v>>-sh; c54_wr(a,(u16)(v>>16)); return; }
      case 4: c54_wr(op&0x7f,(u16)*acc(s)); return;                                               /* STLM */
      case 5: if(!s){ c54_wr(op&0x7f,pop()); return; } a=smem(op,1); c54_wr(a,pop()); return;    /* POPM / POPD */
      case 6: a=smem(op,1); c54_wr(a,s?c54.trn:c54.t); return;                                    /* ST T / ST TRN */
      default: { a=smem(op,1); s64 v=*acc(s); s16 h=v>>16,l=v; c54.trn<<=1; if(h>l){ c54_wr(a,h); ST0&=~TCb; } else { c54_wr(a,l); c54.trn|=1; ST0|=TCb; } return; } } /* CMPS */
  case 0x9: { int f=op>>4&15; s=op>>8&1; int sh=op&15; sh=sh&8?sh-16:sh; switch(op>>9&7){
      case 0: a=xmem(f); *acc(s)=addc(s,*acc(s),ld16(c54_rd(a),sh)); return;
      case 1: a=xmem(f); *acc(s)=subc(s,*acc(s),ld16(c54_rd(a),sh)); return;
      case 2: a=xmem(f); *acc(s)=ld16(c54_rd(a),sh); return;
      case 3: if(!s){ a=xmem(f); if(c54_rd(a)>>(15-(op&15))&1) ST0|=TCb; else ST0&=~TCb; return; } break;  /* BIT */
      case 4: { a=xmem(f); s64 v=*acc(s); v= sh>=0?v<<sh:v>>-sh; c54_wr(a,(u16)v); return; }
      case 5: { a=xmem(f); s64 v=*acc(s); v= sh>=0?v<<sh:v>>-sh; c54_wr(a,(u16)(v>>16)); return; }
    } break; }
  case 0xa: case 0xb: { u16 xa=xmem(op>>4&15), ya=xmem(op&15); s16 X=c54_rd(xa),Y=c54_rd(ya); d=op>>8&1;
      if(op>>12==0xa) switch(op>>9&7){
        case 0: *acc(d)=addc(d,ld16(X,16),ld16(Y,16)); return; case 1: *acc(d)=subc(d,ld16(X,16),ld16(Y,16)); return;
        case 2: c54.t=X; *acc(d)=mul(X,Y); return;
        case 3: { c54.t=X; s64 p=(s64)(u16)X*Y; if(ST1&FRCT) p<<=1; *acc(d)=sat(d,*acc(d)+p); return; } /* MACSU Xmem,Ymem,src: unsigned X x signed Y */
        case 4: case 5: *acc(d)=ld16(X,16); c54.t=c54.t; *acc(!d)=sat(!d,rnd(*acc(!d)+mul((s16)c54.t,Y),op>>9&1)); return; /* LD||MAC[R] */
        case 6: case 7: *acc(d)=ld16(X,16); *acc(!d)=sat(!d,rnd(*acc(!d)-mul((s16)c54.t,Y),op>>9&1)); return;
      } else { int r=op>>10&1; s=op>>9&1; c54.t=X; if(!(op>>11&1)) *acc(d)=sat(d,rnd(*acc(s)+mul(X,Y),r)); else *acc(d)=sat(d,rnd(*acc(s)-mul(X,Y),r)); return; }
      break; }
  case 0xc: case 0xd: { s=op>>9&1; d=op>>8&1; u16 xa=xmem(op>>4&15), ya=xmem(op&15); s64 sv=*acc(s); int sh=asmv(); s64 st=sh>=0?sv<<sh:sv>>-sh; s16 X=c54_rd(xa);
      c54_wr(ya,(u16)(st>>16));
      switch(op>>10&7){ case 0: *acc(d)=addc(d,ld16(X,16),*acc(d)); return; case 1: *acc(d)=subc(d,ld16(X,16),*acc(d)); return; case 2: *acc(d)=ld16(X,16); return;
        case 3: c54.t=X; *acc(d)=mul(X,(s16)(sv>>16)); return;   /* ST||MPY: uses A/B high? (approximation, to check) */
        case 4: case 5: *acc(d)=sat(d,rnd(*acc(d)+mul((s16)c54.t,X),op>>10&1)); c54.t=c54.t; return;
        default: *acc(d)=sat(d,rnd(*acc(d)-mul((s16)c54.t,X),op>>10&1)); return; } }
  case 0xe: switch(hi){
      case 0xe5: { u16 xa=xmem(op>>4&15),ya=xmem(op&15); c54_wr(ya,c54_rd(xa)); return; }        /* MVDD */
      case 0xe7: { int x=op>>4&15,y=op&15; static const u8 mm[16]={0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0,0,0,0,0,0,0}; c54_wr(mm[y],c54_rd(mm[x])); return; } /* MVMM */
      case 0xe8: case 0xe9: *acc(hi&1)=op&0xff; return;                                           /* LD #K,dst */
      case 0xea: case 0xeb: ST0=(ST0&~DPm)|(op&0x1ff); return;                                     /* LD #k9,DP */
      case 0xec: c54.rc=op&0xff; rpt_on=2; rpt_pc=c54.pc; return;                                 /* RPT #K */
      case 0xed: if(!(op&0xe0)){ ST1=(ST1&~ASMm)|(op&0x1f); return; } break;                       /* LD #k5,ASM */
      case 0xe4: case 0xe6: { s=op>>9&1; u16 xa=xmem(op>>4&15),ya=xmem(op&15); s64 sv=*acc(s); int sh=asmv(); s64 st=sh>=0?sv<<sh:sv>>-sh; c54_wr(ya,(u16)(st>>16)); c54.t=c54_rd(xa); return; } /* ST||LD T */
    } break;
  case 0xf: return c54_fx(pc0,op);
  }
  bad(pc0,op); }
/* 0xF000-0xFFFF: accumulator, branch, control */
void c54_fx(u16 pc0,u16 op){ int s=op>>9&1,d=op>>8&1; u16 w; int z;
  if((op&0xfc00)==0xf000){ int k=op>>4&15; int sh=op&15; switch(k){
      case 0: w=fetch(); *acc(d)=addc(d,*acc(s),ld16(w,sh)); return; case 1: w=fetch(); *acc(d)=subc(d,*acc(s),ld16(w,sh)); return;
      case 2: w=fetch(); *acc(d)=ld16(w,sh); return;                                                        /* LD #lk,SHFT,dst (F02x) */
      case 3: w=fetch(); *acc(d)=*acc(s)&((s64)w<<sh); return; case 4: w=fetch(); *acc(d)=*acc(s)|((s64)w<<sh); return; case 5: w=fetch(); *acc(d)=*acc(s)^((s64)w<<sh); return;
      case 6: switch(sh){ case 0: w=fetch(); *acc(d)=addc(d,*acc(s),ld16(w,16)); return; case 1: w=fetch(); *acc(d)=subc(d,*acc(s),ld16(w,16)); return; case 2: w=fetch(); *acc(d)=ld16(w,16); return;
          case 3: w=fetch(); *acc(d)=*acc(s)&((s64)w<<16); return; case 4: w=fetch(); *acc(d)=*acc(s)|((s64)w<<16); return; case 5: w=fetch(); *acc(d)=*acc(s)^((s64)w<<16); return;
          case 6: if(!s){ w=fetch(); *acc(d)=mul((s16)c54.t,(s16)w); return; } break;
          case 7: w=fetch(); *acc(d)=sat(d,*acc(s)+mul((s16)c54.t,(s16)w)); return; } break;
      case 7: if(op==0xf070){ c54.rc=fetch(); rpt_on=2; rpt_pc=c54.pc; return; } if((op&0xfeff)==0xf071){ *acc(d)=0; c54.rc=fetch(); rpt_on=2; rpt_pc=c54.pc; return; }
          if((op&0xfdff)==0xf072){ z=op>>9&1; w=fetch(); c54.rsa=c54.pc+(z?2:0); c54.rea=w; ST1|=BRAF; if(z) dly=2,dlyto=0xffff; return; } /* RPTB[D] */
          if((op&0xfdff)==0xf073){ z=op>>9&1; w=fetch(); jump(w,z); return; }                                    /* B[D] */
          if((op&0xfdff)==0xf074){ z=op>>9&1; w=fetch(); push(c54.pc+(z?2:0)); jump(w,z); return; }             /* CALL[D] */
          break;
      default: { int sh5=op&0x1f; sh5=sh5&0x10?sh5-32:sh5; s64 v=*acc(s); switch(op>>5&7){
          case 4: *acc(d)=*acc(d)&(sh5>=0?v<<sh5:v>>-sh5); return; case 5: *acc(d)=*acc(d)|(sh5>=0?v<<sh5:v>>-sh5); return; case 6: *acc(d)=*acc(d)^(sh5>=0?v<<sh5:v>>-sh5); return;
          case 7: { u64 u=(u64)v&0xffffffffull; *acc(d)= sh5>=0? (s64)((u<<sh5)&0xffffffffull) : (s64)(u>>-sh5); return; } } } } }   /* SFTL */
  if((op&0xfc00)==0xf400){ int lo=op&0xff;
    if(op==0xf495) return;                                                                                   /* NOP */
    if((op&0xfff8)==0xf4a0){ ST0=(ST0&~0xe000)|((op&7)<<13); return; }                                         /* LD #k3,ARP */
    if((op&0xfde0)==0xf460||(op&0xfce0)==0xf460){ int sh=op&0x1f; sh=sh&0x10?sh-32:sh; s64 v=*acc(s); *acc(d)=sat(d,sh>=0?v<<sh:v>>-sh); return; } /* SFTA */
    if((op&0xfcf0)==0xf4b0){ int n=op>>9&1,b=op&15; sbit(n,b,op>>8&1); return; } /* RSBX/SSBX */
    if(!(op&0x80)&&(op>>5&7)<=2){ int sh=op&0x1f; sh=sh&0x10?sh-32:sh; s64 v=*acc(s); v= sh>=0? sx40(v<<sh) : v>>-sh; int k=op>>5&7;   /* ADD/SUB/LD src,SHIFT,dst */
      if(k==0) *acc(d)=addc(d,*acc(d),v); else if(k==1) *acc(d)=subc(d,*acc(d),v); else *acc(d)=sat(d,v); return; }
    if((lo&0xfc)==0x80&&lo!=0x83){ int sh=asmv(); s64 v=*acc(s); v= sh>=0? sx40(v<<sh) : v>>-sh;                                  /* ADD/SUB/LD src,ASM */
      if(lo==0x80) *acc(d)=addc(d,*acc(d),v); else if(lo==0x81) *acc(d)=subc(d,*acc(d),v); else *acc(d)=sat(d,v); return; }
    if((lo&0xfc)==0x88){ s64 p=mul((s16)c54.t,(s16)(c54.a>>16)); *acc(d)=sat(d,rnd(lo&2? *acc(s)-p : *acc(s)+p, lo&1)); return; } /* MACA[R]/MASA[R] T,src,dst */
    switch(lo){
      case 0x84: *acc(d)=sat(d,-*acc(s)); return; case 0x85: { s64 v=*acc(s); *acc(d)=sat(d,v<0?-v:v); return; }
      case 0x93: *acc(d)=sx40(~*acc(s)); return; case 0x9f: *acc(d)=sat(d,*acc(s)+0x8000); return;
      case 0x8f: { s64 v=*acc(s); int sh=c54.t&0x3f; sh=sh&0x20?sh-64:sh; *acc(d)=sx40(sh>=0?v<<sh:v>>-sh); return; } /* NORM */
      case 0x86: *acc(d)=c54.a>c54.b?c54.a:c54.b; return;                                                   /* MAX */
      case 0x87: *acc(d)=c54.a<c54.b?c54.a:c54.b; return;
      case 0x83: if(!(op&0x100)){ s64 v=*acc(s); if(v>0x7fffffff) v=0x7fffffff; if(v< -0x80000000ll) v=-0x80000000ll; *acc(s)=v; return; } break; /* SAT */
      case 0x8e: if(!(op&0x100)){ s64 v=*acc(s); int n=0; if(v==0) n=0; else { while(n<31 && (((v<<(n+1))>>(n+1))==v) && (sx40(v<<(n+1))==(v<<(n+1)))) n++; n-=8; } c54.t=(u16)n; return; } break; /* EXP (approximate) */
      case 0x90: if(!(op&0x100)){ u64 u=(u64)*acc(s)&0xffffffffull; int c=u&1; u=(u>>1)|((ST0&Cb)?0x80000000ull:0); if(c)ST0|=Cb; else ST0&=~Cb; *acc(s)=(s64)u; return; } break;
      case 0x91: if(!(op&0x100)){ u64 u=(u64)*acc(s)&0xffffffffull; int c=u>>31&1; u=((u<<1)|((ST0&Cb)?1:0))&0xffffffffull; if(c)ST0|=Cb; else ST0&=~Cb; *acc(s)=(s64)u; return; } break;
      case 0x8c: if(!(op&0x200)){ *acc(d)=mul((s16)c54.t,(s16)(c54.a>>16)); return; } break; /* MPYA dst */
      case 0x8d: if(!(op&0x200)){ *acc(d)=mul((s16)(c54.a>>16),(s16)(c54.a>>16)); return; } break; /* SQUR A,dst */
      case 0xe2: c54.pc=(u16)*acc(op>>8&1); if(op&0x200){} return;                                          /* BACC */
      case 0xe3: push(c54.pc+((op&0x200)?2:0)); jump((u16)*acc(op>>8&1),op>>9&1); return;                   /* CALA */
      case 0xe4: case 0xe5: if((op&0xfdff)==0xf4e4||(op&0xfdff)==0xf4e5){ c54.xpc=pop(); jump(pop(),op>>9&1); if(lo==0xe5) ST1&=~INTM; return; } break;
      case 0xeb: jump(pop(),op>>9&1); ST1&=~INTM; return;                                                    /* RETE */
      case 0x9b: jump(pop(),op>>9&1); ST1&=~INTM; return;                                                    /* RETF (fast: from RTN, approximated) */
      case 0xe1: c54.idle=1; return;                                                                         /* IDLE */
    }
    if((op&0xffe0)==0xf7c0){ int k=op&31; push(c54.pc); ST1|=INTM; c54.pc=((c54.pmst>>7)<<7)+k*4; return; } /* INTR */
    if((op&0xffe0)==0xf4c0){ int k=op&31; push(c54.pc); c54.pc=((c54.pmst>>7)<<7)+k*4; return; }            /* TRAP */
    if((op&0xfcf8)==0xf4a8){ int cc=op>>8&3,n=op&7; u16 x=AR[n],y=AR[0]; int t= cc==0?x==y: cc==1?x<y: cc==2?x>y: x!=y; if(t) ST0|=TCb; else ST0&=~TCb; return; } /* CMPR */
  }
  if((op&0xfe00)==0xf800||(op&0xfe00)==0xfa00){ z=op>>9&1; w=fetch(); if(cond(op&0xff)){ if(op&0x100){ push(c54.pc+(z?2:0)); } jump(w,z); } return; } /* BC / CC */
  if((op&0xfe00)==0xfc00){ z=op>>9&1; if((op&0xff)==0){ jump(pop(),z); return; } if(cond(op&0xff)) jump(pop(),z); return; } /* RET / RC */
  if((op&0xfe00)==0xfe00){ int n=op>>9&1; c54.xc_skip=cond(op&0xff)?0:(n?2:1); return; }           /* XC n,cond */
  bad(pc0,op); }
/* run with repeat, block repeat and delayed-branch handling */
/* maskable interrupts: IFR/IMR bit k -> vector 16+k at IPTR*128 + 4*(16+k); not taken inside repeats or delay slots */
void c54_irq(int k){ c54.ifr|=1<<k; c54.idle=0; }
static int take_irq(void){ u16 p=c54.ifr&c54.imr; if(!p||(ST1&INTM)||rpt_on||dly||c54.xc_skip) return 0; int k=0; while(!(p>>k&1)) k++; c54.ifr&=~(1<<k); push(c54.pc); ST1|=INTM; c54.pc=((c54.pmst>>7)<<7)+4*(16+k); c54.nirq++; return 1; }
void c54_run(u64 n){ while(n--&&!c54.halt){ take_irq(); if(c54.idle){ c54.cyc++; continue; }
    u16 pc=c54.pc; int was_dly=dly;
    if(c54.xc_skip){ int k=c54.xc_skip; c54.xc_skip=0; while(k>0){ u16 sk=c54.pc; c54_step_dry(); k-=(u16)(c54.pc-sk); } continue; }
    if(pc<c54.pcmin) c54.pcmin=pc; if(pc>c54.pcmax) c54.pcmax=pc; c54_step(); if(c54.halt) return;
    if(rpt_on==2){ rpt_on=1; continue; }                         /* RPT itself: the next instruction repeats */
    if(rpt_on==1){ if(c54.rc>0){ c54.rc--; c54.rptn++; c54.pc=rpt_pc; continue; } rpt_on=0; c54.rptn=0; }
    if(was_dly){ dly-=(u16)(c54.pc-pc); if(dly<=0){ dly=0; if(dlyto!=0xffff) c54.pc=dlyto; } }
    if((ST1&BRAF)&&c54.pc==(u16)(c54.rea+1)){ if(c54.brc){ c54.brc--; c54.pc=c54.rsa; } else ST1&=~BRAF; } } }
/* decode lengths only, for XC: the skipped words are fetched but not executed */
void c54_step_dry(void){ int sr=rpt_on,sd=dly; u16 st=dlyto; C54 save=c54; u16 *m=c54.mem; static u16 shadow[65536]; memcpy(shadow,m,sizeof shadow); c54.mem=shadow; c54_step(); u16 pc=c54.pc; c54=save; c54.pc=pc; rpt_on=sr; dly=sd; dlyto=st; }
#ifndef TS480_WEB
#include <stdio.h>
void c54_status(void){ printf("DSP pc=%04x halt=%d bad=%08x cyc=%llu A=%010llx B=%010llx SP=%04x ST0=%04x ST1=%04x IMR=%04x IFR=%04x PMST=%04x irqs=%u\n",c54.pc,c54.halt,c54.bad,(unsigned long long)c54.cyc,
  (unsigned long long)(c54.a&0xffffffffffull),(unsigned long long)(c54.b&0xffffffffffull),c54.ar[8],c54.st0,c54.st1,c54.imr,c54.ifr,c54.pmst,c54.nirq); }
#endif

void c54_setbio(int v){ c54.bio=v; }
int c54_biopoll(void){ return c54.biopoll; }
