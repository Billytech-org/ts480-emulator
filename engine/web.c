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
void X(e_reset)(int hx){ bad=0; no=0; board_hx=hx; board_defaults(); sci_tx=tx; hw_reset(); memset(panel_field,0,sizeof panel_field); }
void X(e_pin)(int p,int b,int v){ set_pin(p,b,v); }
void X(e_rx)(int c,int b){ u8 x=b; sci_rx(c,&x,1); }
void X(e_key)(int k,int v){ panel_key(k,v); } void X(e_dial)(int n){ panel_dial(n); } void X(e_knob)(int n){ panel_knob(n); }
void X(e_run)(u32 us){ if(!bad) machine_run(cpu.cyc+(u64)us*CLK/1000000); }
