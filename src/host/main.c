/* Window, sound, keyboard and gamepad (SDL2). Pictures come from the toy renderer
   (OpenGL 3.3); without OpenGL the original graphics are shown through SDL. */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "system.h"
#include "synth.h"
#include "../game/game.h"
#include "../game/state.h"
#include "../toy/toy.h"
#include "saves.h"
#include "rewind.h"
#include "lang.h"
#include "png.h"
#include "../toy/options.h"
#ifdef TESTING
static void test_step(void);
#endif
static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex; static SDL_AudioDeviceID dev;
static SDL_GameController *gc; static u8 buttons, pause_; static int frames=-1, fast; static double next_time;
enum { NOTHING=-100 };
static int toy, playing, in_level, release, start=NOTHING, ready, leave_, resume, inject, inject_time, step_ready, want_back, map_on; static char dropped[1024];

/* remember where the player is: exactly, unless the level is over */
static void autosave(void){
    if (!toy || in_level<=0) return;
    int alive=obj_state[0]&&!(obj_state[0]&OBJ_DYING)&&!level_done&&!chip_gone, l=level_done?level+1:level;
    if (l<N_LEVEL) slot_save(0,l,alive&&!resume);
}
static void quit(int code){ if (toy && playing) { autosave(); options_save(); } SDL_Quit(); exit(code); }
static void fail(const char *m){ fprintf(stderr,"%s\n",m); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Chip's Challenge",m,win); quit(1); }
u8  pad(void){ return buttons; }
int pause_button(void){ return pause_; }
void level_picture(void){
    in_level=2; ready=1; if (toy) toy_note_level();
    static int shown=-1,solved; if (level>=N_LEVEL) return;
    if (!level_done) solved=0; else if (!solved) { solved=1; progress_solved(level,time_lo|time_hi<<8); }
    if (!level_done) { opt.last_level=level; progress_reach(level); if (shown!=level) { shown=level; if (toy&&!resume) slot_save(0,level,0); } }
}
void menu_picture(int which){ ready=1; if (toy) toy_note_menu(which); }
void text_shown(const u8 *t,u8 y){ if (toy) toy_note_text(t,y); }
void frame_ready(void){ if (in_level) in_level--; step_ready=1; if (toy) toy_capture(); }
int  first_level(void){ return opt.last_level; }
int  start_chosen(void){ return start!=NOTHING; }

static void apply_options(void){
    static int full=-1, vol=-1; int v=opt.volume*10000+opt.music*100+opt.effects;
    if (full!=opt.full) { if (full>=0||opt.full) SDL_SetWindowFullscreen(win,opt.full?SDL_WINDOW_FULLSCREEN_DESKTOP:0); full=opt.full; }
    if (vol!=v) { vol=v; synth_volume(opt.volume*opt.effects*256/100,opt.volume*opt.music*256/100); }
    toy_gamepad(gc!=0);
}
#ifdef TESTING
static int test_hold[N_ACT];
#endif
static int pressed(const Uint8 *k,int action){
#ifdef TESTING
    if (test_hold[action]) return 1;
#endif
    /* second choices work as long as nobody else uses these keys */
    static const int also[N_ACT][3]={{SDL_SCANCODE_W},{SDL_SCANCODE_S},{SDL_SCANCODE_A},{SDL_SCANCODE_D},{SDL_SCANCODE_X},{SDL_SCANCODE_Y,SDL_SCANCODE_Z},{SDL_SCANCODE_1},{0},{SDL_SCANCODE_P},{SDL_SCANCODE_V},{SDL_SCANCODE_Q},{0}};
    if (k[opt.key[action]] || (gc && SDL_GameControllerGetButton(gc,opt.pad[action]))) return 1;
    for (int i=0;i<3&&also[action][i];i++){ int used=0; for (int j=0;j<N_ACT;j++) used|=opt.key[j]==also[action][i]; if (!used && k[also[action][i]]) return 1; }
    return 0;
}
static void read_input(void){
    SDL_Event e; static int view_held, map_held, restart_held;
    while (SDL_PollEvent(&e)){
        if (e.type==SDL_QUIT) quit(0);
        if (e.type==SDL_CONTROLLERDEVICEADDED && !gc) gc=SDL_GameControllerOpen(e.cdevice.which);
        if (e.type==SDL_CONTROLLERDEVICEREMOVED && gc && e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc))) { SDL_GameControllerClose(gc); gc=0; }
        if (e.type==SDL_DROPFILE) { snprintf(dropped,sizeof dropped,"%s",e.drop.file); SDL_free(e.drop.file); }
        if (e.type==SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym==SDLK_F11 || (e.key.keysym.sym==SDLK_f && (e.key.keysym.mod&(KMOD_GUI|KMOD_CTRL))))) { opt.full^=1; continue; }
        if (menu_is_open()) { menu_event(&e); release=1; continue; }
        if (map_on && ((e.type==SDL_KEYDOWN && !e.key.repeat) || e.type==SDL_CONTROLLERBUTTONDOWN || e.type==SDL_MOUSEBUTTONDOWN)) { map_on=0; release=1; continue; }
        int menu=(e.type==SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym==SDLK_ESCAPE || (e.key.keysym.sym==SDLK_COMMA && (e.key.keysym.mod&KMOD_GUI)))) || (e.type==SDL_CONTROLLERBUTTONDOWN && e.cbutton.button==SDL_CONTROLLER_BUTTON_BACK);
        if (menu) { if (!toy || !playing) quit(0); menu_open(in_level>0); }
    }
    if (menu_is_open()!=(SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE) && playing) SDL_ShowCursor(menu_is_open()?SDL_ENABLE:SDL_DISABLE);
    apply_options();
    switch (menu_command()){
    case CMD_QUIT: quit(0); break;
    case CMD_RESTART: inject=P_OPT1; inject_time=8; break;
    case CMD_TITLE: autosave(); leave_=1; break;
    case CMD_NEW: autosave(); start=START_STORY; break;
    case CMD_CODE: autosave(); start=START_CODE; break;
    case CMD_LEVEL: autosave(); start=menu_number(); break;
    case CMD_CONTINUE: resume=slot_open(0)&&slot_info(0)->exact; start=slot_info(0)->used?slot_info(0)->lv:opt.last_level; break;
    case CMD_LOAD: { int n=menu_number(), l=slot_info(n)->lv, ok=slot_open(n), exact=slot_info(n)->exact; if (!ok) break; autosave(); resume=exact; start=l; break; }
    case CMD_SAVE: { int ok=obj_state[0]&&!(obj_state[0]&OBJ_DYING)&&!level_done&&!chip_gone; menu_note(!ok?"Gerade nicht möglich: Das Level ist vorbei":slot_save(menu_number(),level,1)?"Gespeichert":"Speichern hat nicht geklappt"); break; }
    }
    const Uint8 *k=SDL_GetKeyboardState(0); u8 b=0; int x=gc?SDL_GameControllerGetAxis(gc,SDL_CONTROLLER_AXIS_LEFTX):0, y=gc?SDL_GameControllerGetAxis(gc,SDL_CONTROLLER_AXIS_LEFTY):0;
    int turned=flipped && !(toy && toy_active(opt.classic));    /* the 3D view is never upside down */
    if (pressed(k,ACT_LEFT) ||x<-14000) b|=turned?P_RIGHT:P_LEFT;
    if (pressed(k,ACT_RIGHT)||x> 14000) b|=turned?P_LEFT:P_RIGHT;
    if (pressed(k,ACT_UP)   ||y<-14000) b|=turned?P_DOWN:P_UP;
    if (pressed(k,ACT_DOWN) ||y> 14000) b|=turned?P_UP:P_DOWN;
    if (pressed(k,ACT_A)) b|=P_A;
    if (pressed(k,ACT_B)) b|=P_B;
    if (pressed(k,ACT_MUSIC)) b|=P_OPT2;
    int z=pressed(k,ACT_PAUSE), v=pressed(k,ACT_VIEW), m=pressed(k,ACT_MAP), r=pressed(k,ACT_RESTART);
    want_back=pressed(k,ACT_REWIND) || (gc && SDL_GameControllerGetAxis(gc,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>12000);
    restart_held=r&&!release&&!menu_is_open()?restart_held+1:0;                     /* held for a moment, so that nobody restarts by accident */
    if (r && (z || restart_held>=20)) b|=P_OPT1;
    if (toy && in_level>0 && !level_done && restart_held>3 && restart_held<20) toy_banner("Neustart (halten)",(restart_held-3)/17.f);
    if (m && !map_held && toy && in_level>0 && !menu_is_open() && !release) { map_on=1; release=1; }
    map_held=m;
    if (v && !view_held && !menu_is_open() && !release) opt.classic^=1;
    view_held=v;
    if (release) { if (menu_is_open() || map_on || b || z || v || m || r || want_back) b=z=want_back=0; else release=0; }     /* keys used in the menu do not reach the game */
    if (inject_time) { inject_time--; b=inject_time>2?inject:0; }
    buttons=b; pause_=z;
}
#ifdef TESTING
/* lines: frame pad(hex) pause | frame s file | frame m addr value | frame v (switch view) */
static void test_step(void){
    static FILE *f; static int at=-1,n; static char l[200]; static u8 b,z;
    if (!f) f=fopen(getenv("CHIPS_TEST"),"r");
    for (n++;;){
        if (at<0) { if (!f||!fgets(l,200,f)) { at=1<<30; break; } sscanf(l,"%d",&at); }
        if (at>n) break;
        char k[20],a[100]=""; unsigned v=0; sscanf(l,"%*d %19s %99s %x",k,a,&v);
        if (k[0]=='s') toy_screenshot(a); else if (k[0]=='h') test_hold[atoi(a)]=v; else if (k[0]=='m') ram[strtoul(a,0,16)]=v; else if (k[0]=='v') opt.classic^=1; else if (k[0]=='k') { SDL_Event e={0}; e.type=SDL_KEYDOWN; e.key.keysym.scancode=SDL_GetScancodeFromName(a); e.key.keysym.sym=SDL_GetKeyFromScancode(e.key.keysym.scancode); SDL_PushEvent(&e); } else if (k[0]=='o') { ((int*)&opt)[atoi(a)]=v; } else { b=strtoul(k,0,16); z=a[0]=='1'; }
        at=-1;
    }
    if (!inject_time&&!menu_is_open()) { buttons=b|(buttons&P_OPT1); pause_=z; }
}
#endif
static void one_frame(void);
static void shake(void){                    /* the gamepad feels what happens */
    int e=toy_events(); static int was; int p=in_level>0&&pushed&&!level_done; if (p&&!was) e|=EV_PUSH; was=p;
    if (!gc || !opt.rumble || !e) return;
    if (e&EV_BLAST) SDL_GameControllerRumble(gc,0xC000,0xA000,320); else if (e&EV_SPLASH) SDL_GameControllerRumble(gc,0x5000,0x7000,180); else if (e&EV_DONE) SDL_GameControllerRumble(gc,0x3000,0x9000,260); else if (e&EV_PUSH) SDL_GameControllerRumble(gc,0x2800,0,70);
}
static void sound_frame(void){
    static s16 mono[2048], stereo[4096];
    synth_buffer(mono,2048); system_frame();
    int n=synth_samples();
    for (int i=0;i<n;i++) stereo[2*i]=stereo[2*i+1]=mono[i];
    if (dev && SDL_GetQueuedAudioSize(dev)<SYNTH_RATE/2) SDL_QueueAudio(dev,stereo,n*4);
}
/* draw the state the game has been put back to, without letting the drawing change anything */
static void show_restored(void){
    static u8 keep[0xC000]; u8 b=buttons; int z=pause_, lv=in_level; buttons=pause_=0;
    memcpy(keep,ram,sizeof keep); if (toy) toy_quiet(1);
    draw_scene(); if (toy) toy_capture();
    if (display_page!=W(0x18AB)) memcpy(ram+display_page,ram+W(0x18AB),160*102/2);
    memcpy(ram,keep,sizeof keep); convert_picture();
    if (toy) toy_quiet(0);
    buttons=b; pause_=z; in_level=lv;
}
/* rewind while the button is held; then the game waits for a direction */
static void go_back(void){
    float due=0; int held=0, more=0;        /* more: on until a moment before the accident */
    for (;;){
        int gone=!obj_state[0]||(obj_state[0]&OBJ_DYING); if (gone) more=12;
        if ((want_back || more) && (rewind_steps() || want_back)){
            if (more && !gone && !want_back) more--;
            due+=held<40?.34f:held<150?.8f:2; held++; int moved=0;
            while (due>=1) { due-=1; moved|=rewind_step(); }
            if (moved) show_restored(); else if (!rewind_steps()) more=0;
            if (toy) toy_banner("Zurückspulen",rewind_steps()/(float)(rewind_steps()+held+60));
        } else { held=0; due=0; more=0; if (buttons&~(P_OPT1|P_OPT2)) break; if (toy) toy_banner("Weiter mit einer Richtungstaste",-1); }
        one_frame();
        while (menu_is_open() || map_on) one_frame();
        if (leave_ || start!=NOTHING || inject_time || (buttons&P_OPT1)) break;
    }
    if (toy) toy_banner(0,0);
}
void wait_vblank(void){
    static int passed; playing=1;
    if (resume && in_level>0) {                /* the level has just been set up: now put the saved game into it */
        resume=0; if (slot_apply()) { ram[0x32]=1; if (ram[0x46]) ram[0x46]--; }      /* it goes on with the first key */
    }
    if (toy && in_level>0 && !ram[0x32] && ++passed>=1200) { passed=0; autosave(); }
    if (step_ready) { step_ready=0; if (in_level>0) { if (ram[0x32]) rewind_reset(); else if (!ram[0x1D07] && !chip_gone && level_done!=2) rewind_note(); } }
    sound_frame(); one_frame();
    if (want_back && in_level>0 && !ram[0x1D07] && !menu_is_open() && rewind_steps()) go_back();
    while (menu_is_open() || map_on) one_frame();        /* the game and its music stand still */
    if ((leave_ || start!=NOTHING) && ready) { leave_=0; in_level=0; back_to_game(); }
}
/* after the title: the start menu, while its music plays on */
int choose_start(void){
    if (start==NOTHING && !toy) return START_ORIGINAL;
    if (start==NOTHING) { menu_open_start(); while (menu_is_open()) { sound_frame(); one_frame(); } }
    int s=start; start=NOTHING; return s==NOTHING?START_TITLE:s;
}
static void one_frame(void){
    if (toy) { toy_map(map_on); toy_present(picture,opt.classic&&!map_on); shake(); }
    else {
        SDL_UpdateTexture(tex,0,picture,160*4);
        SDL_SetRenderDrawColor(ren,0,0,0,255); SDL_RenderClear(ren); SDL_RenderCopy(ren,tex,0,0); SDL_RenderPresent(ren);
    }
    static int vsync=-1; static double last; double hz=(double)SDL_GetPerformanceFrequency(), t=SDL_GetPerformanceCounter()/hz;
    if (vsync<0){                          /* a 60 Hz display sets the pace itself; a slower one must not */
        SDL_DisplayMode m; vsync=0;
        if (toy && !fast && !SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(win)<0?0:SDL_GetWindowDisplayIndex(win),&m)) { vsync=m.refresh_rate>=59&&m.refresh_rate<=61; if (m.refresh_rate && m.refresh_rate<59) SDL_GL_SetSwapInterval(0); }
        if (fast) SDL_GL_SetSwapInterval(0);
    }
    double took=t-last; last=t;
    if (toy && !fast) toy_speed(took);
    if (vsync && took>.012) next_time=t;
    else {
        if (next_time<t-0.1) next_time=t;
        next_time+=FRAME_TICKS/16e6;
        if (next_time>t && !fast) { SDL_Delay((Uint32)((next_time-t)*1000)); last=SDL_GetPerformanceCounter()/hz; if (toy) last=t; }
    }
    read_input();
#ifdef TESTING
    test_step();
#endif
    if (!--frames) quit(0);
}
/* the cartridge: named on the command line, dropped before, or lying next to the program */
static u8 file[0x20041];
static const u8 *load_rom(const char *path){
    FILE *f=fopen(path,"rb"); if (!f) return 0;
    size_t n=fread(file,1,sizeof file,f); fclose(f);
    const u8 *rom = n==0x20040 && !memcmp(file,"LYNX",4) ? file+64 : n==0x20000 ? file : 0;
    return rom && crc32(rom,0x20000)==0x6A5F53ED ? rom : 0;
}
static const u8 *find_rom(const char *arg){
    const u8 *rom; char p[2048]; char *base=SDL_GetBasePath(); const char *pref=data_dir();
    if (arg && (rom=load_rom(arg))) return rom;
    if (base) { snprintf(p,sizeof p,"%sgame.lnx",base); if ((rom=load_rom(p))) return rom; }
    const char *image=getenv("APPIMAGE"), *cut=image?strrchr(image,'/'):0;
    if (cut) { snprintf(p,sizeof p,"%.*s/game.lnx",(int)(cut-image),image); if ((rom=load_rom(p))) return rom; }                 /* beside the AppImage */
    if (base) { snprintf(p,sizeof p,"%s../../../game.lnx",base); if ((rom=load_rom(p))) return rom; }     /* beside Chips.app */
    if (pref) { snprintf(p,sizeof p,"%sgame.lnx",pref); if (!arg && (rom=load_rom(p))) return rom; }
    if (!toy || (SDL_GetWindowFlags(win)&SDL_WINDOW_HIDDEN)) return 0;
    int wrong=arg!=0;
    for (;;){
        toy_message(tr(wrong?"Diese Datei passt nicht":"ROM hier hineinziehen"),tr("Chip's Challenge (USA, Europe) für Atari Lynx, .lnx"));
        SDL_Delay(30); dropped[0]=0; read_input();
        if (dropped[0]){
            rom=load_rom(dropped); wrong=!rom;
            if (rom && pref) { snprintf(p,sizeof p,"%sgame.lnx",pref); FILE *f=fopen(p,"wb"); if (f) { fwrite(rom,1,0x20000,f); fclose(f); } }
            if (rom) return rom;
        }
    }
}
int main(int argc,char **argv){
    const char *path=0,*art=0; int no_gl=0; options_load(); saves_load(); if (opt.last_level>reached && opt.last_level<N_LEVEL) reached=opt.last_level;
    for (int i=1;i<argc;i++) {
        if (!strcmp(argv[i],"--frames") && i+1<argc) { frames=atoi(argv[++i]); fast=1; }   /* self test */
        else if (!strcmp(argv[i],"--fullscreen")) opt.full=1;
        else if (!strcmp(argv[i],"--classic")) opt.classic=1;
        else if (!strcmp(argv[i],"--no-gl")) no_gl=1;
        else if (!strcmp(argv[i],"--bilder") && i+1<argc) art=argv[++i];                 /* pictures for the Steam library */
        else if (argv[i][0]!='-') path=argv[i];
    }
    const char *mode=getenv("RECOMPLAUNCHER_MODE"); if (mode && !strcmp(mode,"bigpicture")) options_full_once();
    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED,"0");
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER)) fail(SDL_GetError());
    Uint32 flags=SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI|(opt.full?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
    if (art) flags=SDL_WINDOW_HIDDEN|SDL_WINDOW_ALLOW_HIGHDPI;
    if (!no_gl){
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE); SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
        win=SDL_CreateWindow("Chip's Challenge",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1280,800,flags|SDL_WINDOW_OPENGL);
        if (win && !(toy=toy_init(win))) { fprintf(stderr,"OpenGL 3.3 fehlt, zeige Originalgrafik\n"); SDL_DestroyWindow(win); win=0; }
    }
    if (!toy){
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
        win=SDL_CreateWindow("Chip's Challenge",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,960,612,flags);
        if (win) ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
        if (win && !ren) ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
        if (ren) tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_XRGB8888,SDL_TEXTUREACCESS_STREAMING,160,102);
        if (!tex) fail(SDL_GetError());
        SDL_RenderSetLogicalSize(ren,160,102);
    }
    const u8 *rom=find_rom(path);
    if (art) {
        if (!rom || !toy) { fprintf(stderr,"Bilder brauchen das ROM und OpenGL 3.3\n"); return 1; }
        system_init(rom); load_raw(0); load_raw(1); load_packed(2,0x1C6E);
        int ok=toy_art(art); SDL_Quit(); return !ok;
    }
    if (!rom) fail(tr("ROM nicht gefunden oder falsch. Erwartet wird Chip's Challenge (USA, Europe) für Atari Lynx: chips spiel.lnx"));
    SDL_ShowCursor(SDL_DISABLE);
    SDL_AudioSpec want={0}; want.freq=SYNTH_RATE; want.format=AUDIO_S16SYS; want.channels=2; want.samples=512;
    dev=SDL_OpenAudioDevice(0,0,&want,0,0); if (dev) SDL_PauseAudioDevice(dev,0);
    system_init(rom); apply_options();         /* the volume counts from the first sound on */
    if (!toy || opt.classic) { show_boot_picture(); for (int i=0;i<180 && !buttons;i++) wait_vblank(); }
    game_main();
    return 0;
}
