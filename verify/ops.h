/* 65SC02 operations used by the translated code */
#ifndef OPS_H
#define OPS_H
#include "lynx.h"
static inline void WZ(u8 a,u8 v){ ram[a]=v; }
#define NZ(v) do{ u8 _v=(u8)(v); fN=_v>>7; fZ=!_v; }while(0)
#define PUSH(v) (ram[0x100|S--]=(u8)(v))
#define PULL()  (ram[0x100|++S])
#define W16(a)  ((u16)(ram[(u16)(a)]|ram[(u16)((a)+1)]<<8))
#define Z16(a)  ((u16)(ram[(u8)(a)]|ram[(u8)((a)+1)]<<8))
static inline u8 flags(void){ return fN<<7|fV<<6|0x30|fD<<3|fI<<2|fZ<<1|fC; }
static inline void setflags(u8 p){ fN=p>>7; fV=p>>6&1; fD=p>>3&1; fI=p>>2&1; fZ=p>>1&1; fC=p&1; }
static inline void adc(u8 v){
    if (fD){
        int l=(A&15)+(v&15)+fC, h=(A&0xf0)+(v&0xf0);
        if (l>9) l+=6; h+=(l>15)?0x10:0; 
        fV=(~(A^v)&(A^h)&0x80)>>7;
        if (h>0x90) h+=0x60;
        fC=h>0xff; A=(h&0xf0)|(l&15); now+=5;
    } else { int r=A+v+fC; fV=(~(A^v)&(A^r)&0x80)>>7; fC=r>>8; A=(u8)r; }
    NZ(A);
}
static inline void sbc(u8 v){
    int r=A-v-!fC; u8 ov=((A^v)&(A^r)&0x80)>>7;
    if (fD){
        int l=(A&15)-(v&15)-!fC, q=r;
        if (q<0) q-=0x60;
        if (l<0) q-=6;
        A=(u8)q; now+=5;
    } else A=(u8)r;
    fV=ov; fC=r>=0; NZ(A);
}
static inline void cmp(u8 r,u8 v){ fC=r>=v; NZ(r-v); }
static inline void bitt(u8 v){ fN=v>>7; fV=v>>6&1; fZ=!(A&v); }
static inline u8 asl(u8 v){ fC=v>>7; v<<=1; NZ(v); return v; }
static inline u8 lsr(u8 v){ fC=v&1; v>>=1; NZ(v); return v; }
static inline u8 rol(u8 v){ u8 c=fC; fC=v>>7; v=v<<1|c; NZ(v); return v; }
static inline u8 ror(u8 v){ u8 c=fC; fC=v&1; v=v>>1|c<<7; NZ(v); return v; }
static inline u8 inc8(u8 v){ v++; NZ(v); return v; }
static inline u8 dec8(u8 v){ v--; NZ(v); return v; }
static inline u8 tsb(u8 v){ fZ=!(A&v); return v|A; }
static inline u8 trb(u8 v){ fZ=!(A&v); return v&~A; }
#endif
