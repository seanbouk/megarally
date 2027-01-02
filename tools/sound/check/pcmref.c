#include <stdio.h>
#include <string.h>
typedef struct{int addr,st,ls;int fd;int env,pan,on;}C; /* the sum from GPGX's pcm.c */
int main(void){static unsigned char ram[65536];C c[8];memset(c,0,sizeof c);FILE*f=fopen("build/pcmram.bin","rb");fread(ram,1,65536,f);int n;
for(int j=0;j<8;j++)scanf("%d %d %d %d %d",&c[j].st,&c[j].ls,&c[j].fd,&c[j].env,&c[j].pan),c[j].addr=c[j].st<<19;
for(int i=0;i<40000;i++){int l=0,r=0;for(int j=0;j<8;j++){short d=ram[(c[j].addr>>11)&0xffff];if(d==0xff){c[j].addr=c[j].ls<<11;d=ram[c[j].ls];}else c[j].addr+=c[j].fd;if(d!=0xff){if(d&0x80)d&=0x7f;else d=-(d&0x7f);l+=((d*c[j].env*(c[j].pan&15))>>5);r+=((d*c[j].env*(c[j].pan>>4))>>5);}}
if(l<-32768)l=-32768;else if(l>32767)l=32767;if(r<-32768)r=-32768;else if(r>32767)r=32767;printf("%d %d\n",l,r);}}
