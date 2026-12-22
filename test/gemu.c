/* Homebrew test game: counts launches in its own save, shows the count. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
#include "slot_unscii.h"
extern const char NAME[]; __attribute__((used,aligned(4))) const char sig[] = SIG;
static void text(const char *t, int x, int y) { for (; *t; t++, x += 8) for (int r = 0; r < 8; r++) for (int b = 0; b < 8; b++) if (slot_unscii[*t - 32][r] & (128 >> b)) ((volatile u16*)0x6000000)[(y+r)*240+x+b] = 0x7fff; }
static __attribute__((noinline)) void dma(const volatile void *s, volatile void *d, int n) { volatile u32 *r = (u32*)0x40000D4; r[0]=(u32)s; r[1]=(u32)d; r[2]=0x80000000|n; while (r[2]&0x80000000); }
#define ROMTAIL ((volatile u8*)(0x8000000+EMUSIZE))
#define S ((volatile u8*)0xE000000)
static u32 get(int o) {
#if KIND==1
 volatile u16 q[17]={1,1},in[68]; for(int i=0;i<EB;i++)q[2+i]=(o>>3)>>(EB-1-i)&1; q[2+EB]=0; dma(q,(void*)0xD000000,3+EB); dma((void*)0xD000000,in,68); u32 v=0; for(int i=0;i<32;i++)v=v<<1|(in[4+i]&1); return v;
#else
 if(KIND==4){S[0x5555]=0xAA;S[0x2AAA]=0x55;S[0x5555]=0xB0;S[0]=o>>16;} o&=0xffff; return S[o]<<24|S[o+1]<<16|S[o+2]<<8|S[o+3];
#endif
}
static void put(int o,u32 v) {
#if KIND==1
 volatile u16 q[81]={1,0}; for(int i=0;i<EB;i++)q[2+i]=(o>>3)>>(EB-1-i)&1; for(int i=0;i<64;i++)q[2+EB+i]=i<32?v>>(31-i)&1:i&1; q[66+EB]=0; dma(q,(void*)0xD000000,67+EB);
#elif KIND==2
 for(int i=0;i<4;i++)S[o+i]=v>>(24-8*i);
#else
 for(int i=0;i<4;i++){S[0x5555]=0xAA;S[0x2AAA]=0x55;S[0x5555]=0xA0;S[(o&0xffff)+i]=v>>(24-8*i);}
#endif
}
#if KIND>=3
static void erase(void){S[0x5555]=0xAA;S[0x2AAA]=0x55;S[0x5555]=0x80;S[0x5555]=0xAA;S[0x2AAA]=0x55;S[0x5555]=0x10;while(S[0]!=0xff);}
#endif
int game_main(void) { *(volatile u16*)0x4000000=0x403; u32 n=get(OFF); if((n>>16)!=TAG)n=TAG<<16; n++;
#if KIND>=3
 erase(); if(KIND==4)get(OFF);
#endif
 put(OFF,n); for(u32 i=8;i<64;i+=8)put(OFF+i,0x11223344u*i+n); u32 k=get(OFF); char b[]="launch 0 ok"; b[7]='0'+(n&15); if(k!=n){b[9]='N';b[10]='O';} text(TITLE,40,60); text(b,40,80);
 {char h[13];for(int i=0;i<12;i++)h[i]=ROMTAIL[i];h[12]=0;text(h,40,120);}
#ifdef TAILCHECK
 text(*(volatile u32*)(0x8000000+TAILCHECK-4)==0x12345678?"tail ok":"tail BAD",40,100);
#endif
 for(;;); }
void *memcpy(void *d,const void *s,unsigned n){u8*a=d;const u8*b=s;while(n--)*a++=*b++;return d;}
void *memset(void *d,int c,unsigned n){u8*a=d;while(n--)*a++=c;return d;}
