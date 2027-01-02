#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef unsigned char UINT8,uint8; typedef unsigned short UINT16; typedef unsigned int UINT32; typedef int INT32;
#define INLINE static inline
#define load_param(p,s) (void)0
#define save_param(p,s) (void)0
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
enum {YM2612_DISCRETE=0,YM2612_INTEGRATED,YM2612_ENHANCED};
#include "ym.inc"
int main(void){ char k; int a,b,c; static int buf[2]; YM2612Init(); YM2612Config(0); YM2612ResetChip();
 while(scanf(" %c %d %d %d",&k,&a,&b,&c)==4){ if(k=='w'){YM2612Write(a*2,b);YM2612Write(1,c);} else while(a--){YM2612Update(buf,1);printf("%d %d\n",buf[0],buf[1]);} } }
