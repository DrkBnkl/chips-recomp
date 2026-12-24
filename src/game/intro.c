/* Title sequence and ending. Both are little scripts of scenes: every scene draws
   one frame and says when it is finished. */
#include "state.h"
#include "game.h"
#define scene       VAR(0x52)
#define paused      VAR(0x1D07)
#define LIST        0x0C00                 /* sprite list built here */
static u16 frame_ptr(void){ return W(0x53); }
static void on_back(u16 list){ blit_target=W(0x18AB); draw(list); }
static void load_scene(u8 n){ load_packed(n+0x11,0x9000); }

/* 88BE, 88A8: next entry of a position script: x, y, piece (bit 7 ends it) */
static int add_piece(void){
    u16 s=W(0x15), to=W(0x55); u8 piece=ram[s+2];
    if (piece&0x80) return 0;
    u16 from=W(0x8C3C+(u8)(piece*2)); SETW(0x53,from);
    for (int i=0x13;i>=0;i--) ram[to+i]=ram[from+i];
    ram[to+7]=ram[s]-0x42; ram[to+9]=0xAA-ram[s+1];
    SETW(0x55,to+0x14); SETW(0x15,s+3);
    return 1;
}
/* 8233: chain the piece before the newest one */
static void link_piece(void){ u16 p=W(0x55)-0x28; SETW(0x53,p); SETW(p+3,p+0x14); }

/* 8786 */
static int logo_start(void){
    play_music(0x0E); on_back(0x8D40);
    SETW(0x15,0x8C7A); SETW(0x55,LIST); SETW(0x0D,LIST);
    add_piece(); return 1;
}
/* 87D0: chips fall into place by shrinking to normal size */
static int logo_fly(void){
    on_back(0x8D40); on_back(LIST);
    if (paused) return 0;
    for (u16 p=W(0x0D); p>>8; p=W(p+3)){
        if ((ram[p+11]|ram[p+12])!=1){
            u16 size=W(p+11)-W(0x889C+(u8)(ram[p+12]*2));
            SETW(p+11,size); SETW(p+13,size);
        }
        u16 first=W(0x0D);
        if ((ram[first+11]|ram[first+12])==1) SETW(0x0D,W(first+3));
    }
    if (add_piece()) link_piece();
    if (VAR(0x0E)) return 0;
    VAR(0x0D)=0; return 1;
}
/* 8963: Chip jumps while the credits rise */
static int credits(void){
    on_back(0x8D40); on_back(LIST);
    u8 f=VAR(0x0D); u16 pic=W(0x8C58+(f&0xFE)); VAR(0x53)=(u8)pic;
    while (!(pic>>8)) { f=0x0E; pic=W(0x8C58+f); }
    SETW(0x53,pic);
    if (!paused) VAR(0x0D)=f+1;
    on_back(pic);
    SETW(0x13,W(0x15)); VAR(0x17)=VAR(0x1A);
    if (!paused) { text_block(); VAR(0x1A)++; }
    if (VAR(0x1A)!=0xD4) return 0;
    u16 t=W(0x15); while (ram[t]) t++;     /* top line has left the screen */
    SETW(0x15,++t);
    if (!ram[t]) return 1;
    VAR(0x1A)=0xC8; return 0;
}
/* 88FA */
static int credits_start(void){
    on_back(0x8D40); on_back(LIST);
    SETW(0x15,0x8A44); VAR(0x1A)=0xC8;
    credits(); return 1;
}
/* 83C6, 8520: play a list of pictures forwards or backwards */
static int step_forward(void){
    on_back(frame_ptr());
    if (!paused) SETW(0x53,frame_ptr()+0x3C);
    return frame_ptr()>=0x159C;
}
static int step_back(void){
    on_back(frame_ptr());
    if (paused) return 0;
    SETW(0x53,frame_ptr()-0x3C);
    return frame_ptr()==LIST;
}
/* 8281 */ static int zoom_in(void){ on_back(0x8EDF); int r=step_forward(); VAR(0x5B)=0; return r; }
/* 82B3, 830B */
static int dance(void){
    on_back(0x8EDF);
    u8 i=VAR(0x5B)&0xFE; int last=!ram[0x8365+i];
    if (!last) { SETW(0x57,W(0x8364+i)); SETW(0x59,W(0x8396+i)); }
    on_back(W(0x57)); on_back(W(0x59));
    if (!last && !paused) VAR(0x5B)++;
    return last;
}
/* 84B4 */ static int zoom_out(void){ on_back(0x8EDF); on_back(0x8F7C); return step_back(); }
/* 8477, 8510: hold the picture on both pages while the next file loads */
static int change_file(u8 n){ on_back(LIST); menu_picture(PIC_ENDING); show_frame(); on_back(LIST); load_scene(n); return 1; }
/* 8251 */ static int open_screen(void){ on_back(0x8EC8); return step_forward(); }
/* 843E */ static int hold(void){ on_back(0x8EC8); return !paused && !--VAR(0x5B); }
/* 840B */ static int close_screen(void){ on_back(0x8EC8); VAR(0x5B)=60; return step_back(); }

/* 85D1 */
static void run_scene(void){
    int done;
    switch (scene){
    case 0: done=logo_start(); break;     case 1: done=logo_fly(); break;
    case 2: done=credits_start(); break;  case 3: done=credits(); break;
    case 4: done=zoom_in(); break;        case 5: done=dance(); break;
    case 6: done=zoom_out(); break;       case 7: done=change_file(3); break;
    case 8: done=open_screen(); break;    case 9: done=hold(); break;
    case 10:done=close_screen(); break;   default:done=change_file(2); break;
    }
    if (done) scene=ram[0x85E5+scene];
}
/* 85A5 */
static void scene_loop(int which){
    u8 b;
    for(;;){
        blit_x=blit_y=0;
        menu_picture(which);
        run_scene();
        if (pad_event(&b) && (b&(P_A|P_B))) return;
        hotkeys();
        if (paused) pause_text();
        VAR(0x79FA)++;                     /* drawing these scenes took the console about one frame more */
        show_frame();
    }
}
/* 858C */
void title_screen(void){
    u8 b;
    do { load_scene(1); scene=0; paused=0; } while (!pad_event(&b));
    SETW(0x5E,0xA7C0); VAR(0x5D)=1;
    scene_loop(PIC_TITLE);
}
/* 820B, 81E8 */
static u16 random_entry(void){ u8 r; do r=rng()&0x7F; while (r>=0x7E); return 0x8609+3*r; }
/* 81A0, 819A: the screen is built from 126 pieces in random order */
void ending(void){
    scene=4; load_scene(2);
    SETW(0x15,0x8609); SETW(0x55,LIST);
    for (int n=0;n<200;n++){
        u16 a=random_entry(), b=random_entry();
        for (int k=2;k>=0;k--) { u8 t=ram[a+k]; ram[a+k]=ram[b+k]; ram[b+k]=t; }
    }
    add_piece(); add_piece();
    do link_piece(); while (add_piece());
    SETW(0x53,LIST);
    play_music(0x0F);
    SETW(0x5E,0x856C); VAR(0x5D)=1;
    scene_loop(PIC_ENDING);
}
