/* Software sprite renderer for the game's own sprite lists: 160x102, 4 bits per pixel.
   Lists hold packed or literal run-length data for 1-4 bit pixels, a 16-colour pen
   table, position, 8.8 scaling, stretch, tilt and flips. */
#include "../game/plat.h"
u16 blit_x, blit_y, blit_target, blit_round=0x7F;
static u8 pen[16]; static u16 hsize,vsize,stretch,tilt;       /* kept from list to list */
#define W(a) ((u16)(ram[(u16)(a)]|ram[(u16)((a)+1)]<<8))
enum { END=0x80 };
static struct { u32 sh; int have,left,run,mode,color,bpp; u16 p; } l;
static u32 bits(int n){
    if (l.left<=n) return 0;
    while (l.have<n) { l.sh=l.sh<<8|ram[l.p++]; l.have+=8; }
    l.have-=n; l.left-=n;
    return l.sh>>l.have&((1u<<n)-1);
}
static u8 line_open(u16 data,int bpp,int literal){
    u8 size=ram[data];
    l.p=data+1; l.have=0; l.left=(size-1)*8; l.bpp=bpp; l.mode=literal; l.run=literal?l.left/bpp:0; l.color=0;
    return size;
}
static int pixel(void){
    if (!l.run){
        if (l.mode==1) return END;
        l.mode=bits(1)?2:3; l.run=bits(4);
        if (l.mode==3) { if (!l.run) return END; l.color=pen[bits(l.bpp)]; }
        l.run++;
    }
    l.run--;
    if (l.mode==3) return l.color;
    u32 v=bits(l.bpp);
    if (l.mode==1 && !l.run && !v) return END;
    return pen[v];
}
static void put(int type,int y,int x,int c){
    u8 *d=&ram[(u16)(blit_target+y*80+x/2)]; int old=(x&1)?*d&15:*d>>4;
    switch (type){
    case 0: case 1: break;                                    /* background: every pixel */
    case 2: if (!c||c>=14) return; break;
    case 3: if (!c||c==15) return; break;
    case 6: if (!c) return; c^=old; break;
    default: if (!c) return;
    }
    *d=(x&1)?(*d&0xF0)|c:(*d&0x0F)|c<<4;
}
void blit(u16 list){
    for (int guard=0; list&0xFF00 && guard<4096; guard++){
        u8 c0=ram[list], c1=ram[(u16)(list+1)]; u16 p=list+5;
        list=W(list+3);
        if (c1&4) continue;                                   /* skipped */
        u16 data=W(p); s16 hpos=W(p+2), vpos=W(p+4); p+=6;
        int depth=c1>>4&3, bpp=(c0>>6)+1, literal=c1>>7, type=c0&7;
        if (depth>0) { hsize=W(p); vsize=W(p+2); p+=4; }
        if (depth>1) { stretch=W(p); p+=2; }
        if (depth>2) { tilt=W(p); p+=2; }
        if (!(c1&8)) for (int i=0;i<16;i+=2,p++) { pen[i]=ram[p]>>4; pen[i+1]=ram[p]&15; }
        int ox=(s16)blit_x, oy=(s16)blit_y;
        int outside=hpos<ox||hpos>=ox+160||vpos<oy||vpos>=oy+102;
        int quad=(c1&1)?((c1&2)?2:3):((c1&2)?1:0), firsth=0, firstv=0;
        for (int q=0;q<4;q++,quad=(quad+1)&3){
            int hs=quad<2?1:-1, vs=(quad==0||quad==3)?1:-1, visible=1;
            if (c0&0x10) vs=-vs;
            if (c0&0x20) hs=-hs;
            if (!q) { firsth=hs; firstv=vs; }
            if (outside){
                int h=(u16)hpos, v=(u16)vpos;
                visible=(hs>0?(h<ox+160||h>=ox+80):(h>=ox||h<=ox+80)) && (vs>0?(v<oy+102||v>=oy+51):(v>=oy||v<=oy+51));
            }
            int y=vpos-oy+(vs!=firstv?vs:0); u16 vacc=vs>0?blit_round:0, tacc=0; u8 size;
            for (;; data+=size){
                size=line_open(data,bpp,literal);
                if (size<2) break;
                if (!visible) continue;
                vacc+=vsize; int rows=vacc>>8; vacc&=0xFF;
                for (int r=0;r<rows;r++){
                    if (vs>0?y>=102:y<0) break;
                    if (y>=0&&y<102){
                        hpos+=(s16)tacc>>8; tacc&=0xFF;
                        int x=hpos-ox+(hs!=firsth?hs:0), on=0, c; u16 hacc=blit_round;
                        line_open(data,bpp,literal);
                        while ((c=pixel())!=END){
                            hacc+=hsize; int w=hacc>>8; hacc&=0xFF;
                            for (;w>0;w--,x+=hs){
                                if (x>=0&&x<160) { put(type,y,x,c); on=1; }
                                else if (on) break;
                            }
                        }
                    }
                    y+=vs;
                    if (depth>1) hsize+=stretch;
                    if (depth>2) tacc+=tilt;
                }
            }
            if (!size) break;                                 /* end of sprite, not just of a quarter */
            data++;
        }
    }
}
