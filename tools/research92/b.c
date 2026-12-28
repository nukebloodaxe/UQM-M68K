#include <mint/osbind.h>
#include <stdio.h>
extern void kA(void*,long),kB(void*,long),kC(void*,long),kD(void*,long),kP(void*,long);
static char o[64];
#define HZ (*(volatile long*)0x4ba)
int main(void){ void(*f[])(void*,long)={kA,kB,kC,kD,kP}; int i; char b[80]; Super(0L);
 for(i=0;i<5;i++){ long n=6000,t=HZ; while(HZ==t); t=HZ; f[i](o,n); t=HZ-t;
  sprintf(b,"## k%c %ld ticks = %ld.%02ld cycles a sample\r\n",'A'+i,t,(t*40106L/(n/10)/320),(t*40106L/(n/10)*100/320)%100); Cconws(b);} Cconws("## END\r\n"); for(;;)Vsync(); }
