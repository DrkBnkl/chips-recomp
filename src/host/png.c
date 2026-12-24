#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static u32 crc_on(u32 c,const u8 *p,int n){ while (n--) { c^=*p++; for (int i=0;i<8;i++) c=c>>1^(0xEDB88320u&-(c&1)); } return c; }
u32 crc32(const u8 *p,int n){ return ~crc_on(~0u,p,n); }
static void be(u8 *o,u32 v){ o[0]=v>>24; o[1]=v>>16; o[2]=v>>8; o[3]=v; }
static void chunk(FILE *f,const char *name,const u8 *d,int n){ u8 b[4]; be(b,n); fwrite(b,1,4,f); fwrite(name,1,4,f); if (n) fwrite(d,1,n,f); be(b,~crc_on(crc_on(~0u,(const u8*)name,4),d,n)); fwrite(b,1,4,f); }
int png_write(const char *file,int w,int h,const u8 *px){
    FILE *f=fopen(file,"wb"); if (!f) return 0;
    int row=w*4+1, max=65535/row, n=2+h*row+5*(h/max+1)+4; u8 *z=malloc(n),*o=z; if (!z) { fclose(f); return 0; }
    *o++=0x78; *o++=1; u32 a=1,b=0;
    for (int y=0;y<h;){ int k=h-y<max?h-y:max, len=k*row; *o++=y+k==h; *o++=len; *o++=len>>8; *o++=~len; *o++=~len>>8;
        for (int i=0;i<k;i++,y++) { u8 *s=o; *o++=0; memcpy(o,px+y*w*4,w*4); o+=w*4; for (;s<o;s++) { a=(a+*s)%65521; b=(b+a)%65521; } } }
    be(o,b<<16|a); o+=4;
    u8 head[13]={0}; be(head,w); be(head+4,h); head[8]=8; head[9]=6;
    fwrite("\x89PNG\r\n\x1a\n",1,8,f); chunk(f,"IHDR",head,13); chunk(f,"IDAT",z,o-z); chunk(f,"IEND",0,0); free(z);
    int ok=!ferror(f); return !fclose(f)&&ok;
}
