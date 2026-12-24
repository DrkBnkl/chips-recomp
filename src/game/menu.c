/* Menus, messages and the main loop. */
#include "state.h"
#include "game.h"
#include <setjmp.h>
#include <string.h>
#define paused      VAR(0x1D07)
#define attempts    VAR(0x46)
#define waiting     VAR(0x32)              /* level not started yet */
#define reload      VAR(0x3E)
#define frozen      VAR(0x51)
#define TEXT_PTR    0x13
#define FIRE        (P_A|P_B)
static jmp_buf restart, reboot;
void back_to_game(void){ longjmp(reboot,1); }

/* 389A: 1 when buttons were just pressed or repeat; needs two equal readings */
int pad_event(u8 *b){
    u8 p=*b=pad();
    if (p!=VAR(0x3883)) { VAR(0x3883)=p; VAR(0x3882)=0; return 0; }
    u8 n=++VAR(0x3882);
    if (n==10) VAR(0x3882)=7;
    return n==1||n==10;
}
/* 3AF5: music pauses with the game unless it was off anyway */
static void pause_music(void){
    if (paused) VAR(0x3AF4)=VAR(0x801E);
    if (!VAR(0x3AF4)) music_toggle();
}
/* 3A86 */
void hotkeys(void){
    u8 b=(pad()&(P_OPT1|P_OPT2))|(pause_button()?1:0), old=VAR(0x38);
    VAR(0x38)=b;
    if (!(b&~old)) return;
    if (b==1) { paused^=0xFF; pause_music(); }
    if (b==(1|P_OPT2)) flip_screen();
    if (b==P_OPT2 && !paused) music_toggle();
    if (b==(1|P_OPT1)){
        frozen=1; slide_sounds();
        if (paused) { paused^=0xFF; pause_music(); }
        longjmp(restart,1);
    }
}
/* 39C7 */
void wait_release(void){ for (hotkeys(); pad()||pause_button(); hotkeys()) wait_vblank(); }

/* 3B25, 3B09 */
#define SONG 0xB600
void play_music(u8 n){ music_stop(); load_packed(n+2,SONG); music_start(SONG); }
void play_level_music(void){
    u8 n=password[0x200+level];            /* chosen by the password's third letter */
    do n=(u8)(n-0x0C)>>1; while (n>=13);
    play_music(n+1);
}

/* 36D6 */ void pause_text(void){ select_text(6); text_line(); }
/* 368C: returns 1 while paused */
static int menu_page(void){
    hotkeys();
    blit_x=blit_y=0; blit_target=W(0x18AB); draw(0x38DF);
    if (!paused) return 0;
    pause_text(); return 1;
}
/* 36DE */
static void story(u8 n){
    u8 b; VAR(0x50)=n; wait_release();
    for(;;){
        menu_picture(PIC_STORY);
        if (!menu_page()){
            if (pad_event(&b) && (b&FIRE)) return;
            SETW(TEXT_PTR,ram[0x1E19+n]|ram[0x1E2B+n]<<8); VAR(0x17)=0xAA; text_block();
        }
        show_frame();
    }
}
/* 370C: after ten failures offer to skip the level */
static void offer_skip(void){
    enum { NO=0x59, YES=0x36 }; u8 b;      /* cursor position */
    if (level>=0x8B || skip_counter) return;
    ram[0x38D6]=NO; wait_release();
    for(;;){
        menu_picture(PIC_SKIP);
        if (!menu_page()){
            select_text(8); text_block();
            blit_x=blit_y=0;
            int from,w=text_width_of(ram[0x33C1+8]|ram[0x33CD+8]<<8,5,ram[0x38D6]==YES?0:1,&from); if (w) blit_x=(ram[0x38D6]==YES?64:100)-(from+w/2);
            draw(0x38CF);
            if (pad_event(&b)){
                if (b&P_RIGHT) ram[0x38D6]=NO;
                if (b&P_LEFT)  ram[0x38D6]=YES;
                if (b&FIRE) break;
            }
        }
        show_frame();
    }
    if (ram[0x38D6]==YES) { level++; attempts=0; }
    skip_counter=10;
}
/* 378D, 3885 */
static void enter_password(void){
    enum { A_=0x0C, Z_=0x25 }; u8 *word=ram+0x268B, b, *at=&VAR(0x3884);
    *at=0;
    for (int k=0;k<4;k++) word[k]=password[k*256+level];
    wait_release();
    for(;;){
        menu_picture(PIC_PASSWORD);
        if (!menu_page()){
            select_text(9); text_block();
            ram[0x38C6]=*at*8+0x54;
            blit_x=blit_y=0; draw(0x38BF);
            if (pad_event(&b)){
                if ((b&P_RIGHT) && ++*at==4) --*at;
                if ((b&P_LEFT) && (--*at&0x80)) ++*at;
                if (b&FIRE) break;
                if (b&P_UP)   word[*at]=word[*at]==Z_?A_:word[*at]+1;
                if (b&P_DOWN) word[*at]=word[*at]==A_?Z_:word[*at]-1;
            }
        }
        show_frame();
    }
    int secret=1; for (int k=0;k<4;k++) if (word[k]!=ram[0x3896+k]) secret=0;
    if (secret) mandelbrot();              /* the word is MAND */
    for (int n=0;n<0x95;n++){
        int same=1; for (int k=0;k<4;k++) if (word[k]!=password[k*256+n]) same=0;
        if (same) { level=n; attempts=0; return; }
    }
}

/* 35B6 */
static void level_name(void){
    text_line();
    VAR(0x30)=ram[TEXT_PTR]; VAR(0x31)=ram[TEXT_PTR+1];        /* the hint follows the name */
    if (paused) return;
    select_text(5);
    for (int k=0;k<4;k++) ram[0x26F4+k]=password[k*256+level];
    text_line();
}
/* 3550 */
static void level_over(void){
    u8 b;
    select_text(level_done?0:death_cause==1?2:1);
    set_message_color(2); text_line(); set_message_color(1);
    if (level_done) { select_text(10); text_block(); }
    if (!pad_event(&b) || !(b&FIRE)) return;
    if (level_done){
        level++;
        for (int i=0x11;i>=0;i--) if (ram[0x1E3D+i]==level) { story(i); break; }
        skip_counter=10; attempts=0;
    }
    reload=1;
}
/* 35E9 */
void draw_messages(void){
    if (paused)        { select_text(3); level_name(); }
    if (paused||waiting) { select_text(11); text_line(); select_text(4); level_name(); }
    else if (level_done||chip_gone) level_over();
    else if (obj_under[0]==T_HINT && !((obj_x[0]|obj_y[0])&7)){
        ram[TEXT_PTR]=VAR(0x30); ram[TEXT_PTR+1]=VAR(0x31); VAR(0x17)=0xAA; text_block();
    }
}

/* 1935 */
static int load_level(void){
    load_packed(level+0x16,MAP);
    if (ram[MAP]==0xFF) return 0;
    start_level(); return 1;
}
/* 39DF */
static void play_level(void){
    try_timer=200;
    offer_skip(); play_level_music(); reset_boots();
    rng_lo=rng_hi=0; pushed=0; VAR(0x4D)=0;
    if (!load_level()) { ending(); return; }
    wait_release(); draw_level_number(); draw_chip_count();
    waiting=death_cause=1; reload=chip_gone=0; VAR(0x60)=3;
    do {
        hotkeys();
        if (level_done==1) { show_score(); level_done=2; }
        else if (!level_done && (pad()&P_OPT1)) return;        /* start again */
        if (!paused && (pad()&~(P_OPT1|P_OPT2)) && waiting) { if (++attempts&0x80) attempts--; waiting=0; }
        animate_tiles();
        frozen=waiting|paused|chip_gone|level_done;
        if (!frozen) { choose_moves(); move_objects(); run_clock(); }
        draw_scene(); show_frame();
        if (!obj_state[0] && (--VAR(0x60)&0x80)) chip_gone=1;
        draw_time();
        tank_phase=ram[0x3A82+tank_phase];
        slide_sounds();
    } while (!reload);
}

/* 1C82 */
static void init_video(void){
    SETW(0x18AF,0xE000); SETW(0x18AB,0xE000);
    VAR(0x18AF)=VAR(0x18B0)=0; VAR(0x18B1)=0xE0; VAR(0x18B2)=0xC0;       /* two pages */
    SETW(0x18AD,0xC000); VAR(0x18B6)=0;
    SETW(0x5E,0x7637); VAR(0x5D)=1;
}
/* 18B7, 1C6E, 38F2 */
void game_main(void){
    if (setjmp(reboot)) { memset(ram,0,sizeof ram); blit_round=0x7F; }
    load_raw(0); load_raw(1);              /* title data, then variables and tables */
    load_packed(2,0x1C6E); load_packed(0x10,SONG);
    clear_palette();
    sound_init(); init_video();
    VAR(0x79FA)=VAR(0x1D06);
    init_panel();
    setjmp(restart);
    int start;
    do {
        set_text_colors(4,1);
        if (!start_chosen()) title_screen();
    } while ((start=choose_start())==START_TITLE);
    set_text_colors(4,8);
    SETW(0x5E,0x7637); VAR(0x5D)=1;
    level=start>=0?start:start==START_STORY?0:first_level(); skip_counter=10; attempts=0; paused=0;
    if (start==START_ORIGINAL || start==START_STORY) { story(0); story(1); story(2); }
    make_passwords();
    if (start==START_ORIGINAL || start==START_CODE) enter_password();
    VAR(0x64)=VAR(0x65)=VAR(0x66)=0;
    for (int i=0;i<7;i++) ram[0x2739+i]=2;     /* "0000000" */
    for(;;) play_level();
}
