/* ts480emu - command driven front end.  usage: ts480emu ROM [-hx] [-dsp] [-e eeprom.bin] < script   (default model TS-480SAT)
   script: run SEC | key C V | dial N | knob N | display | press-power | pin PORT BIT V | adc MUX CH VAL | tx CH TEXT | txh CH HEX.. | peek ADDR N | poke ADDR HEX.. |
           latch N VAL | alive 0|1 | trace io|hpi|sci N | regs | irqs | save FILE | dsp N ADDR CNT | dspw N ADDR VAL | echo TEXT */
#include "machine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int tsci=0, bad;
#include <math.h>
static double rx_f, rx_amp; static int rx_word; static FILE*wav; static u32 wav_n; static struct { double s,ss; int mx; } ost[2]; static u64 rx_t;
extern s16 dsp_rx[2], dsp_out[2]; extern void (*dsp_frame_cb)(void);
static void frame_cb(void){ /* called before the frame's words move: dsp_out holds the previous frame's output */
  double v=rx_amp*sin(2*M_PI*rx_f*rx_t++/12000.0); dsp_rx[0]=dsp_rx[1]=0; if(rx_amp) dsp_rx[rx_word&1]=(s16)v; if(rx_word==2){ dsp_rx[0]=dsp_rx[1]=(s16)v; }
  if(wav){ fwrite(dsp_out,2,2,wav); wav_n++; for(int k=0;k<2;k++){ ost[k].s+=dsp_out[k]; ost[k].ss+=(double)dsp_out[k]*dsp_out[k]; if(abs(dsp_out[k])>ost[k].mx) ost[k].mx=abs(dsp_out[k]); } } }
static double now(void){ return (double)cpu.cyc/CLK; }
void illegal(u32 pc,u16 op){ printf("[%.6f] ILLEGAL %04x at %06x\n",now(),op,pc); bad=machine_stop=1; }
static u8 line[4][512]; static int ln[4];
static void flushl(int c){ if(!ln[c])return; printf("[%.6f] SCI%d>",now(),c); for(int i=0;i<ln[c];i++)printf(" %02x",line[c][i]); printf("  |"); for(int i=0;i<ln[c];i++)putchar(line[c][i]>=32&&line[c][i]<127?line[c][i]:'.'); puts("|"); ln[c]=0; }
static void tx(int c,u8 b){ if(!(tsci>>c&1))return; line[c][ln[c]++]=b; if(c==0&&b==13){ int n=panel_len(line[0]); if(n>=0&&ln[0]<n+2)return; } if(b==13||(c>=1&&b==';')||ln[c]>=500)flushl(c); }
static int alive; static u64 alive_at;   /* 'alive 1': panel keep-alive as in the web engine (S0000 every 250 ms after 1.5 s) */
static void run(double s){ u64 end=cpu.cyc+(u64)(s*CLK); while(!bad&&cpu.cyc<end){ u64 e=end; if(alive){ if(alive_at<CLK*3/2)alive_at=CLK*3/2; if(alive_at<e)e=alive_at; } machine_run(e); if(machine_stop)break;
    if(alive&&cpu.cyc>=alive_at){ panel_dial(0); alive_at+=CLK/4; } } }
int main(int ac,char**av){ FILE*f=fopen(av[1],"rb"); if(!f||fread(rom,1,0x40000,f)!=0x40000){fprintf(stderr,"rom?\n");return 1;} fclose(f); memset(eeprom,0xff,sizeof eeprom);
  for(int i=2;i<ac;i++){ if(!strcmp(av[i],"-hx"))board_hx=1; if(!strcmp(av[i],"-dsp"))real_dsp=1; }
  for(int i=2;i+1<ac;i++) if(!strcmp(av[i],"-e")){ if((f=fopen(av[++i],"rb"))){ if(fread(eeprom,1,16384,f)!=16384)fprintf(stderr,"short eeprom\n"); fclose(f);} }
  setvbuf(stdout,0,_IOLBF,0); board_defaults(); sci_tx=tx; dsp_frame_cb=frame_cb; hw_reset();
  char l[8192]; while(fgets(l,sizeof l,stdin)&&!bad){ char*c=strtok(l," \n"),*a; if(!c||*c=='#')continue;
#define A (a=strtok(0," \n"),a?a:"0")
#define H strtoul(A,0,16)
    if(!strcmp(c,"run"))run(atof(A)); else if(!strcmp(c,"press-power")){ set_pin(P1,4,0); run(0.3); set_pin(P1,4,1); }
    else if(!strcmp(c,"pin")){ char*p=A; int n=*p>='A'?(*p=='G'?0:*p-'A'+10):atoi(p); int b=atoi(A); set_pin(n,b,atoi(A)); }
    else if(!strcmp(c,"adc")){ int m=atoi(A),h=atoi(A); adc_in[m&3][h&7]=atoi(A); }
    else if(!strcmp(c,"tx")){ int h=atoi(A); a=strtok(0,"\n"); if(a)sci_rx(h,(u8*)a,strlen(a)); }
    else if(!strcmp(c,"txh")){ int h=atoi(A); while((a=strtok(0," \n"))){ u8 b=strtoul(a,0,16); sci_rx(h,&b,1);} }
    else if(!strcmp(c,"peek")){ u32 x=H; int n=H; printf("%06x:",x); while(n--)printf(" %02x",rd8(x++)); puts(""); }
    else if(!strcmp(c,"poke")){ u32 x=H; while((a=strtok(0," \n")))wr8(x++,strtoul(a,0,16)); }
    else if(!strcmp(c,"latch")){ int n=atoi(A); latch_in[n&1]=H; }
    else if(!strcmp(c,"trace")){ char*k=A; int v=atoi(A); if(!strcmp(k,"io"))trace_io=v; else if(!strcmp(k,"hpi"))trace_hpi=v; else tsci=v; }
    else if(!strcmp(c,"regs")){ printf("[%.6f] pc=%06x ccr=%02x exr=%02x sleep=%d",now(),cpu.pc,cpu.ccr,cpu.exr,cpu.sleeping); for(int i=0;i<8;i++)printf(" er%d=%08x",i,cpu.er[i]); puts(""); }
    else if(!strcmp(c,"ext")){ extern u64 ext_hits; extern u32 ext_last; extern int hpi_boots; extern unsigned short dsp_entry; extern u64 hpi_writes; printf("ext hits %llu last %06x hpi writes %llu boots %d entry %04x\n",(unsigned long long)ext_hits,ext_last,(unsigned long long)hpi_writes,hpi_boots,dsp_entry); }
    else if(!strcmp(c,"iomap")){ extern u32 io_rpc[],io_wpc[]; for(int i=0xf800;i<0x10000;i++) if(io_rpc[i]||io_wpc[i]) printf("io %04x r:%05x w:%05x val %02x\n",i,io_rpc[i]&0xffffff,io_wpc[i]&0xffffff,io_get(i)); }
    else if(!strcmp(c,"irqs")){ for(int i=0;i<256;i++)if(irq_count[i])printf(" v%d:%llu",i,(unsigned long long)irq_count[i]); puts(""); }
    else if(!strcmp(c,"save")){ f=fopen(A,"wb"); fwrite(eeprom,1,8192,f); fclose(f); }
    else if(!strcmp(c,"dspdump")){ f=fopen(A,"wb"); fwrite(dspmem[0],2,65536,f); fclose(f); }
    else if(!strcmp(c,"dsp")){ int n=atoi(A)-1; u32 x=H; int k=H; printf("DSP%d %04x:",n+1,x); while(k--)printf(" %04x",dspmem[n&1][x++&0xffff]); puts(""); }
    else if(!strcmp(c,"dspw")){ int n=atoi(A)-1; u32 x=H; dspmem[n&1][x&0xffff]=H; }
    else if(!strcmp(c,"watch")){ extern u32 watch_lo,watch_hi; extern int watch_n; watch_lo=H; watch_hi=watch_lo+H-1; watch_n=40; a=strtok(0," \n"); if(a)watch_n=atoi(a); }
    else if(!strcmp(c,"key")){ char*k=A; char*v=A; panel_key(*k,*v); }
    else if(!strcmp(c,"dial")){ panel_dial(atoi(A)); } else if(!strcmp(c,"knob")){ panel_knob(atoi(A)); } else if(!strcmp(c,"multi")){ panel_multi(atoi(A)); } else if(!strcmp(c,"pot8")){ char*k=A; panel_pot8(*k,strtol(A,0,0)); } else if(!strcmp(c,"pot")){ char*k=A; panel_pot(*k,strtol(A,0,0)); }
    else if(!strcmp(c,"display")){ for(int i=32;i<128;i++) if(panel_field[i][0]){ printf("field %c:",i); for(int j=0;j<16&&panel_field[i][j];j++){ u8 x=panel_field[i][j]; if(x>=32&&x<127)putchar(x); else printf("<%02x>",x);} puts(""); } }
    else if(!strcmp(c,"dspstat")){ extern void c54_status(void); extern u64 dsp_skipped; extern int dsp_idle; c54_status(); printf("DSP idle %d, skipped %llu instructions\n",dsp_idle,(unsigned long long)dsp_skipped); extern u32 hpic_writes[256]; for(int i=0;i<256;i++) if(hpic_writes[i]) printf("HPIC %02x x%u\n",i,hpic_writes[i]); }
    else if(!strcmp(c,"dspio")){ extern u32 dio_w[],dio_r[],dsub_w[3][0x40]; extern u16 dio_last[],dsub_last[3][0x40]; for(int i=0x20;i<0x60;i++) if(dio_w[i]||dio_r[i]) printf("MMR %02x w%u r%u last %04x\n",i,dio_w[i],dio_r[i],dio_last[i]);
      for(int k=0;k<3;k++) for(int i=0;i<0x40;i++) if(dsub_w[k][i]) printf("%s sub %02x w%u last %04x\n",k==0?"McBSP0":k==1?"McBSP1":"DMA",i,dsub_w[k][i],dsub_last[k][i]); }
    else if(!strcmp(c,"rxtone")){ rx_f=atof(A); rx_amp=atof(A); rx_word=atoi(A); }
    else if(!strcmp(c,"dspaudio")){ char*fn=A; double sec=atof(A); wav=fopen(fn,"wb"); static const u8 hdr[44]={0}; fwrite(hdr,1,44,wav); wav_n=0; for(int k=0;k<2;k++){ ost[k].s=0; ost[k].ss=0; ost[k].mx=0; } run(sec);
      u32 bytes=wav_n*4; u8 h[44]={'R','I','F','F'}; u32 v; v=36+bytes; memcpy(h+4,&v,4); memcpy(h+8,"WAVEfmt ",8); v=16; memcpy(h+16,&v,4); u16 x=1; memcpy(h+20,&x,2); x=2; memcpy(h+22,&x,2); v=12000; memcpy(h+24,&v,4); v=48000; memcpy(h+28,&v,4); x=4; memcpy(h+32,&x,2); x=16; memcpy(h+34,&x,2); memcpy(h+36,"data",4); memcpy(h+40,&bytes,4);
      fseek(wav,0,SEEK_SET); fwrite(h,1,44,wav); fclose(wav); wav=0; for(int k=0;k<2;k++) printf("DSP out word %d: frames %u mean %.1f rms %.1f max %d\n",k,wav_n,wav_n?ost[k].s/wav_n:0,wav_n?sqrt(ost[k].ss/wav_n-(ost[k].s/wav_n)*(ost[k].s/wav_n)):0,ost[k].mx); }
    else if(!strcmp(c,"dspbio")){ extern void c54_setbio(int); c54_setbio(atoi(A)); }
    else if(!strcmp(c,"dspwatch")){ extern unsigned short dw_lo,dw_hi; extern int dw_n; dw_lo=H; dw_hi=dw_lo+H-1; dw_n=0; }
    else if(!strcmp(c,"dspwatched")){ extern struct dwent { unsigned short pc,a; unsigned char w; unsigned n; unsigned short v; } dw_tab[]; extern int dw_n; for(int i=0;i<dw_n;i++) printf("DSP %s %04x at pc %04x x%u last %04x\n",dw_tab[i].w?"wr":"rd",dw_tab[i].a,dw_tab[i].pc,dw_tab[i].n,dw_tab[i].v); }
    else if(!strcmp(c,"dspport")){ extern unsigned short dsp_port0; dsp_port0=H; }
    else if(!strcmp(c,"pcmap")){ extern u8 *pcmap; a=strtok(0," \n"); if(a&&!strcmp(a,"on")){ if(!pcmap) pcmap=calloc(0x20000,1); } else if(a&&pcmap){ FILE *f=fopen(a,"wb"); if(f){ fwrite(pcmap,1,0x20000,f); fclose(f); } } }
    else if(!strcmp(c,"rwatch")){ extern u32 rwatch_a,rwatch_pc[],rwatch_n[]; extern int rwatch_k; a=strtok(0," \n"); if(a){ rwatch_a=strtoul(a,0,16); rwatch_k=0; } else for(int i=0;i<rwatch_k;i++) printf("R %06x pc=%05x x%u\n",rwatch_a,rwatch_pc[i],rwatch_n[i]); }
    else if(!strcmp(c,"swr")){ extern double ant_swr; ant_swr=atof(A); if(ant_swr<1)ant_swr=1; }
    else if(!strcmp(c,"alive")){ alive=atoi(A); }
    else if(!strcmp(c,"echo")){ a=strtok(0,"\n"); puts(a?a:""); } else printf("? %s\n",c); }
  for(int i=0;i<4;i++)flushl(i); return bad; }
