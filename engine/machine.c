/* H8S/2338 on-chip peripherals + TS-480 board (TX-RX unit X57). Started from the TS-2000 model (H8S/2633); differences are being measured.  Everything here is derived from the
   published pin tables and from how the firmware uses the registers. */
#include "machine.h"
#include <math.h>
#include "c54x.h"
#include <string.h>
#ifndef TS480_WEB
#include <stdio.h>
#include <stdlib.h>
#define TRACE(...) fprintf(stderr,__VA_ARGS__)
#else
#define TRACE(...) ((void)0)
#endif
u8 rom[0x40000], ram[0x4000], hiram[64]; u64 ext_hits; u32 ext_last; static u8 io[0x10000];
#define IO(a) io[(a)&0xffff]
#define IO16(a) (IO(a)<<8|IO((a)+1))
u8 pin_in[16]; u16 adc_in[4][8]; u8 latch_out[5], latch_in[2]; u8 eeprom[16384]; int ee_dirty;
u16 dspmem[2][65536]; int trace_io, trace_hpi; u64 irq_count[256]; TxFn sci_tx, latch_cb; void (*beep_cb)(void);
int machine_stop; int hw_irq(void);
/* ---- panel link (SCI0, measured on V1.02-V1.07) ----
   main -> panel: '<field><payload>' 0D. Seen so far the payload bytes of the binary fields ('?'..'L') all have bit 7 set, so 0D ends every message.
   panel -> main: '<cmd><value>' 0D; XON 11 / XOFF 13 are flow control. cmd 'S' = main dial, 4 hex digits signed pulses; 'U' = second knob,
   2 hex digits signed; '0'..'R','T'..'[' = keys and switches: value '1' press, '0' release (short-press function), '3' held (long-press function). */
int panel_len(const u8*m){ (void)m; return -1; }
u8 panel_field[128][16]; int panel_seq;
static u8 pmsg[64]; static int pn;
static void panel_take(u8 b){ if(b!=13){ if(pn<63)pmsg[pn++]=b; return; } if(pn&&pmsg[0]<128){ int n=pn-1; if(n>15)n=15; memset(panel_field[pmsg[0]],0,16); memcpy(panel_field[pmsg[0]],pmsg+1,n); panel_seq++; } pn=0; }
static void panel_send(const char*s){ int n=strlen(s); u8 b[40]; if(n>38)n=38; memcpy(b,s,n); b[n]=13; sci_rx(0,b,n+1); }
/* a potentiometer on the panel: letter + 4 hex digits, 10-bit value (X = IF SHIFT, measured: 0000 -1100 Hz, 0200 centre, 03FF +1100 Hz) */
void panel_pot(char k,int v){ char s[6]; static const char*h="0123456789ABCDEF"; v&=0x3ff; s[0]=k; for(int i=0;i<4;i++)s[1+i]=h[v>>(12-4*i)&15]; s[5]=0; panel_send(s); }
void panel_key(char k,char v){ char s[3]={k,v,0}; panel_send(s); }
void panel_dial(int steps){ char s[8]; static const char*h="0123456789ABCDEF"; u16 v=(u16)steps; s[0]='S'; for(int i=0;i<4;i++)s[1+i]=h[v>>(12-4*i)&15]; s[5]=0; panel_send(s); }
/* 'T' + 2 hex digits, signed = MULTI/CH encoder (measured: 5 kHz a step in VFO, 1 MHz with MHz on); 'U' + 2 hex = RIT/XIT encoder (10 Hz a step with RIT on) */
/* 'V' + 2 hex = AF gain pot (CAT AG reads it back), 'W' + 2 hex = SQL pot (CAT SQ); measured; neither changes the DSP output (AF is analogue after the DSP) */
void panel_pot8(char k,int v){ char s[4]; static const char*h="0123456789ABCDEF"; v&=0xff; s[0]=k; s[1]=h[v>>4]; s[2]=h[v&15]; s[3]=0; panel_send(s); }
void panel_multi(int steps){ char s[4]; static const char*h="0123456789ABCDEF"; u8 v=(u8)steps; s[0]='T'; s[1]=h[v>>4]; s[2]=h[v&15]; s[3]=0; panel_send(s); }
void panel_knob(int steps){ char s[4]; static const char*h="0123456789ABCDEF"; u8 v=(u8)steps; s[0]='U'; s[1]=h[v>>4]; s[2]=h[v&15]; s[3]=0; panel_send(s); }
u8 io_get(u32 a){ return IO(a); }
/* ---- ports ---- */
static const u16 DRA[16]={0xff0f,0xff00,0xff01,0xff02,0,0xff04,0xff05,0xff06,0xff07,0xff08,0xff09,0xff0a,0xff0b,0xff0c,0xff0d,0xff0e};
static const u16 DDRA[16]={0xfe3f,0xfe30,0xfe31,0xfe32,0,0xfe34,0xfe35,0xfe36,0xfe37,0xfe38,0xfe39,0xfe3a,0xfe3b,0xfe3c,0xfe3d,0xfe3e};
static u8 port_pins(int p){ u8 d=DDRA[p]?IO(DDRA[p]):0, o=DRA[p]?IO(DRA[p]):0; return (o&d)|(pin_in[p]&~d); }
static u8 irqflag_lvl; /* unused bits for level IRQs */
static void irq_edge(int n,int old,int nw){ int s=(IO16(0xfe12)>>(2*n))&3; if(s==1&&old&&!nw||s==2&&!old&&nw||s==3&&old!=nw) IO(0xfe15)|=1<<n; }
void set_pin(int port,int bit,int v){ hw_poke(); int o=pin_in[port]>>bit&1; if(v)pin_in[port]|=1<<bit; else pin_in[port]&=~(1<<bit);
  if(port==P1&&bit==4)irq_edge(0,o,v); if(port==PF&&bit==3)irq_edge(3,o,v); if(port==P3&&bit==2)irq_edge(4,o,v); if(port==P3&&bit==5)irq_edge(5,o,v); (void)irqflag_lvl; }
/* ---- EEPROM AT25640 (8 KB SPI, IC202): CS=P1.5 (EEN, low=selected) SCK=P1.3 (ECK) SI=P1.2 (ESI) SO=P1.4 (EDA). Bit-banged by the firmware. ---- */
#define EESZ 8192
/* S-meter adjustment stand-in (our own numbers, not a radio's): the firmware builds its S-meter tables from adjustment bytes at EEPROM 0x1F03-08 (HF)
   and 0x1F0C-11 (50 MHz), 3 points each (low, S9, top) on the 8-bit meter A/D (mux 0 ch 6 >> 2). Kenwood's defaults leave them 0xFF (set at the factory),
   which pins the meter; while a byte reads 0xFF we answer these points, as an adjusted radio would. */
static const u8 sm_adj[6]={40,128,230,40,128,230};
/* Power-meter adjustment stand-in (ours): the transmit meter table H'FFF1EA (and H'FFF1C0/H'FFF214) is built at 0x12A72-0x12D70 from adjustment words at
   H'FFE5AE+0x54/0x56/0x58 (and +0x60/0x62) = EEPROM 0x1F54-0x1F63 (big-endian), 0xFFFF when not adjusted. While a word reads 0xFFFF we answer points on the 10-bit
   forward-power A/D (VSFM, H'FFF180): 0x54 = 800 (full power), 0x56 = 566 (half power), 0x58 = 253 (a tenth), A/D taken as proportional to the RF voltage. */
static const u8 pw_adj[16]={0x03,0x20, 0x02,0x36, 0x00,0xfd, 0xff,0xff, 0xff,0xff, 0xff,0xff, 0x03,0x20, 0x00,0xfd};
static u8 ee_get(u16 a){ u8 v=eeprom[a]; if(v==0xff&&a>=0x1f03&&a<=0x1f11&&!(a>=0x1f09&&a<=0x1f0b)) v=sm_adj[a>=0x1f0c?a-0x1f0c:a-0x1f03];
  if(a>=0x1f54&&a<=0x1f63&&eeprom[a&~1]==0xff&&eeprom[a|1]==0xff) v=pw_adj[a-0x1f54];
  /* SWR adjustment stand-in (ours): bytes 0x1F4B (<= 30 MHz) / 0x1F4C (50 MHz); the firmware (0x50B2, measured) shows 256 + (raw-256)*512/(4*byte-256), raw = 256 x SWR:
     0xC0 makes that the identity, so the meter reads the stand-in antenna's SWR. Unadjusted 0xFF reads low (SWR 3 -> 2.3). */
  if((a==0x1f4b||a==0x1f4c)&&v==0xff) v=0xc0; return v; }
static struct { int cs,sck,bits,phase,cmd,wel; u16 addr; u8 sh,out; } ee;
static void ee_byte(u8 b){ if(ee.phase==0){ ee.cmd=b; ee.phase=1; if(b==6)ee.wel=1; if(b==4)ee.wel=0; if(b==5)ee.out=ee.wel<<1; }
  else if(ee.cmd==2||ee.cmd==3){ if(ee.phase==1){ee.addr=b<<8;ee.phase=2;} else if(ee.phase==2){ee.addr=(ee.addr|b)&(EESZ-1);ee.phase=3; if(ee.cmd==3)ee.out=ee_get(ee.addr);}
    else if(ee.cmd==3){ ee.addr=(ee.addr+1)&(EESZ-1); ee.out=ee_get(ee.addr); }
    else if(ee.wel){ eeprom[ee.addr]=b; ee_dirty=1; ee.addr=(ee.addr&~31)|((ee.addr+1)&31); } } }
static void ee_update(void){ u8 p=IO(0xff00); int cs=!(p>>5&1), sck=p>>3&1, si=p>>2&1;
  if(cs&&!ee.cs){ ee.bits=ee.phase=0; ee.cmd=0; }
  if(!cs&&ee.cs&&ee.cmd==2&&ee.phase==3) ee.wel=0;
  if(cs){ if(sck&&!ee.sck){ ee.sh=ee.sh<<1|si; if(++ee.bits==8){ ee.bits=0; ee_byte(ee.sh); } }
          if(!sck&&ee.sck){ if(ee.out>>(7-ee.bits)&1) pin_in[1]|=0x10; else pin_in[1]&=~0x10; } }
  ee.cs=cs; ee.sck=sck; }
/* ---- DSP host ports (C5402 8-bit HPI): A0=HBIL A1,A2=HCNTL A3=read ---- */
/* real_dsp: run Kenwood's DSP program on our C54x core (98.304 MHz, about 4.44 DSP instructions per H8S clock); otherwise a stand-in says ready */
u32 hpic_writes[256]; int real_dsp, dsp_on, dsp_idle; u64 dsp_skipped; static u64 dsp_last, dsp_instr; static double dsp_debt;
/* McBSP0 + codec frame clock: the DSP sets CLKGDV=255, FPER=31 -> 98.304 MHz/256/32 = 12 kHz frames of 2 x 16-bit words (RCR1/XCR1 = 0140).
   DMA ch4 (sync REVT0) moves DRR10 -> 0180.. and ch5 (sync XEVT0) 0184.. -> DXR10, both ABU mode with DMCTR words, interrupt (DINM) at buffer end -> IFR bit 12/13. */
#define DSP_FRAME 8192
#ifndef DSP_CHUNK
#define DSP_CHUNK 256
#endif
s16 dsp_rx[2]; s16 dsp_out[2]; u64 dsp_frames; void (*dsp_frame_cb)(void); u16 dma_reg[0x40];
static u16 dma_idx[6];
static void dma_word(int ch,u16 v_in,u16 *v_out){ u16 *r=&dma_reg[ch*5]; u16 n=r[2]?r[2]:1; u16 mcr=r[4]; int sind=mcr>>8&7, dind=mcr>>2&7;
  u16 src=r[0]+(sind==1?dma_idx[ch]:0), dst=r[1]+(dind==1?dma_idx[ch]:0);
  if(v_out) *v_out=c54.mem[src]; else c54.mem[dst]=v_in;
  if(++dma_idx[ch]>=n){ dma_idx[ch]=0; if(mcr&0x4000) c54_irq(12+ch-4); } }
/* S-meter voltage stand-in: on the radio the meter A/D (main CPU mux 0 channel 6, measured) reads an analogue level from the IF; here it follows the level of the
   receive input (codec word 0): envelope 2 ms attack, 100 ms release, in dB full scale -> 8-bit points of the adjustment stand-in above:
   -88 dBFS = 40 (S1 point), -40 dBFS = 128 (S9), +20 dBFS = 230 (top, beyond full scale), linear in dB between; set_meter_db() overrides it (<-200: follow input). */
static double m_env, p_env; double meter_db_set=-999;
/* antenna SWR stand-in (ours): reflected reading (VSRM, A/D ch 3 -> H'FFF182) = 2 x forward x (SWR-1)/(SWR+1), capped at 1023; 1.0 = a perfect antenna.
   The factor 2 because the firmware's SWR (0x4FBA, measured) is (2F+R)*256/(2F-R) from forward F = H'FFF180 and R = H'FFF182, i.e. it takes R at twice F's scale. */ double ant_swr=1.0;
static void meter_feed(s16 x){ double a=x<0?-(double)x:x; m_env+= (a>m_env? .04:.00083)*(a-m_env);
  double db=meter_db_set>-200?meter_db_set:20*log10(m_env/32768+1e-9), v;
  if(db<-96) v=0; else if(db<-88) v=(db+96)*5; else if(db<-40) v=40+(db+88)*88/48; else v=128+(db+40)*102/60; if(v>255)v=255;
  adc_in[0][6]=(u16)(v*4+.5);
  /* forward power (VSFM, A/D ch 2 = H'FFF180, measured) and reflected (VSRM, ch 3): ours. Receive: 0. Transmit (firmware flag H'FFF6BB): in LSB/USB (mode byte
     at the pointer in H'FFDF6E = 1/2, CAT numbering; the firmware tests it for 3/7 = CW) the RF voltage follows the DSP's modulation output (envelope 1 ms attack, 50 ms release; 5500 peak = full power, A/D 800); in the other modes
     the carrier is steady at full power (CW, FM, AM carrier, FSK). Reflected = 0 (a perfect antenna). */
  if(rd8(0xfff6bb)){ u8 md=rd8((u32)rd16(0xffdf6e)<<16|rd16(0xffdf70)); double t=dsp_out[0]<0?-(double)dsp_out[0]:dsp_out[0]; p_env+=(t>p_env?.08:.0017)*(t-p_env);
    double f=(md==1||md==2)?p_env/5500*800:md==5?400:800;   /* AM: carrier at a quarter power */ if(f>1023)f=1023; adc_in[0][2]=(u16)f; { double r=2*f*(ant_swr-1)/(ant_swr+1); adc_in[0][3]=(u16)(r>1023?1023:r); }
    /* ALC voltage (AYC = AN5 with the analogue switch at ADC2 = 1, ADC1 = 0; measured: the meter's ALC count goes 0 at 60, 1 at 80, 2 at 140, 3 at 180, 4 at 250, 5 at 280+,
       MTR state 71). How much ALC a real TS-480 shows for a given drive is not known: ours rises with the modulation (count 5 at full drive) in SSB/AM, steady 3 in CW/FM/FSK. */
    adc_in[2][5]=(u16)((md==1||md==2||md==5)?(p_env>5500?300:p_env/5500*300):190); } else { p_env=0; adc_in[0][2]=0; adc_in[2][5]=0; adc_in[0][3]=0; } }
static void dsp_frame(void){ u16 prec=c54.mem[0x54]; dsp_frames++; if(dsp_frame_cb) dsp_frame_cb(); meter_feed(dsp_rx[0]);
  for(int w=0;w<2;w++){ if(prec&0x10) dma_word(4,(u16)dsp_rx[w],0); if(prec&0x20){ u16 o; dma_word(5,0,&o); dsp_out[w]=(s16)o; } }
  if(prec&0x30) dsp_idle=0; }
static void dsp_catchup(void){ if(!dsp_on){ dsp_last=cpu.cyc; return; } dsp_debt+=(double)(cpu.cyc-dsp_last)*(98304000.0/CLK); dsp_last=cpu.cyc; if(dsp_debt>2e6) dsp_debt=2e6;
  while(dsp_debt>=1){ u64 n=(u64)dsp_debt; if(n>DSP_CHUNK)n=DSP_CHUNK; u64 to=DSP_FRAME-dsp_instr%DSP_FRAME; if(n>to)n=to; dsp_debt-=n; dsp_instr+=n;
    if(!dsp_idle){ c54.bio=(int)(dsp_instr*24000/98304000)&1; u32 w0=c54.nwr; c54.biopoll=0; c54.pcmin=0xffff; c54.pcmax=0; c54_run(n);
      if(n>=DSP_CHUNK&&c54.nwr==w0&&!c54.biopoll&&c54.pcmax-c54.pcmin<64) dsp_idle=1; } else dsp_skipped+=n;
    if(dsp_instr%DSP_FRAME==0) dsp_frame(); } }   /* a poll loop that writes nothing waits for the host or the next frame: skip it until then */   /* BIO: 12 kHz square wave (assumed: codec frame clock) */
/* C5402 on-chip peripherals seen by the DSP program: access counts per memory-mapped address 20-5F and McBSP/DMA sub-addresses */
u32 dio_w[0x60], dio_r[0x60]; u16 dio_last[0x60]; u32 dsub_w[3][0x40]; u16 dsub_last[3][0x40];
static void dsp_io_wr(u16 a,u16 v){ dio_w[a]++; dio_last[a]=v; int k= a==0x39?0: a==0x49?1: a==0x57?2: -1; if(a==0x58)k=-1; if(k==2){ dma_reg[c54.mem[0x55]&0x3f]=v; } if(k>=0){ u16 sa=c54.mem[k==0?0x38:k==1?0x48:0x55]&0x3f; dsub_w[k][sa]++; dsub_last[k][sa]=v; } }
static u16 dsp_io_rd(u16 a){ dio_r[a]++; return c54.mem[a]; }
/* DSP I/O port 0 (measured: PORTR 0000 -> H'018A in the DSP main loop, the only I/O-space read of Kenwood's DSP program; the loop watches bits 1, 3, 5, 7).
   Bit 1 set (measured): the DSP takes codec input word 1 (mic), band-limits it (TX filter) and sends it out on word 0; receive input word 0 is muted.
   Wiring (ours, not traced on the schematic): bit 1 = the main CPU's MIC line (PE.1, service-manual pin 33 "CODEC input changeover, H = MIC selected"; measured
   high on transmit in USB/LSB/FM/AM, low on CW transmit and in receive). Other bits read 0 (unknown). dsp_port0 = extra bits forced by the CLI. */
int sqc_open(void){ return !(IO(0xfe3d)&0x80) || (IO(0xff0d)&0x80); }   /* PE.7 = SQC (service manual pin 51 'squelch signal, H open'); an input (not yet set up) counts as open */
u16 dsp_port0; int dsp_tx_line(void){ return (IO(0xff0d)&IO(0xfe3d))>>1&1; }
static u16 dsp_port_rd(u16 pa){ return pa==0?(u16)(dsp_port0|dsp_tx_line()<<1):0xffff; }
static struct { u16 a,c,d; u8 hi; } hpi[2]; int hpi_boots; u16 dsp_entry; u64 hpi_writes;
/* DSP2 flash tables (IC504) are not in the updater: load the labelled reconstruction, or a real dump if one is ever made */
#ifndef TS480_WEB
int dsp2_load_tables(const char*fn){ FILE*f=fopen(fn,"r"); if(!f)return 0; char l[1024]; int n=0; while(fgets(l,sizeof l,f)){ if(l[0]=='#')continue; char*c=strtok(l," \n"); if(!c)continue; u32 a=strtoul(c,0,16); strtok(0," \n"); strtok(0," \n");
    while((c=strtok(0," \n"))){ u32 v=strtoul(c,0,10); dspmem[1][a++&0xffff]=v>>16; dspmem[1][a++&0xffff]=v; } n++; } fclose(f); return n; }
#endif
static void dsp_boot(void){ dspmem[0][0x63]=dspmem[1][0x63]=0x3120; dspmem[0][0x62]=0x6769; dspmem[1][0x62]=0x7904; }
static u16 hpi_rw(int n,int cn,int rd,u16 v){ if(n==0){ dsp_catchup(); if(!rd) dsp_idle=0; } if(cn==0){ if(!rd){ hpi[n].c=v; hpic_writes[v&0xff]++; if(n==0&&(v&4)&&dsp_on) c54_irq(9); } return hpi[n].c|8; }   /* HPIC DSPINT -> HPINT */ if(cn==2){ if(!rd)hpi[n].a=v; return hpi[n].a; }
  if(cn==1&&!rd) hpi[n].a++; if(!rd){ hpi_writes++; dspmem[n][hpi[n].a]=v; if(n==0&&hpi[n].a==0x7f&&v){ hpi_boots++; dsp_entry=v; if(real_dsp){ c54_reset(); c54.mem=dspmem[0]; c54.io_wr=dsp_io_wr; c54.io_rd=dsp_io_rd; c54.port_rd=dsp_port_rd; c54.pc=v; c54.bio=1; dsp_on=1; } else dspmem[0][0x60]=0x3310; } /* C5402 HPI boot: entry written to 007F; stand-in for Kenwood's DSP code: say ready */ if(trace_hpi) TRACE("[%.6f] DSP%d[%04x]=%04x pc=%05x\n",(double)cpu.cyc/CLK,n+1,hpi[n].a,v,cpu.pc); return v; }
  v=dspmem[n][hpi[n].a]; if(trace_hpi>1) TRACE("[%.6f] rd DSP%d[%04x]=%04x pc=%05x\n",(double)cpu.cyc/CLK,n+1,hpi[n].a,v,cpu.pc); if(cn==1)hpi[n].a++; return v; }
static u8 ext_rd(u32 a){ int n=a>>21; if(n==1||n==2){ static u16 l[2]; int cn=a>>1&3; if(!(a&1)) l[n-1]=hpi_rw(n-1,cn,1,0), hpi[n-1].d=l[n-1]; return a&1?l[n-1]:l[n-1]>>8; }
  if(a==0x800001)return latch_in[0]; if(a==0x800002)return latch_in[1]; return 0xff; }
static void ext_wr(u32 a,u8 v){ int n=a>>21; if(n==1||n==2){ if(!(a&1)) hpi[n-1].hi=v; else hpi_rw(n-1,a>>1&3,0,hpi[n-1].hi<<8|v); return; }
  if((a&0xffff00)==0xa00000){ for(int i=0;i<5;i++) if(a>>i&1){ if(trace_io&&latch_out[i]!=v) TRACE("[%.6f] LATCH%d %02x->%02x pc=%05x\n",(double)cpu.cyc/CLK,i,latch_out[i],v,cpu.pc); if(latch_cb&&latch_out[i]!=v)latch_cb(i,v); latch_out[i]=v; } } }
/* ---- SCI ---- */
static const u16 SCB[4]={0xff78,0xff80,0xff88,0xfdd0};
static struct { u8 q[8192]; int h,t; s32 rxc,txc; u8 sh; int busy; } sci[4];
static int bitcyc(int c){ return 32*(1<<(2*(IO(SCB[c])&3)))*(IO(SCB[c]+1)+1); }
static int framecyc(int c){ u8 m=IO(SCB[c]); return bitcyc(c)*(1+((m&0x40)?7:8)+!!(m&0x20)+1+!!(m&8)); }
void sci_rx(int c,const u8*p,int n){ while(n--){ int nh=(sci[c].h+1)&8191; if(nh==sci[c].t)return; hw_poke(); if(sci[c].h==sci[c].t&&sci[c].rxc<=0)sci[c].rxc=framecyc(c); sci[c].q[sci[c].h]=*p++; sci[c].h=nh; } }
int sci_rx_pending(int c){ return (sci[c].h-sci[c].t)&8191; }
static void sci_tick(int c,int dc){ u8 scr=IO(SCB[c]+2), *ssr=&IO(SCB[c]+4);
  if(sci[c].busy){ sci[c].txc-=dc; if(sci[c].txc<=0){ sci[c].busy=0; if(c==0)panel_take(sci[c].sh); if(sci_tx)sci_tx(c,sci[c].sh); if(*ssr&0x80)*ssr|=4; } }
  if(!sci[c].busy&&(scr&0x20)&&!(*ssr&0x80)){ sci[c].sh=IO(SCB[c]+3); sci[c].busy=1; sci[c].txc=framecyc(c); *ssr=(*ssr|0x80)&~4; }
  if(sci[c].h!=sci[c].t&&(scr&0x10)){ sci[c].rxc-=dc; if(sci[c].rxc<=0){ if(*ssr&0x40){ sci[c].rxc=bitcyc(c); }  /* model flow control: hold rather than overrun */
      else { IO(SCB[c]+5)=sci[c].q[sci[c].t]; sci[c].t=(sci[c].t+1)&8191; *ssr|=0x40; sci[c].rxc=framecyc(c); } } } }
/* ---- TPU ---- */
static const u16 TB[6]={0xff10,0xff20,0xff30,0xfe80,0xfe90,0xfea0}; static u32 tacc[6];
static const u16 TD[6][8]={{1,4,16,64,0,0,0,0},{1,4,16,64,0,0,256,0},{1,4,16,64,0,0,0,1024},{1,4,16,64,0,1024,256,4096},{1,4,16,64,0,0,1024,0},{1,4,16,64,0,0,256,0}};
static void tpu_tick(int c,int dc){ if(!(IO(0xfeb0)>>c&1))return; u16 b=TB[c]; u8 tcr=IO(b); int d=TD[c][tcr&7]; if(!d)return; tacc[c]+=dc; u32 n=tacc[c]/d; if(!n)return; tacc[c]%=d;
  u32 cnt=IO16(b+6), old=cnt; cnt+=n; u8*tsr=&IO(b+5); int ng=(c==0||c==3)?4:2, clr=tcr>>5&7; int per=0x10000;
  int cg = clr==1?0:clr==2?1:clr==5?2:clr==6?3:-1; if(cg>=0){ int g=IO16(b+8+2*cg); if(old<=(u32)g) per=g+1; }
  for(int i=0;i<ng;i++){ u32 g=IO16(b+8+2*i); if((old<g&&cnt>=g)||(cnt>=(u32)per&&g<=cnt-per)) *tsr|=1<<i; }
  if(cnt>=(u32)per){ if(per==0x10000)*tsr|=0x10; cnt=(cnt-per)%per; } IO(b+6)=cnt>>8; IO(b+7)=cnt; }
/* ---- 8-bit timers, two pairs ---- */
static const u16 MB[2]={0xff68,0xfdc0}; static u32 macc[2][2];
static int tmr_one(u16 b,int i,int n){ int ov=0; u8 tcr=IO(b+i); while(n--){ u8 c=IO(b+8+i); if((tcr>>3&3)==1&&c==IO(b+4+i))c=0; else if((tcr>>3&3)==2&&c==IO(b+6+i))c=0; else if(++c==0){IO(b+2+i)|=0x20;ov++;} IO(b+8+i)=c; if(c==IO(b+4+i))IO(b+2+i)|=0x40; if(c==IO(b+6+i))IO(b+2+i)|=0x80; } return ov; }
/* counters jump straight to just before the next compare match or overflow, then take single steps across it */
static u32 dist(u32 c,u32 t,u32 m){ u32 d=(t-c)&m; return d?d:m+1; }
static u32 tmr_gap(u16 b,int i,int wide){ u32 m=wide?0xffff:0xff, c=wide?IO16(b+8):IO(b+8+i), a=wide?IO16(b+4):IO(b+4+i), z=wide?IO16(b+6):IO(b+6+i), d=dist(c,a,m), e=dist(c,z,m); if(e<d)d=e; e=dist(c,0,m); if(e<d)d=e; if(c==a||c==z)d=1; return d; }
static const int TMD[4]={0,8,64,8192};
static void tmr_tick(int p,int dc){ u16 b=MB[p]; int c0=IO(b)&7,c1=IO(b+1)&7;
  if(c0==4){ if(c1<1||c1>3)return; macc[p][1]+=dc; u32 n=macc[p][1]/TMD[c1]; macc[p][1]%=TMD[c1]; int clr=IO(b)>>3&3;   /* 16-bit cascade */
    while(n){ u32 g=tmr_gap(b,0,1), c=IO16(b+8); if(g>1&&n>1){ u32 k=g-1<n?g-1:n-1; c+=k; n-=k; IO(b+8)=c>>8; IO(b+9)=c; continue; } n--;
      if(clr==1&&c==(u32)IO16(b+4))c=0; else if(clr==2&&c==(u32)IO16(b+6))c=0; else c=(c+1)&0xffff,(c||(IO(b+2)|=0x20)); IO(b+8)=c>>8;IO(b+9)=c; if(c==(u32)IO16(b+4))IO(b+2)|=0x40; if(c==(u32)IO16(b+6))IO(b+2)|=0x80; } return; }
  for(int i=0;i<2;i++){ int k=i?c1:c0; if(k<1||k>3)continue; macc[p][i]+=dc; u32 n=macc[p][i]/TMD[k]; macc[p][i]%=TMD[k]; while(n){ u32 g=tmr_gap(b,i,0); if(g>1&&n>1){ u32 q=g-1<n?g-1:n-1; IO(b+8+i)+=q; n-=q; continue; } n--; tmr_one(b,i,1); } } }
/* ---- ADC ---- */
static s32 adct;
static void adc_tick(int dc){ u8*cs=&IO(0xff98); if(!(*cs&0x20)||(adct-=dc)>0)return; int mux=(IO(0xff00)>>6)&3, ch=*cs&15;   /* analogue switch ADC1 = P1.6, ADC2 = P1.7 (pins 125/126, measured: the firmware cycles them); only AN4 (AXC) and AN5 (AYC) go through it */ int lo=ch,hi=ch; if(*cs&0x10)lo=ch&~3;
  for(int i=lo;i<=hi;i++){ u16 v=i<8?adc_in[(i==4||i==5)?mux:0][i]<<6:0; IO(0xff90+2*(i&3))=v>>8; IO(0xff91+2*(i&3))=v; } *cs|=0x80; if(!(*cs&0x10))*cs&=~0x20; else adct=266*(hi-lo+1); }
static void hw_tick(int dc){ for(int i=0;i<4;i++)sci_tick(i,dc); for(int i=0;i<6;i++)tpu_tick(i,dc); tmr_tick(0,dc); tmr_tick(1,dc); adc_tick(dc); }
/* ---- event clock: peripherals are brought up to date only when something is due or a register is touched ---- */
static u64 synced; static u32 due; static int look;   /* look: interrupt lines may have changed */
static u32 next_event(void){ u32 n=100000; 
#define MINI(x) do{ s64 q=(x); if(q<1)q=1; if(q<n)n=q; }while(0)
  for(int c=0;c<4;c++){ if(sci[c].busy)MINI(sci[c].txc); else if((IO(SCB[c]+2)&0x20)&&!(IO(SCB[c]+4)&0x80))MINI(1); if(sci[c].h!=sci[c].t&&(IO(SCB[c]+2)&0x10))MINI(sci[c].rxc); }
  for(int c=0;c<6;c++){ if(!(IO(0xfeb0)>>c&1))continue; u16 b=TB[c]; u8 tcr=IO(b); int d=TD[c][tcr&7]; if(!d)continue; u32 cnt=IO16(b+6); int ng=(c==0||c==3)?4:2,clr=tcr>>5&7,per=0x10000,cg=clr==1?0:clr==2?1:clr==5?2:clr==6?3:-1; if(cg>=0){ int g=IO16(b+8+2*cg); if(cnt<=(u32)g)per=g+1; }
    u32 k=per-cnt; for(int i=0;i<ng;i++){ u32 g=IO16(b+8+2*i); if(g>cnt&&g-cnt<k)k=g-cnt; } MINI((s64)k*d-tacc[c]); }
  for(int p=0;p<2;p++){ u16 b=MB[p]; int c0=IO(b)&7,c1=IO(b+1)&7; if(c0==4){ if(c1>=1&&c1<=3)MINI((s64)tmr_gap(b,0,1)*TMD[c1]-macc[p][1]); } else for(int i=0;i<2;i++){ int k=i?c1:c0; if(k>=1&&k<=3)MINI((s64)tmr_gap(b,i,0)*TMD[k]-macc[p][i]); } }
  if(IO(0xff98)&0x20)MINI(adct); return n; }
static void sync(void){ u32 d=cpu.cyc-synced; if(d){ synced=cpu.cyc; hw_tick(d); look=1; due=due>d?due-d:0; } }
void hw_poke(void){ due=0; look=1; }
u8 *pcmap;   /* CLI 'pcmap on' / 'pcmap FILE': one byte per ROM halfword, 1 = an instruction started there (coverage) */
void machine_run(u64 end){ static u8 xr,cc; while(cpu.cyc<end){ if(dsp_on&&cpu.cyc-dsp_last>=256) dsp_catchup(); if(cpu.sleeping){ u64 t=synced+due; cpu.cyc= t>cpu.cyc?(t<end?t:end):cpu.cyc+1; } else { if(pcmap&&cpu.pc<0x40000) pcmap[cpu.pc>>1]=1; h8s_step(); } if(machine_stop)return;
    if(cpu.cyc-synced>=due){ sync(); due=next_event(); } if(look||cpu.exr!=xr||cpu.ccr!=cc){ if(look||cpu.exr!=xr||((cpu.ccr^cc)&IF_)) { look=0; hw_irq(); } xr=cpu.exr; cc=cpu.ccr; } } }
/* ---- interrupt controller ---- */
static int best,bestp;
static inline void req(int on,int vec,int pri){ if(on&&(pri>bestp||(pri==bestp&&vec<best))){best=vec;bestp=pri;} }
#define HI(a) (IO(a)>>4&7)
#define LO(a) (IO(a)&7)
int hw_irq(void){ best=0; bestp=intm2?(cpu.exr&7):((cpu.ccr&IF_)?99:0); int b0=bestp; if(!intm2&&!b0) bestp=-1; b0=bestp;
  u8 q=IO(0xfe15)&IO(0xfe14); if(q){ static const u8 pr[8][2]={{0,1},{0,0},{1,1},{1,1},{1,0},{1,0},{2,1},{2,1}}; for(int i=0;i<8;i++) req(q>>i&1,16+i,pr[i][1]?HI(0xfec0+pr[i][0]):LO(0xfec0+pr[i][0])); }
  { u8 c=IO(0xff98); req((c&0xc0)==0xc0,28,LO(0xfec4)); }
  static const u8 tv[6]={32,40,44,48,56,60}; for(int c=0;c<6;c++){ u8 f=IO(TB[c]+4)&IO(TB[c]+5)&0x1f; if(!f)continue; int p=(c&1)?LO(0xfec5+c/2):HI(0xfec5+c/2); for(int i=0;i<4;i++)req(f>>i&1,tv[c]+i,p); req(f>>4&1,tv[c]+((c==0||c==3)?4:2),p); }
  static const u8 mv[4]={64,68,92,96}; for(int i=0;i<4;i++){ u16 b=MB[i>>1]; u8 f=IO(b+(i&1))&IO(b+2+(i&1))&0xe0; if(!f)continue; int p=i==0?HI(0xfec8):i==1?LO(0xfec8):HI(0xfecb); req(f&0x40,mv[i],p); req(f&0x80,mv[i]+1,p); req(f&0x20,mv[i]+2,p); }
  static const u8 sv[4]={80,84,88,120}; for(int c=0;c<4;c++){ u8 r=IO(SCB[c]+2), s=IO(SCB[c]+4); int p=c==0?LO(0xfec9):c==1?HI(0xfeca):c==2?LO(0xfeca):HI(0xfece);
    req((r&0x40)&&(s&0x38),sv[c],p); req((r&0x40)&&(s&0x40),sv[c]+1,p); req((r&0x80)&&(s&0x80),sv[c]+2,p); req((r&4)&&(s&4),sv[c]+3,p); }
  if(!best)return 0; irq_count[best]++;
  if(best>=16&&best<24&&(IO16(0xfe12)>>(2*(best-16))&3)) IO(0xfe15)&=~(1<<(best-16));  /* edge-sensed: cleared on acceptance */
  h8s_exception(best,bestp); return 1; }
/* H8S/2338 register address -> the internal model's address (the model keeps the H8S/2633 layout it was written for).
   Source: Hitachi H8S/2339, H8S/2338 Series Reference Manual ADE-602-162A, register list. */
static u32 x2338(u32 a){ a&=0xffff;
  if(a>=0xffd0) return a-0xffd0+0xff10;             /* TPU0..2 */
  if(a==0xffc0) return 0xfeb0;                      /* TSTR */
  if(a==0xffc1) return 0xfeb1;                      /* TSYR */
  if(a>=0xffb0&&a<=0xffb9) return a-0xffb0+0xff68;  /* TMR0/1 */
  if(a>=0xfeb0&&a<=0xfebf) return a-0xfeb0+0xfe30;  /* DDR */
  if(a>=0xff60&&a<=0xff6f) return a-0xff60+0xff00;  /* DR */
  if(a>=0xff50&&a<=0xff5f) return a-0xff50+0xffb0;  /* PORT */
  if(a>=0xfec4&&a<=0xfece) return a-4;              /* IPRA..K */
  if(a==0xff2c||a==0xff2d) return a-0xff2c+0xfe12;  /* ISCR */
  if(a==0xff2e) return 0xfe14; if(a==0xff2f) return 0xfe15;   /* IER ISR */
  if(a==0xff39) return 0xfde5; if(a==0xff3b) return 0xfde7;   /* SYSCR MDCR */
  if((a>=0xff00&&a<=0xff3f)||(a>=0xfe30&&a<=0xfe3f)||(a>=0xfec0&&a<=0xfecf)||(a>=0xfe10&&a<=0xfe17)||a==0xfde5||a==0xfde7||(a>=0xff68&&a<=0xff71)||(a>=0xffb0&&a<=0xffbf)||(a>=0xfdc0&&a<=0xfdd7)||a==0xfeb0||a==0xfeb1) return a-0x1000;  /* park */
  return a; }
/* ---- on-chip register bus ---- */
u32 io_seen[0x10000/32]; u32 io_rpc[0x10000],io_wpc[0x10000];
static u8 io_rd(u32 a){ a&=0xffff; io_seen[a>>5]|=1u<<(a&31); if(!io_rpc[a])io_rpc[a]=cpu.pc|0x1000000; if(a<0xffb0||a>0xffbf) sync(); switch(a){
  case 0xffb0: case 0xffb1: case 0xffb2: case 0xffb4: case 0xffb5: case 0xffb6: case 0xffb7: case 0xffb8: return port_pins(a-0xffaf); case 0xffb3: return pin_in[4];
  case 0xffb9: case 0xffba: case 0xffbb: case 0xffbc: case 0xffbd: case 0xffbe: return port_pins(10+a-0xffb9); case 0xffbf: return port_pins(0);
  case 0xfde7: return 0x86; /* MDCR: mode 6 */ }
  return IO(a); }
static void io_wr(u32 a,u8 v){ a&=0xffff; io_seen[a>>5]|=1u<<(a&31); if(!io_wpc[a])io_wpc[a]=cpu.pc|0x1000000; sync(); hw_poke(); u8 o=IO(a); if(a>=0xffb0&&a<=0xffbf)return;
  for(int c=0;c<4;c++){ if(a==(u32)SCB[c]+4){ IO(a)=(o&v&0xf8)|(o&6)|(v&1); if(!(IO(a)&0x80))IO(a)&=~4; return; } if(a==(u32)SCB[c]+5)return; if(a==(u32)SCB[c]+2&&!(v&0x20))IO(a+2)|=0x84; }
  for(int c=0;c<6;c++) if(a==(u32)TB[c]+5){ IO(a)=(o&v&0x3f)|(o&0xc0); return; }
  if(a==0xff6a||a==0xff6b||a==0xfdc2||a==0xfdc3){ IO(a)=(o&v&0xe0)|(v&0x1f); return; }
  if(a==0xfe15){ IO(a)=o&v; return; }
  if(a>=0xff90&&a<0xff98)return;
  if(a==0xff98){ IO(a)=(o&v&0x80)|(v&0x7f); if((v&0x20)&&!(o&0x20))adct=266; return; }
  IO(a)=v;
  if(a==0xfde5) intm2=(v>>4&3)==2;
  if(a==0xff00) ee_update(); (void)dsp_boot;
  if(trace_io>1&&o!=v&&((a>=0xff00&&a<=0xff0f)||(a>=0xfe30&&a<=0xfe3f))) TRACE("[%.6f] IO %04x %02x->%02x pc=%05x\n",(double)cpu.cyc/CLK,a,o,v,cpu.pc); }
#ifndef TS480_WEB
u32 rwatch_a=0; u32 rwatch_pc[64]; u32 rwatch_n[64]; int rwatch_k;   /* CLI 'rwatch ADDR': distinct PCs that read one RAM byte */
static void rwatch_hit(void){ for(int i=0;i<rwatch_k;i++) if(rwatch_pc[i]==cpu.pc){ rwatch_n[i]++; return; } if(rwatch_k<64){ rwatch_pc[rwatch_k]=cpu.pc; rwatch_n[rwatch_k++]=1; } }
#define RWATCH(a) if(rwatch_a&&(a)==rwatch_a) rwatch_hit();
#else
#define RWATCH(a)
#endif
u8 rd8(u32 a){ a&=0xffffff; RWATCH(a) if(a<0x40000)return rom[a]; if(a>=0xffdc00&&a<0xfffc00)return ram[a-0xffdc00]; cpu.cyc++; if(a>=0xfff800)return io_rd(x2338(a)); cpu.cyc+=2; ext_hits++; ext_last=a; return ext_rd(a); }
u32 watch_lo=1,watch_hi=0; int watch_n=40;
void wr8(u32 a,u8 v){ 
#ifndef TS480_WEB
  if(a>=watch_lo&&a<=watch_hi&&watch_n>0){ watch_n--; printf("[%.6f] W %06x=%02x pc=%05x ret=%02x%02x%02x\n",(double)cpu.cyc/CLK,a,v,cpu.pc,ram[(cpu.er[7]-0xffdc00+1)&0x1fff],ram[(cpu.er[7]-0xffdc00+2)&0x1fff],ram[(cpu.er[7]-0xffdc00+3)&0x1fff]); } 
#endif
  a&=0xffffff; if(a>=0xffdc00&&a<0xfffc00){ram[a-0xffdc00]=v;return;} cpu.cyc++; if(a>=0xfff800){io_wr(x2338(a),v);return;} cpu.cyc+=2; ext_hits++; ext_last=a; if(a>=0x40000)ext_wr(a,v); }
u16 rd16(u32 a){ a&=0xfffffe; cpu.cyc++; return rd8(a)<<8|rd8(a+1); }
void wr16(u32 a,u16 v){ a&=0xfffffe; cpu.cyc++; wr8(a,v>>8); wr8(a+1,v); }
void hw_reset(void){ memset(io,0,sizeof io); for(int c=0;c<4;c++){ IO(SCB[c]+1)=0xff; IO(SCB[c]+3)=0xff; IO(SCB[c]+4)=0x84; } for(int i=0;i<15;i++)IO(0xfec0+i)=0x77; for(int c=0;c<6;c++){ IO(TB[c]+5)=0xc0; IO(TB[c]+4)=0x40; for(int i=8;i<((c==0||c==3)?16:12);i++)IO(TB[c]+i)=0xff; }
  for(int p=0;p<2;p++)for(int i=4;i<8;i++)IO(MB[p]+i)=0xff; IO(0xfde5)=1; IO(0xfed0)=0xff; IO(0xfed1)=0xff; intm2=0; dsp_on=0; dsp_debt=0; dsp_last=0; dsp_instr=0; dsp_idle=0; dsp_skipped=0; dsp_frames=0; memset(dma_reg,0,sizeof dma_reg); memset(dma_idx,0,sizeof dma_idx); memset(&ee,0,sizeof ee); memset(sci,0,sizeof sci); adct=0; h8s_reset(); synced=cpu.cyc; due=0; look=1; machine_stop=0; }
/* idle board: nothing pressed, thermistors cool, K-type strap */
void board_defaults_ts2k(void);
/* model straps (measured from the firmware's behaviour, V1.02-V1.07): TYPX = P9.4, TYPY = P5.5. Both high: 200 W class, no tuner (HX).
   One low: 100 W class, tuner (SAT). Both low: 10 W class. Market code TYP0-7 = port B (left at FF). CAT CTS input = P6.0, low = PC may receive. */
int board_hx;
void board_model(int hx){ board_hx=hx; set_pin(P9,4,1); set_pin(5,5,hx?1:0); }
/* P6.7 = transmit request (high = PTT pressed: read at 0x1D3C8; low at rest), P6.6 = transmit permit, low = allowed (0x1D36E, xor menu 0x39). Measured by running
   the firmware: with both low, CAT TX; sets the TX flag H'FFF6BB and IF reports TX; with P6.7 high from power-on the firmware holds a TX request all the time. */
void board_defaults(void){ memset(pin_in,0xff,16); pin_in[6]&=~(1|0x40|0x80); pin_in[5]=board_hx?0xff:0xdf; for(int m=0;m<4;m++)for(int c=0;c<8;c++)adc_in[m][c]=512; adc_in[0][6]=0;
  /* AYC (AN5) at switch states 0/1 = MUP/MDN, the mic key lines (thresholds 0xAB/0x200/0x355 at 0x0A70-0x0C22): 1023 = no mic key held. At 512 the firmware saw mic PF4
     (RX monitor) held, which forced the squelch open (measured) */
  adc_in[0][5]=adc_in[1][5]=1023; m_env=0;
  /* HX (200 W) runs from two supplies: the firmware (0x13D4-0x153A, V1.07) compares the supply-voltage A/D words H'FFF174 (VDT1, mux 0 ch 0) and H'FFF176 (VDT2, ch 1)
     and refuses transmit (H'FFF673 bit 6) unless ch 1 > 0x258 and the two agree within 0x4E (block above 0x5D; above 0x3E6 = over-voltage). 700 on both = our stand-in
     for two healthy supplies (the volts-per-count scale is not known). Measured: with this the HX keys like the SAT. */
  if(board_hx) adc_in[0][0]=adc_in[0][1]=700; }
void board_defaults_ts2k(void){ memset(pin_in,0xff,16); pin_in[P9]=0xef; pin_in[PB]=0x7f; pin_in[P4]=0; latch_in[0]=0; latch_in[1]=4; for(int m=0;m<4;m++)for(int c=0;c<8;c++)adc_in[m][c]=0; adc_in[3][5]=adc_in[2][5]=1023; for(int m=0;m<4;m++)adc_in[m][6]=900; /* mux 3..0 = MPU/THHF, MDN/THU, ALC/TH12, -/TEST; keys pulled up, NTC thermistors cool */ }
