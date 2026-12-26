/* TS-480 machine model */
#ifndef MACHINE_H
#define MACHINE_H
#include "h8s.h"
#define CLK 22118400ULL
typedef void (*TxFn)(int ch, u8 b);
void hw_reset(void);
void machine_run(u64 end_cycle);           /* run until the cycle counter reaches end_cycle, or machine_stop is set */
extern int machine_stop; void hw_poke(void);
void sci_rx(int ch, const u8 *p, int n);  /* queue bytes toward the H8S */
int  sci_rx_pending(int ch);
extern TxFn sci_tx, latch_cb; /* latch_cb(latch, new value) */
extern void (*beep_cb)(void);              /* the firmware asked DSP1 for a beep */
void board_defaults(void);
extern int board_hx; void board_model(int hx);   /* 0 = TS-480SAT (100 W, tuner), 1 = TS-480HX (200 W) */                 /* idle levels of pins, analogue inputs and straps */
int panel_len(const u8*msg);               /* payload bytes of a panel message, -1 = until 0D */
extern u8 panel_field[128][16]; extern int panel_seq;   /* last payload per main->panel field id, count of messages */
void panel_key(char cmd, char v);          /* panel stand-in: key cmd, v '1' press '0' release '3' held */
void panel_dial(int steps); void panel_knob(int steps); void panel_multi(int steps); void panel_pot8(char k,int v); void panel_pot(char k,int v);
                       /* byte completed by the H8S */
extern u8 pin_in[16];                      /* external level per port (1..G -> 1..16-1) */
extern u16 adc_in[4][8];                   /* [mux ADC2:ADC1][channel] 10-bit */
extern u8 latch_out[5], latch_in[2];
extern u8 eeprom[16384]; extern int ee_dirty;
extern u16 dspmem[2][65536];
extern u8 ram[0x4000], hiram[64];
extern int trace_io, trace_hpi;
extern int real_dsp, dsp_on;              /* run the firmware's own DSP program (work in progress) */
extern u64 irq_count[256];
int dsp2_load_tables(const char*fn);
void set_pin(int port, int bit, int v);
enum { P1=1,P3=3,P4=4,P7=7,P9=9,PA=10,PB=11,PC=12,PD=13,PE=14,PF=15,PG=0 };
u8 io_get(u32 a);
#endif
