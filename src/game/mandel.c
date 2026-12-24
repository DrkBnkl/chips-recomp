/* "Mandelbrot Explorer": hidden second program, started with the password MAND.
   Numbers are signed 48-bit fixed point with 40 fraction bits. */
#include "game.h"
#define VAR(a) ram[a]
/* values the menu can edit, byte by byte, at their original addresses */
enum { X0=0x55, Y0=0x5B, STEP=0x61, JULIA_X=0x67, JULIA_Y=0x6D };
#define depth       W(0x16)
#define cycle_rate  VAR(0x7B)
#define palette     VAR(0x7E)
#define field       VAR(0x7F)
#define julia       VAR(0x73)
#define cycling     VAR(0x78)              /* 0 off, 1 forwards, 2 backwards */
#define FIRST_PAGE  0x0200
#define BITMAP      0x41D0                 /* 102 lines of 82 bytes, a 4-bit sprite */
#define COLORS      0x0100
#define TEXT_SPRITE 0x627D
typedef int64_t fix;
static int px,py,cur_x,cur_y,anim,cycle_count,back_is_second; static fix re,im;
static u8 seen,held,vb_held; static int idle;

static fix rd48(u16 a){ u64 v=0; for (int i=5;i>=0;i--) v=v<<8|ram[a+i]; return (fix)(v<<16)>>16; }
static void wr48(u16 a,fix v){ for (int i=0;i<6;i++) ram[a+i]=(u64)v>>(8*i); }
static fix wrap(fix v){ return (fix)((u64)v<<16)>>16; }
static fix mul(fix a,fix b){ return wrap((fix)(((__int128)a*b)>>40)); }

/* 694B: once per frame */
static void vblank(void){
    wait_vblank();
    ram[0x7598]=(ram[0x7598]+1)&15;        /* the menu cursor flashes */
    if (anim) anim--;
    if (++cycle_count>=cycle_rate){
        cycle_count=0;
        for (int bank=0;cycling && bank<0x20;bank+=0x10){
            u8 *c=ram+COLORS+bank, t;
            if (cycling==1) { t=c[14]; for (int i=14;i>0;i--) c[i]=c[i-1]; c[0]=t; }
            else            { t=c[0]; for (int i=0;i<14;i++) c[i]=c[i+1]; c[14]=t; }
        }
        if (cycling) set_palette(COLORS);
    }
    u8 p=pad(); seen|=(p&~vb_held)|(pause_button()?1:0); vb_held=p;
}
static u16 page(void){ return back_is_second?0x21E0:FIRST_PAGE; }
static void flip(void){ display_page=page(); back_is_second^=1; }
static void on_back(u16 list){ blit_target=page(); blit(list); }
static void show_bitmap(void){ on_back(0x750B); }

/* 69D3 */
static void load_palette(void){
    cycling=0; for (int i=0;i<32;i++) ram[COLORS+i]=ram[0x7338+palette*32+i];
    set_palette(COLORS);
}
/* 6E9E */ static void begin(void){ px=py=0; re=rd48(X0); im=rd48(Y0); }
/* 6E76 */ static void whole_set(void){ wr48(X0,-((fix)2<<40)); wr48(Y0,-((fix)2<<40)); wr48(STEP,(fix)8<<32); begin(); }

/* 6F04 */
static long compute_pixel(void){
    fix x=re,y=im, cx=julia?rd48(JULIA_X):re, cy=julia?rd48(JULIA_Y):im; int color=0; u16 n=0;
    for(;;){
        fix x2=mul(x,x), y2=mul(y,y);
        if ((u64)(x2+y2)>>40&0xFC) break;  /* |z|^2 >= 4 */
        y=wrap(2*mul(x,y)+cy); x=wrap(x2-y2+cx);
        if (++color>=15) color=0;
        if (++n>=depth) { color=15; break; }
    }
    u16 a=BITMAP+1+py*0x52+px/2; u8 c=ram[0x74D8+color], m=ram[0x74E8+(px&1)];
    ram[a]=(ram[a]&~m)|(c&m);
    return n+1;
}
/* 70A7 */
static void next_pixel(void){
    fix s=rd48(STEP);
    re=wrap(re+s);
    if (++px<160) return;
    px=0; re=rd48(X0); im=wrap(im+s);
    if (++py>=102) { py=0; im=rd48(Y0); }
}
/* 6B79 */
static void grab_screen(void){ for (int y=0;y<102;y++) for (int x=0;x<80;x++) ram[BITMAP+1+y*0x52+x]=ram[FIRST_PAGE+y*80+x]; }

/* 6725, 683E: seven animation steps, then compute the new view */
static void zoom(int in){
    fix s=rd48(STEP);
    if (in ? !(s&~(fix)1) : ram[STEP+5]!=0) return;
    for (int i=0;i<=7;i++){
        if (i<7){
            u16 k=W(0x74EA+2*i), size=in?0x100+k:0x100-k/2;
            SETW(0x752D,size); SETW(0x752F,size);
            SETW(0x7529,in?-(2*k*cur_x>>8):k*cur_x>>8);
            SETW(0x752B,in?-(2*k*cur_y>>8):k*cur_y>>8);
            while (anim) vblank();
        }
        if (in) on_back(0x7522); else { on_back(0x74F8); blit(0x7522); }
        flip(); anim=1;
    }
    grab_screen();
    if (!in) s=wrap(s*2);
    wr48(X0,rd48(X0)+(in?1:-1)*s*cur_x); 
    wr48(Y0,rd48(Y0)+(in?1:-1)*(s<0?-s:s)*cur_y);      /* a negative step (typed in the menu) loses its sign here, as in the original */
    wr48(STEP,in?(fix)(((u64)s&0xFFFFFFFFFFFFull)>>1):s);
    idle=0; begin();
}
static u8 fresh_buttons(void){ u8 p=pad(), f=p&~held; held=p; if (p) idle=1; return f; }

/* 66B4, 6B27: move the frame, zoom with A and B */
static void frame_controls(void){
    u8 f=fresh_buttons();
    if ((held&P_LEFT) && cur_x) cur_x--;
    if ((held&P_RIGHT) && cur_x<0x50) cur_x++;
    if ((held&P_UP) && cur_y) cur_y--;
    if ((held&P_DOWN) && cur_y<0x33) cur_y++;
    if (f&P_OPT1) idle=0;
    if ((f&P_OPT2) && ++cycling>=3) load_palette();
    if (f&P_A) zoom(1);
    if (f&P_B) zoom(0);
}
static void draw_frame(void){
    show_bitmap();
    ram[0x7540]=ram[0x7550]=ram[0x7560]=cur_x; ram[0x7570]=cur_x+0x4F;
    ram[0x7542]=ram[0x7562]=ram[0x7572]=cur_y; ram[0x7552]=cur_y+0x32;
    blit(0x7539);
}

/* 723F, 7268: change one hex digit and carry into the higher bytes */
static void edit(int up){
    u8 *b=ram+ram[0x771A+field], d=0x11&ram[0x775E + field]; int more=ram[0x77E6 + field];
    int v=up?*b+d:*b-d; *b=(u8)v;
    int carry=v<0||v>255;
    while (carry && more--) { b++; if (up) carry=!++*b; else carry=(*b)--==0; }
    if (field<0x24) begin();
}
/* 71BD */
static void menu_controls(void){
    int shift=pause_button(); u8 f=fresh_buttons();
    if ((f&P_LEFT) && field) field--;
    if ((f&P_RIGHT) && field<0x43) field++;
    if (f&P_UP)   field=ram[0x782A+field];
    if (f&P_DOWN) field=ram[0x786E + field];
    if (f&P_A) edit(1);
    if (f&P_B) edit(0);
    if (f&P_OPT1) { if (shift) whole_set(); else idle=0; }
    if (f&P_OPT2) {
        if (shift) { wr48(JULIA_X,re); wr48(JULIA_Y,im); whole_set(); julia=0xFF; }
        else julia^=0xFF;
    }
}
static u16 hex(u16 at,u8 v){ ram[at]=(v>>4)+2; ram[at+1]=(v&15)+2; return at+2; }
static void hex48(u16 at,u16 var){ at=hex(at,ram[var+5])+1; for (int i=4;i>=0;i--) at=hex(at,ram[var+i]); }
/* 7136: outlined text */
static void outlined(u16 text){
    u8 *x=ram+0x7580,*y=ram+0x7582,*pen=ram+0x7588;
    u8 width=ram[TEXT_SPRITE]; u16 s=TEXT_SPRITE;       /* same method as render_text, own font */
    for (u8 left=width-1; ram[text]||left; left--){
        u16 g=0x6396, a=++s; if (ram[text]) g+=(ram[text++]-1)*7;
        for (int r=6;r>=0;r--) { ram[a]=ram[g+r]; a+=width; }
    }
    static const s8 dx[5]={-1,0,1,0,0}, dy[5]={0,-1,0,1,0};
    u8 x0=*x,y0=*y;
    for (int i=0;i<5;i++) { *x=x0+dx[i]; *y=y0+dy[i]; *pen=i<4?15:14; blit(0x7579); }
}
/* 69FD */
static void draw_menu(void){
    if (palette>=0xF0) palette=12;
    if (palette>=13) palette=0;
    load_palette();
    for (int i=0;i<0x13;i++) ram[0x75B6+i]=ram[0x766C+(julia?0x13:0)+i];
    hex48(0x75D1,X0); hex48(0x75E5,Y0); hex48(0x75F9,STEP);
    hex(hex(0x7616,ram[0x17]),ram[0x16]); hex(0x762C,palette); hex(0x7640,cycle_rate);
    hex48(0x7649,JULIA_X); hex48(0x765D,JULIA_Y);
    show_bitmap();
    ram[0x7580]=5; ram[0x7582]=3;
    for (u16 t=0x75B6;;){
        outlined(t); ram[0x7582]+=10;
        while (ram[t]) t++;
        if (ram[++t]&0x80) break;
    }
    ram[0x7590]=ram[0x7692+field]; ram[0x7592]=ram[0x76D6+field];
    blit(0x7589);
}

/* 8FAA, 64ED: replaces the game completely. The original has no way back;
   here the menu can restart the game. */
void mandelbrot(void){
    menu_picture(PIC_NONE); frame_ready(); /* from here on only the original picture */
    sound_init(); stop_sound_driver(); clear_palette();
    static u8 image[0x2000];
    u16 end=load_packed(0x15,0xC000);
    for (u32 i=0;i<sizeof image;i++) image[i]=ram[0xC000+i];
    (void)end;
    for (int i=0;i<0x2000;i++) ram[0x630A+i]=image[i];
    for (int i=6;i<0x80;i++) ram[i]=0;
    load_palette();
    blit_x=blit_y=0; blit_round=0x80;
    for (int y=0;y<102;y++) { ram[BITMAP+y*0x52]=0x52; ram[BITMAP+y*0x52+0x51]=0xF0; for (int x=1;x<0x51;x++) ram[BITMAP+y*0x52+x]=0; }
    ram[BITMAP+102*0x52]=0;
    show_bitmap(); flip();
    for (int y=0;y<7;y++) ram[TEXT_SPRITE+y*0x14]=0x14;
    ram[TEXT_SPRITE+7*0x14]=0;
    cycle_rate=4; SETW(0x16,0x0100); whole_set();
    for(;;){
        long work=0;
        while (work<60000) { work+=compute_pixel(); next_pixel(); }
        vblank();
        if (!anim) { show_bitmap(); flip(); anim=16; }
        if (!seen) continue;
        held=0xFF; idle=0;
        int menu=0;
        do {                               /* back to computing after about four idle seconds */
            if (pause_button()) { menu=1; break; }
            idle++; frame_controls(); draw_frame(); flip(); vblank();
        } while (idle&0xFF);
        if (menu){
            u8 c=cycling; idle=0;
            do { idle++; menu_controls(); draw_menu(); flip(); vblank(); } while (idle&0xFF);
            cycling=c;
        }
        seen=0;
    }
}
