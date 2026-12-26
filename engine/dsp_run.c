/* dsp_run DUMP.bin [STEPS] - run a DSP RAM image (as written by ts480emu 'dspdump', host-endian words) from H'2000 until an instruction not yet written */
#include "c54x.h"
#include <stdio.h>
#include <stdlib.h>
static u16 ram[65536];
int main(int ac,char**av){ FILE*f=fopen(av[1],"rb"); if(!f||fread(ram,2,65536,f)!=65536){ fprintf(stderr,"dump?\n"); return 1; } fclose(f);
  c54.mem=ram; c54_reset(); c54.pc=ram[0x7f]?ram[0x7f]:0x2000; c54.bio=1; u64 n=ac>2?strtoull(av[2],0,0):1000000;
  u64 done=0; static u32 hist[65536]; u16 last[64]; int li=0; while(done<n&&!c54.halt){ last[li++&63]=c54.pc; if(getenv("BIOT")&&done%atoi(getenv("BIOT"))==0) c54.bio^=1; if(done>n/2) hist[c54.pc]++; c54_run(1); done++; }
  if(getenv("HIST")){ for(int i=0;i<65536;i++) if(hist[i]) printf("%04x:%u ",i,hist[i]); puts(""); for(int i=0;i<64;i++) printf("%04x ",last[(li+i)&63]); puts(""); }
  printf("steps %llu pc %04x halt %d", (unsigned long long)done, c54.pc, c54.halt); if(c54.bad) printf(" unimplemented %04x at %04x", c54.bad&0xffff, (c54.bad>>16)&0x7fff); 
  printf(" A=%010llx B=%010llx T=%04x ST0=%04x ST1=%04x SP=%04x idle=%d\n",(unsigned long long)(c54.a&0xffffffffffull),(unsigned long long)(c54.b&0xffffffffffull),c54.t,c54.st0,c54.st1,c54.ar[8],c54.idle);
  return 0; }
/* trace helper: compile with -DTRACE to print the last PCs */
