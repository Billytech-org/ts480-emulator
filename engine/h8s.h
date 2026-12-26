/* H8S/2600 CPU core (advanced mode) - TS-480 emulator */
#ifndef H8S_H
#define H8S_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef struct { u32 er[8]; u32 pc; u8 ccr, exr; u32 mach, macl; u64 cyc; int sleeping; int halted; } Cpu;
extern Cpu cpu;
enum { CF=1, VF=2, ZF=4, NF=8, UF=16, HF=32, UIF=64, IF_=128 };
void h8s_reset(void);
void h8s_step(void);
void h8s_exception(int vec, int level);  /* level<0: keep mask (trap) */
/* bus, provided by the machine */
u8 rd8(u32 a); u16 rd16(u32 a); void wr8(u32 a, u8 v); void wr16(u32 a, u16 v);
extern u8 rom[0x40000];
extern int intm2;                        /* interrupt control mode 2 (EXR.I) */
void illegal(u32 pc, u16 op);
#endif
