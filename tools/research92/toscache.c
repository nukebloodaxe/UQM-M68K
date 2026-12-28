#include <mint/osbind.h>
static char a[8192], b[40000];
#define T(s) (void)Cconws("## " s "\r\n")
int main(void){ long f,g,i; Dsetdrv(2); Dsetpath("\\");
 for(i=0;i<8192;i++)a[i]='A';
 f=Fcreate("T.LOG",0); T("write 1000"); Fwrite(f,1000L,a);
 T("wrote; wait"); for(i=0;i<60;i++)Vsync();
 T("write 1683 more"); Fwrite(f,1683L,a); for(i=0;i<60;i++)Vsync();
 T("open BIG"); g=Fopen("BIG.DAT",0); T("opened; read 6000 at 100000 (buffer reused)"); Fseek(100001L,g,0); Fread(g,6000L,b);
 T("read done"); for(i=0;i<60;i++)Vsync();
 for(i=0;i<34;i++){ T("small read"); Fseek(9001L+i*16384L,g,0); Fread(g,100L,b); }
 T("write 50 to the log again"); Fwrite(f,50L,a);
 T("close log"); Fclose(f); T("closed"); for(i=0;i<60;i++)Vsync(); T("END"); for(;;)Vsync(); }
