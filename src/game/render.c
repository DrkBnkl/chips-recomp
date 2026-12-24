/* Drawing the level. */
#include "state.h"
#include "game.h"
#define TILE_SPRITE  0x2DBB               /* sprite list per tile */
#define n_visible    VAR(0x2F9B)
static u8 *const visible = ram+0x1680;
#define back_page    0x18AB
#define front_page   0x18AD

void draw(u16 list){ blit(list); }
static void draw_back(u16 list){ blit_target=W(back_page); blit(list); }

/* 2EFD, 2E6B: point animated tiles at their next picture */
void animate_tiles(void){
    if (--VAR(0x4D)&0x80) VAR(0x4D)=5;
    u8 i=VAR(0x4D)&6;
    SETW(TILE_SPRITE+2*T_EXIT,W(0x2F3B+i));     SETW(TILE_SPRITE+2*T_WATER,W(0x2F41+i));
    SETW(TILE_SPRITE+2*T_FIRE,W(0x2F47+i));     SETW(TILE_SPRITE+2*T_TELEPORT,W(0x2F4D+i));
    VAR(0x4B)++;
    u8 color=6;
    if (!(chips_lo|chips_hi)) { tile_block[T_SOCKET]=0x10; if (turn&4) color=4; }  /* socket opens, zero blinks */
    ram[0x4796]=color;
    i=VAR(0x4B)&3;
    ram[0x4963]=ram[0x4981]=ram[0x2EF5+i]; ram[0x4964]=ram[0x4982]=ram[0x2EF9+i];
    ram[0x4972]=ram[0x4990]=ram[0x2EED+i]; ram[0x4973]=ram[0x4991]=ram[0x2EF1+i];
    i*=2; u8 open=i, closed=i+8;
    if (!tile_block[T_TOGGLE_OPEN]) { open=closed; closed=i; }
    SETW(TILE_SPRITE+2*T_TOGGLE_OPEN,W(0x2E5B+open)); SETW(TILE_SPRITE+2*T_TOGGLE_CLOSED,W(0x2E5B+closed));
    VAR(0x4C)--;
    SETW(TILE_SPRITE+2*T_FORCE_RANDOM,W(0x2E53+(VAR(0x4C)&6)));
}

/* 31F0: keep Chip in the middle, stop at the edges */
static void follow_axis(u8 pos,u8 *scroll){
    for(;;){
        u8 d=(pos>>1)-*scroll;
        if ((s8)(d-0x10)<0) { if (--*scroll&0x80) { ++*scroll; return; } }
        else if ((s8)(d-0x11)>=0) { if (++*scroll>=0x5E) { --*scroll; return; } }
        else return;
    }
}

/* 3133 */
static void draw_objects(void){
    u8 pose=VAR(0x4E)=(turn&4)?(pushed?0x34:0x2C):(pushed?0x30:0);     /* Chip's legs and arms */
    while (n_visible--){
        u8 o=visible[n_visible], s=obj_state[o]; u16 list;
        if (!s) continue;
        if (s&OBJ_DYING) list=ram[0x2BB7+(s&0x3F)]|ram[0x2BC9+(s&0x3F)]<<8;
        else {
            if (!(s&0x38)) s+=pose;
            u8 f=obj_x[o]|obj_y[o], i=s<<2|(f>>1&2)|(f>>1&1);
            list=ram[0x2BDB+i]|ram[0x2CCB+i]<<8;
        }
        u8 x=(obj_x[o]>>1)-scroll_x+9, y=(obj_y[o]>>1)-scroll_y+9;
        u16 px=(u8)(x*2)+x, py=(u8)(y*2)+y;
        ram[list+7]=(u8)px; ram[list+8]=(px>>8)?0x80:0;
        ram[list+9]=(u8)py; ram[list+10]=(py>>8)?0x80:0;
        draw(list);
    }
}
/* 333D */
static void draw_inventory(void){
    for (int i=7;i>=0;i--) if (ram[ram[0x3385+i]]){
        u16 p=ram[0x339D+i]|ram[0x33A5+i]<<8;
        ram[p+7]=ram[0x338D+i]; ram[p+9]=ram[0x3395+i]; draw(p);
    }
}
/* 2FA0 */
void draw_scene(void){
    level_picture();
    blit_x=blit_y=0x1E; n_visible=0;
    draw_back(0x4847);
    follow_axis(obj_x[0],&scroll_x); follow_axis(obj_y[0],&scroll_y);
    u16 cell=MAP+((scroll_y>>2)+9)*32+(scroll_x>>2)+9;
    u8 y=ram[0x2F9C+(scroll_y&3)];
    for (int r=0;r<11;r++,y-=12,cell-=21){
        u8 x=ram[0x2F9C+(scroll_x&3)];
        for (int c=0;c<11;c++,x-=12,cell--){
            u8 t=ram[cell>=MAP&&cell<MAP+0x400?cell:MAP];
            while (t&0x80) { visible[n_visible++]=t&0x7F; t=obj_under[t&0x7F]; }
            u16 p=W(TILE_SPRITE+(u8)(t*2));
            ram[p+7]=x; ram[p+8]=0; ram[p+9]=y; ram[p+10]=0;
            draw(p);
        }
    }
    cur_lo=(u8)cell; cur_hi=cell>>8;
    draw_objects();
    draw(0x4BC7);                          /* side panel */
    draw_inventory();
    draw_messages();
}

/* 30D8: swap buffers and wait until the picture has been up long enough */
void show_frame(void){
    frame_ready();
    VAR(0x18B6)^=0x80; int page=VAR(0x18B6)>>7;
    display_page=W(back_page); SETW(front_page,display_page);
    SETW(back_page,ram[0x18AF+page]|ram[0x18B1+page]<<8);
    do {
        wait_vblank();
        if (VAR(0x79FA)) VAR(0x79FA)--;
        if (VAR(0x5D)) { VAR(0x5D)=0; set_palette(W(0x5E)); }
    } while (VAR(0x79FA));
    VAR(0x79FA)=VAR(0x1D06);
}
