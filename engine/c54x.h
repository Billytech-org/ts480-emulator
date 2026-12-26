/* TMS320C54x core (work in progress) */
#ifndef C54X_H
#define C54X_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef struct { s64 a,b; u16 t,trn,st0,st1,pmst,imr,ifr,bk,brc,rsa,rea,xpc,pc; u16 ar[9]; /* ar[8] = SP */
  s32 rc; u32 rptn; int idle,halt,xc_skip,banz_nz,bio,biopoll; u32 nwr, nirq; u16 pcmin,pcmax; /* bio: pin level, 1 = high */ u32 bad; u64 cyc; u16 *mem;
  u16 (*io_rd)(u16 a); void (*io_wr)(u16 a,u16 v); u16 (*port_rd)(u16 pa); void (*port_wr)(u16 pa,u16 v); } C54;
extern C54 c54;
void c54_reset(void); void c54_run(u64 n); void c54_step(void); void c54_fx(u16 pc,u16 op); void c54_step_dry(void);
u16 c54_rd(u16 a); void c54_irq(int k);   /* raise IFR bit k (9 = HPINT) */
 void c54_wr(u16 a,u16 v);
#endif
