/* WebAssembly front end: the page (worker) copies the image and settings in, runs slices of time, and reads back the panel fields and serial bytes. */
#include "machine.h"
#include <string.h>
#define X(name) __attribute__((export_name(#name))) name
static u8 out[65536]; static int no; static u32 bad;
void illegal(u32 pc,u16 op){ (void)op; bad=pc|0x80000000u; machine_stop=1; }
static void tx(int c,u8 b){ if(no<65534){ out[no++]=c; out[no++]=b; } }
u8* X(e_rom)(void){return rom;} u8* X(e_ee)(void){return eeprom;} u8* X(e_out)(void){return out;} u8* X(e_fields)(void){return &panel_field[0][0];}
int X(e_nout)(void){int n=no;no=0;return n;} u32 X(e_bad)(void){return bad;} int X(e_dirty)(void){int d=ee_dirty;ee_dirty=0;return d;} int X(e_seq)(void){return panel_seq;}
u32 X(e_ms)(void){return (u32)(cpu.cyc/(CLK/1000));}
/* audio: 12 kHz, one sample per codec frame. Out = DSP transmit word 0 (receive audio); in = codec receive word 0 (audio-band receiver signal) */
extern s16 dsp_rx[2], dsp_out[2]; extern void (*dsp_frame_cb)(void);
static u64 alive_at; static s16 aout[8192], ain[8192], ain_stage[4096]; static int nao, ai_r, ai_w;
static void frame_cb(void){ if(nao<8192) aout[nao++]=dsp_out[0]; dsp_rx[0]=dsp_rx[1]=0; if(ai_r!=ai_w){ dsp_rx[0]=ain[ai_r]; ai_r=(ai_r+1)&8191; } }
s16* X(e_aout)(void){return aout;} int X(e_naout)(void){int n=nao;nao=0;return n;} s16* X(e_ain)(void){return ain_stage;}
void X(e_ain_push)(int n){ if(n>4096)n=4096; for(int i=0;i<n;i++){ int nx=(ai_w+1)&8191; if(nx==ai_r) break; ain[ai_w]=ain_stage[i]; ai_w=nx; } }   /* the page writes n samples into e_ain() first */
int X(e_ain_level)(void){ return (ai_w-ai_r)&8191; }
void X(e_reset)(int hx,int dsp){ alive_at=0; real_dsp=dsp; dsp_frame_cb=frame_cb; nao=0; ai_r=ai_w=0; bad=0; no=0; board_hx=hx; board_defaults(); sci_tx=tx; hw_reset(); memset(panel_field,0,sizeof panel_field); }
void X(e_pin)(int p,int b,int v){ set_pin(p,b,v); }
int X(e_tx)(void){ return rd8(0xfff6bb); }   /* firmware's transmit flag (measured, H'FFF6BB) */
void X(e_rx)(int c,int b){ u8 x=b; sci_rx(c,&x,1); }
void X(e_key)(int k,int v){ panel_key(k,v); } void X(e_dial)(int n){ panel_dial(n); } void X(e_knob)(int n){ panel_multi(n); } void X(e_pot8)(int k,int v){ panel_pot8((char)k,v); } void X(e_rit)(int n){ panel_knob(n); } void X(e_pot)(int k,int v){ panel_pot((char)k,v); }
/* panel keep-alive (stand-in): the main CPU sends display changes to the panel only while the panel has talked within the last ~2 s (measured: silent from
   1.47 s after power-on without panel traffic; with any panel line every 0.3 s every meter change goes out at once). What the real panel sends when idle is
   not known; we send "S0000" (zero dial pulses, no effect) every 250 ms of emulated time after 1.5 s. */
void X(e_run)(u32 us){ if(bad) return; u64 end=cpu.cyc+(u64)us*CLK/1000000; while(cpu.cyc<end&&!bad){ u64 e=end;
    if(alive_at<CLK*3/2) alive_at=CLK*3/2; if(alive_at<e) e=alive_at; machine_run(e); if(cpu.cyc>=alive_at){ panel_dial(0); alive_at+=CLK/4; } } }
