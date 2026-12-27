/* Differential test harness: runs a flat H8S code image in our core (engine/h8s.c) with a plain 16 MB-wrapped 64 KB memory and prints a memory range in hex.
   usage: h8s_diff CODE.bin LOAD_ADDR DUMP_ADDR DUMP_LEN   (stops at SLEEP or after 10 M instructions) */
#include "../engine/h8s.h"
#include <stdio.h>
#include <stdlib.h>
u8 rom[0x40000]; static u8 mem[0x10000];
u8 rd8(u32 a){ return mem[a&0xffff]; } u16 rd16(u32 a){ a&=~1u; return mem[a&0xffff]<<8|mem[(a+1)&0xffff]; }
void wr8(u32 a,u8 v){ mem[a&0xffff]=v; } void wr16(u32 a,u16 v){ a&=~1u; mem[a&0xffff]=v>>8; mem[(a+1)&0xffff]=v; }
void illegal(u32 pc,u16 op){ fprintf(stderr,"illegal %04x at %06x\n",op,pc); exit(2); }
int main(int ac,char**av){ if(ac<5) return 1; FILE*f=fopen(av[1],"rb"); if(!f) return 1; u32 la=strtoul(av[2],0,0); size_t n=fread(mem+la,1,0x10000-la,f); fclose(f);
  for(size_t i=0;i<n;i++) rom[la+i]=mem[la+i];   /* our core fetches below H'40000 from rom[]: without this the code ran at the alias H'40000+LOAD after a NOP sled */
  { extern int intm2; intm2=1; }   /* interrupt control mode 2, as the TS-480 firmware sets (SYSCR 0x25): RTE pops EXR */
  cpu.ccr=0x80; cpu.exr=0x7f; cpu.pc=la; for(long i=0;i<10000000&&!cpu.sleeping;i++) h8s_step();
  u32 d=strtoul(av[3],0,0), k=strtoul(av[4],0,0); for(u32 i=0;i<k;i++) printf("%02x",mem[(d+i)&0xffff]); puts(""); return cpu.sleeping?0:3; }
