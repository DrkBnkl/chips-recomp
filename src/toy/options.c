#include "options.h"
#include "../host/saves.h"
#include "../host/lang.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static const Options standard={0,0,1,1,0, 8,10,10, 0, -1,1,3,0,
 {SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_SPACE,SDL_SCANCODE_C,SDL_SCANCODE_R,SDL_SCANCODE_2,SDL_SCANCODE_RETURN,SDL_SCANCODE_TAB,SDL_SCANCODE_BACKSPACE,SDL_SCANCODE_M},
 {SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,
  SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_RIGHTSTICK,SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER}};
Options opt;

/* ---------- file: one "name value" per line ---------- */
static const struct { const char *name; int *v; int lo,hi; } fields[]={
 {"classic",&opt.classic,0,1},{"quality",&opt.quality,0,3},{"tilt",&opt.tilt,0,2},{"zoom",&opt.zoom,0,2},{"fullscreen",&opt.full,0,1},
 {"volume",&opt.volume,0,10},{"music",&opt.music,0,10},{"effects",&opt.effects,0,10},{"level",&opt.last_level,0,148},{"language",&opt.lang,0,N_LANG-1},{"speech",&opt.speech,0,N_LANG},{"vibration",&opt.rumble,0,1},{"version",&opt.version,0,99}};
#define NF ((int)(sizeof fields/sizeof *fields))
static const char *file_name(void){ static char p[1100]; const char *d=data_dir(); if (!d) return 0; snprintf(p,sizeof p,"%ssettings.txt",d); return p; }
static int full_once;   /* full screen for this start only: not written to the file */
void options_full_once(void){ if (!opt.full) opt.full=full_once=1; }
static void use_language(void){ opt.lang=opt.speech?opt.speech-1:system_language(); }
void options_load(void){
    opt=standard; opt.version=0; const char *n=file_name(); FILE *f=n?fopen(n,"r"):0; char k[32],line[200]; int v,i;
    while (f && fgets(line,sizeof line,f)){
        if (sscanf(line,"%31s %d",k,&v)!=2) continue;      /* a damaged line does not cost the ones after it */
        for (i=0;i<NF;i++) if (!strcmp(k,fields[i].name) && v>=fields[i].lo && v<=fields[i].hi) *fields[i].v=v;
        if (sscanf(k,"key%d",&i)==1 && i>=0 && i<N_ACT && v>0 && v<SDL_NUM_SCANCODES) opt.key[i]=v;
        if (sscanf(k,"pad%d",&i)==1 && i>=0 && i<N_ACT && v>=0 && v<SDL_CONTROLLER_BUTTON_MAX) opt.pad[i]=v;
    }
    if (f) fclose(f);
    if (opt.version<2) {                   /* older files know neither rewinding nor the map: these took over two buttons */
        if (opt.key[ACT_RESTART]==SDL_SCANCODE_1) opt.key[ACT_RESTART]=standard.key[ACT_RESTART];
        if (opt.pad[ACT_RESTART]==SDL_CONTROLLER_BUTTON_LEFTSHOULDER) opt.pad[ACT_RESTART]=standard.pad[ACT_RESTART];
        if (opt.pad[ACT_MUSIC]==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) opt.pad[ACT_MUSIC]=standard.pad[ACT_MUSIC];
    }
    /* older files keep the language found at the first start: only a different one was chosen by the player */
    if (opt.version<3) opt.speech=opt.lang<0||opt.lang==system_language()?0:opt.lang+1;
    opt.version=3; use_language();
}
void options_save(void){
    const char *n=file_name(); FILE *f=n?fopen(n,"w"):0; if (!f) return;
    for (int i=0;i<NF;i++) fprintf(f,"%s %d\n",fields[i].name,full_once&&fields[i].v==&opt.full?0:*fields[i].v);
    for (int i=0;i<N_ACT;i++) fprintf(f,"key%d %d\npad%d %d\n",i,opt.key[i],i,opt.pad[i]);
    fclose(f);
}

/* ---------- pages ---------- */
enum { P_MAIN, P_START, P_SETTINGS, P_GRAPHICS, P_SOUND, P_CONTROLS, P_LEVELS, P_SAVE, P_LOAD, N_PAGE };
enum { R_ACTION, R_CHOICE, R_SLIDER, R_SWITCH, R_KEY, R_SLOT };
typedef struct { int kind; const char *label; int *v; const char *choice[6]; int go; } Row;
enum { GO_CLOSE=100, GO_BACK, GO_RESTART, GO_TITLE, GO_QUIT, GO_KEYS, GO_NEW, GO_CONTINUE, GO_CODE };
static const Row main_rows[]={{R_ACTION,"Weiterspielen",0,{0},GO_CLOSE},{R_ACTION,"Level neu starten",0,{0},GO_RESTART},{R_ACTION,"Level wählen",0,{0},P_LEVELS},{R_ACTION,"Spielstand speichern",0,{0},P_SAVE},{R_ACTION,"Spielstand laden",0,{0},P_LOAD},
 {R_ACTION,"Einstellungen",0,{0},P_SETTINGS},{R_ACTION,"Zum Titelbild",0,{0},GO_TITLE},{R_ACTION,"Spiel beenden",0,{0},GO_QUIT}};
static const Row start_rows[]={{R_ACTION,"Weiterspielen",0,{0},GO_CONTINUE},{R_ACTION,"Neues Spiel",0,{0},GO_NEW},{R_ACTION,"Level wählen",0,{0},P_LEVELS},{R_ACTION,"Spielstand laden",0,{0},P_LOAD},{R_ACTION,"Einstellungen",0,{0},P_SETTINGS},{R_ACTION,"Spiel beenden",0,{0},GO_QUIT}};
static const Row settings_rows[]={{R_ACTION,"Grafik",0,{0},P_GRAPHICS},{R_ACTION,"Ton",0,{0},P_SOUND},{R_ACTION,"Steuerung",0,{0},P_CONTROLS},{R_CHOICE,"Sprache",&opt.speech,{"Automatisch","Deutsch","English","Français","Español","Italiano"},0},{R_SWITCH,"Vibration",&opt.rumble,{0},0},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const Row save_rows[]={{R_SLOT,"Stand 1",0,{0},1},{R_SLOT,"Stand 2",0,{0},2},{R_SLOT,"Stand 3",0,{0},3},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const Row load_rows[]={{R_SLOT,"Automatisch",0,{0},0},{R_SLOT,"Stand 1",0,{0},1},{R_SLOT,"Stand 2",0,{0},2},{R_SLOT,"Stand 3",0,{0},3},{R_ACTION,"Zurück",0,{0},GO_BACK}};
/* the level page: a table of all levels, then these */
static const Row level_rows[]={{R_ACTION,"Code eingeben",0,{0},GO_CODE},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const Row graphics_rows[]={{R_CHOICE,"Darstellung",&opt.classic,{"Pixel in 3D","Original"},0},{R_CHOICE,"Qualität",&opt.quality,{"Auto","Hoch","Mittel","Niedrig"},0},
 {R_CHOICE,"Kamera",&opt.tilt,{"Flach","Normal","Steil"},0},{R_CHOICE,"Ausschnitt",&opt.zoom,{"Nah","Normal","Weit"},0},{R_SWITCH,"Vollbild",&opt.full,{0},0},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const Row sound_rows[]={{R_SLIDER,"Gesamt",&opt.volume,{0},0},{R_SLIDER,"Musik",&opt.music,{0},0},{R_SLIDER,"Geräusche",&opt.effects,{0},0},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const Row control_rows[]={{R_KEY,"Nach oben",0,{0},0},{R_KEY,"Nach unten",0,{0},0},{R_KEY,"Nach links",0,{0},0},{R_KEY,"Nach rechts",0,{0},0},{R_KEY,"Taste A (Bestätigen)",0,{0},0},{R_KEY,"Taste B",0,{0},0},
 {R_KEY,"Neustart (halten)",0,{0},0},{R_KEY,"Musik an/aus",0,{0},0},{R_KEY,"Pause",0,{0},0},{R_KEY,"3D / Original",0,{0},0},{R_KEY,"Zurückspulen (halten)",0,{0},0},{R_KEY,"Levelkarte",0,{0},0},{R_ACTION,"Standardbelegung",0,{0},GO_KEYS},{R_ACTION,"Zurück",0,{0},GO_BACK}};
static const struct { const char *title; const Row *r; int n; } pages[N_PAGE]={{"Menü",main_rows,8},{"Chip's Challenge",start_rows,6},{"Einstellungen",settings_rows,6},{"Grafik",graphics_rows,6},{"Ton",sound_rows,4},{"Steuerung",control_rows,14},{"Level wählen",level_rows,2},{"Spielstand speichern",save_rows,4},{"Spielstand laden",load_rows,5}};
enum { COLS=16, LINES=9 };
static int open_,home,page,row,column,waiting_key,in_level_,command,number, from_page[N_PAGE],from_row[N_PAGE], cell=-1,cell_at; static float slide,row_y[16],row_h,box_x,box_w,grid_y,cell_w,cell_h; static Uint32 stick_time,note_time; static int stick_dir; static const char *note_;

static int usable(int i){ const Row *r=&pages[page].r[i]; return !((page==P_MAIN && (r->go==GO_RESTART||r->go==P_SAVE) && !in_level_) || (r->go==GO_CONTINUE && !slot_info(0)->used && !opt.last_level && r->kind==R_ACTION)); }
static int unlocked(int l){ return l<=reached||best[l]>=0; }
static void show(int p){ page=p; row=column=0; cell=-1; while (row<pages[p].n-1&&!usable(row)) row++; if (p==P_LEVELS) cell=cell_at=reached; }
static void enter(int start,int lv){ open_=1; home=start?P_START:P_MAIN; in_level_=lv; waiting_key=0; slide=0; command=CMD_NONE; stick_dir=0; note_=0; show(home); }
void menu_open(int lv){ enter(0,lv); }
void menu_open_start(void){ enter(1,0); }
void menu_close(void){ if (open_) options_save(); open_=0; }
int menu_is_open(void){ return open_; }
int menu_command(void){ int c=command; command=CMD_NONE; return c; }
int menu_number(void){ return number; }
void menu_note(const char *text){ note_=text; note_time=SDL_GetTicks(); }
static void step(int d){
    if (page==P_LEVELS){
        if (cell>=0) { int c=cell+d*COLS; if (c<0) { cell_at=cell; cell=-1; row=1; } else if (c>=N_LEVEL) { cell_at=cell; cell=-1; row=0; } else cell=c; return; }
        row+=d; if (row<0) cell=N_LEVEL-COLS+cell_at%COLS; if (row>1) cell=cell_at%COLS; row=row<0?0:row>1?1:row; return;
    }
    do row=(row+d+pages[page].n)%pages[page].n; while (!usable(row));
}
static void change(int d,int wrap){
    const Row *r=&pages[page].r[row]; if (page==P_LEVELS) { if (cell>=0) cell=(cell+d+N_LEVEL)%N_LEVEL; return; }
    if (r->kind==R_SWITCH) *r->v^=1;
    if (r->kind==R_SLIDER) { int v=*r->v+d; if (v>=0&&v<=10) *r->v=v; }
    if (r->kind==R_CHOICE) { int n=0; while (n<6&&r->choice[n]) n++; int v=*r->v+d; if (wrap) v=(v+n)%n; if (v>=0&&v<n) *r->v=v; if (r->v==&opt.speech) use_language(); }
    if (r->kind==R_KEY) column^=1;
}
static void back(void){ if (page==home) { menu_close(); return; } int p=from_page[page],r=from_row[page]; show(p); row=r; options_save(); }
static void finish(int c,int n){ command=c; number=n; menu_close(); }
static void choose(int by_pad){
    const Row *r=&pages[page].r[row];
    if (page==P_LEVELS && cell>=0) { if (unlocked(cell)) finish(CMD_LEVEL,cell); else menu_note("Dieses Level ist noch nicht freigespielt"); return; }
    if (r->kind==R_KEY) { waiting_key=1; if (by_pad>=0) column=by_pad; return; }
    if (r->kind==R_SLOT) {
        if (page==P_SAVE) { command=CMD_SAVE; number=r->go; }
        else if (slot_info(r->go)->used) finish(CMD_LOAD,r->go); else menu_note("Dieser Platz ist leer");
        return; }
    if (r->kind!=R_ACTION) { change(1,1); return; }
    switch (r->go){
    case GO_CLOSE: menu_close(); break;
    case GO_BACK: back(); break;
    case GO_RESTART: finish(CMD_RESTART,0); break;
    case GO_TITLE: finish(CMD_TITLE,0); break;
    case GO_QUIT: finish(CMD_QUIT,0); break;
    case GO_NEW: finish(CMD_NEW,0); break;
    case GO_CONTINUE: finish(CMD_CONTINUE,0); break;
    case GO_CODE: finish(CMD_CODE,0); break;
    case GO_KEYS: memcpy(opt.key,standard.key,sizeof opt.key); memcpy(opt.pad,standard.pad,sizeof opt.pad); break;
    default: { int p=r->go; from_page[p]=page; from_row[p]=row; show(p); slide=.6f; }
    }
}
static void assign(int *list,int v){ for (int i=0;i<N_ACT;i++) if (list[i]==v) list[i]=list[row]; list[row]=v; waiting_key=0; }   /* swap instead of a double assignment */
static int row_at(int x,int y){ if (x<box_x||x>box_x+box_w) return -1; for (int i=0;i<pages[page].n;i++) if (usable(i)&&y>=row_y[i]&&y<row_y[i]+row_h) return i; return -1; }
int menu_event(const SDL_Event *e){
    if (!open_) return 0;
    switch (e->type){
    case SDL_KEYDOWN: {
        int k=e->key.keysym.scancode;
        if (waiting_key) { if (e->key.repeat) return 1; if (k==SDL_SCANCODE_ESCAPE) waiting_key=0; else { column=0; assign(opt.key,k); } return 1; }
        switch (k){
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: step(-1); break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: step(1); break;
        case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: change(-1,0); break;
        case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: change(1,0); break;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: if (!e->key.repeat) choose(-1); break;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: if (!e->key.repeat) back(); break;
        } return 1; }
    case SDL_CONTROLLERBUTTONDOWN: {
        int b=e->cbutton.button;
        if (waiting_key) { if (b==SDL_CONTROLLER_BUTTON_BACK) waiting_key=0; else { column=1; assign(opt.pad,b); } return 1; }
        switch (b){
        case SDL_CONTROLLER_BUTTON_DPAD_UP: step(-1); break; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: step(1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: change(-1,0); break; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: change(1,0); break;
        case SDL_CONTROLLER_BUTTON_A: choose(1); break;
        case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: back(); break;
        } return 1; }
    case SDL_CONTROLLERAXISMOTION: {
        if (waiting_key || e->caxis.axis>1) return 1;
        int d=e->caxis.value>18000?1:e->caxis.value<-18000?-1:0, code=d?(e->caxis.axis?2:1)*d:0;
        if (!d) { if (abs(stick_dir)==(e->caxis.axis?2:1)) stick_dir=0; return 1; }
        if (code!=stick_dir || SDL_GetTicks()-stick_time>220) { stick_dir=code; stick_time=SDL_GetTicks(); if (e->caxis.axis) step(d); else change(d,0); }
        return 1; }
    case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONDOWN: {
        SDL_Window *w=SDL_GetWindowFromID(e->type==SDL_MOUSEMOTION?e->motion.windowID:e->button.windowID); int ww=1,wh=1,dw=1,dh=1; if (w) { SDL_GetWindowSize(w,&ww,&wh); SDL_GL_GetDrawableSize(w,&dw,&dh); }
        int x=(e->type==SDL_MOUSEMOTION?e->motion.x:e->button.x)*dw/ww, y=(e->type==SDL_MOUSEMOTION?e->motion.y:e->button.y)*dh/wh, i=row_at(x,y);
        if (waiting_key) return 1;
        if (page==P_LEVELS && x>=box_x && x<box_x+cell_w*COLS && y>=grid_y && y<grid_y+cell_h*LINES) { cell=(int)((x-box_x)/cell_w)+(int)((y-grid_y)/cell_h)*COLS; if (e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT) choose(-1); return 1; }
        if (i>=0) { row=i; if (page==P_LEVELS&&cell>=0) { cell_at=cell; cell=-1; } }
        if (i>=0 && e->type==SDL_MOUSEMOTION && (e->motion.state&SDL_BUTTON_LMASK) && pages[page].r[i].kind==R_SLIDER) goto slider;
        if (e->type==SDL_MOUSEBUTTONDOWN && e->button.button==SDL_BUTTON_LEFT && i>=0){
            const Row *r=&pages[page].r[i]; float right=box_x+box_w;
            if (r->kind==R_SLIDER) { slider: { float a=box_x+box_w*.42f,b=box_x+box_w*.86f; int v=(int)floorf((x-a)/(b-a)*10+.5f); *pages[page].r[i].v=v<0?0:v>10?10:v; } }
            else if (r->kind==R_CHOICE) change(x<right-box_w*.255f?-1:1,1);
            else if (r->kind==R_KEY) { column=x>right-box_w*.26f; choose(-1); }
            else choose(-1);
        }
        return 1; }
    case SDL_MOUSEBUTTONUP: case SDL_KEYUP: case SDL_CONTROLLERBUTTONUP: return 1;
    }
    return 0;
}

/* ---------- drawing ---------- */
static const char *pad_name(int b){
    static const char *n[]={"A","B","X","Y","Back","Guide","Start","L3","R3","LB","RB","Kreuz hoch","Kreuz runter","Kreuz links","Kreuz rechts","Extra","P1","P2","P3","P4","Touchpad"};
    if (b>=SDL_CONTROLLER_BUTTON_DPAD_UP&&b<=SDL_CONTROLLER_BUTTON_DPAD_RIGHT) return tr(n[b]);
    return b>=0&&b<(int)(sizeof n/sizeof *n)?n[b]:"?";
}
static const char *key_name(int k){
    switch (k){ case SDL_SCANCODE_UP: return tr("Pfeil hoch"); case SDL_SCANCODE_DOWN: return tr("Pfeil runter"); case SDL_SCANCODE_LEFT: return tr("Pfeil links"); case SDL_SCANCODE_RIGHT: return tr("Pfeil rechts");
    case SDL_SCANCODE_SPACE: return tr("Leertaste"); case SDL_SCANCODE_RETURN: return tr("Enter"); case SDL_SCANCODE_TAB: return "Tab"; case SDL_SCANCODE_BACKSPACE: return tr("Rücktaste"); }
    const char *s=SDL_GetKeyName(SDL_GetKeyFromScancode(k)); return s&&*s?s:"?";
}
const char *action_name(int action,int gamepad){ return gamepad?pad_name(opt.pad[action]):key_name(opt.key[action]); }
static void fit_text(float x,float y,const char *s,float px,float room,const float *c,int right){ while (ui_width(s,px)>room&&px>1) { y+=px*.02f; px*=.96f; } ui_text(right?x-ui_width(s,px):x,y,s,px,c,0); }
#define RGB(h,a) {(h>>16)/255.f,(h>>8&255)/255.f,(h&255)/255.f,a}
void menu_draw(float w,float h,float t){
    /* the colours of the original */
    static const float shade[4]=RGB(0x000019,.42f),rim[4]=RGB(0xCCCCFF,1),frame[4]=RGB(0x9999CC,1),card[4]=RGB(0x000033,.985f),line[4]=RGB(0x333366,.75f),sel[4]=RGB(0xFFDD00,1),white[4]={1,1,1,1},dark[4]=RGB(0x000033,1),soft[4]=RGB(0x9999CC,1),title[4]=RGB(0x00AAFF,1),track[4]=RGB(0x000019,1),on[4]=RGB(0x00AA00,1),off[4]=RGB(0x666699,1),red[4]=RGB(0xCC1111,1),lock[4]=RGB(0x55558A,1),plain[4]=RGB(0x4A4A80,1);
    float u=fminf(h/100,w/140); int n=pages[page].n, shown=0; for (int i=0;i<n;i++) shown+=usable(i);
#ifdef TESTING
    slide=1;
#endif
    static float before; float dt=t-before; before=t; if (dt<0||dt>.25f) dt=.25f; slide+=(1-slide)*(1-expf(-15*dt));
    int levels=page==P_LEVELS,slots=page==P_SAVE||page==P_LOAD; row_h=page==P_CONTROLS?4.7f*u:levels?6*u:7.2f*u; float gap=page==P_CONTROLS?.7f*u:.9f*u; box_w=(page==P_CONTROLS?94:levels?100:slots?84:62)*u; if (levels) { cell_w=box_w/COLS; cell_h=5.6f*u; }
    float bh=13*u+shown*(row_h+gap)+6.5f*u+(levels?LINES*cell_h+10*u:0); box_x=7*u-(1-slide)*30*u; float y=(h-bh)/2;
    ui_panel(-4,-4,w+8,h+8,0,shade); ui_panel(box_x-4.4f*u,y-1.4f*u,box_w+8.8f*u,bh+2.8f*u,2.2f*u,rim); ui_panel(box_x-3.9f*u,y-.9f*u,box_w+8.3f*u,bh+2.3f*u,1.9f*u,frame); ui_panel(box_x-2.6f*u,y+.2f*u,box_w+5.2f*u,bh-.2f*u,1.2f*u,card);
    ui_text(box_x+1*u,y+2.6f*u,page==P_START?pages[page].title:tr(pages[page].title),6.4f*u,title,0);
    if (page==P_CONTROLS) { ui_text(box_x+box_w*.49f,y+7.2f*u,tr("Tastatur"),2.7f*u,soft,0); ui_text(box_x+box_w*.755f,y+7.2f*u,tr("Gamepad"),2.7f*u,soft,0); }
    y+=12.5f*u; float px=page==P_CONTROLS?3.1f*u:levels?3.6f*u:4.2f*u, ty=(row_h-px*1.42f)/2; char b[96];
    if (levels){
        grid_y=y;
        for (int i=0;i<N_LEVEL;i++){
            float x=box_x+i%COLS*cell_w,yy=y+i/COLS*cell_h,m=.35f*u; int s=i==cell,open=unlocked(i),done=best[i]>=0; snprintf(b,sizeof b,"%d",i+1); float p=2.9f*u;
            if (s) ui_panel(x+.05f*u,yy+.05f*u,cell_w-.1f*u,cell_h-.1f*u,1.1f*u,sel);
            if (!s) ui_panel(x+m,yy+m,cell_w-2*m,cell_h-2*m,.9f*u,done?on:open?plain:line); ui_text(x+(cell_w-ui_width(b,p))/2,yy+(cell_h-p*1.42f)/2,b,p,s?dark:open?white:lock,0);
        }
        y+=LINES*cell_h+1.2f*u; int c=cell>=0?cell:cell_at;
        snprintf(b,sizeof b,tr("Level %d: %s"),c+1,unlocked(c)?level_name_of(c):tr("noch gesperrt")); fit_text(box_x+1*u,y,b,4*u,box_w*.62f,sel,0);
        if (best[c]>0) snprintf(b,sizeof b,tr("geschafft, Rest %d s"),best[c]); else snprintf(b,sizeof b,"%s",best[c]==0?tr("geschafft"):unlocked(c)?tr("offen"):"");
        ui_text(box_x+box_w-1*u-ui_width(b,3.2f*u),y+.6f*u,b,3.2f*u,white,0); y+=8.0f*u;
    }
    for (int i=0;i<n;i++){
        if (!usable(i)) { row_y[i]=-1e6f; continue; }
        const Row *r=&pages[page].r[i]; int s=i==row&&!(levels&&cell>=0); row_y[i]=y; float grow=s?.3f*u*(1+.25f*sinf(t*5)):0; const float *c=s?dark:white; float right=box_x+box_w;
        ui_panel(box_x-grow,y-grow*.5f,box_w+2*grow,row_h+grow,1.2f*u,s?(r->go==GO_QUIT&&r->kind==R_ACTION?red:sel):line); if (s&&r->go==GO_QUIT&&r->kind==R_ACTION) c=white;
        fit_text(box_x+2.6f*u,y+ty,tr(r->label),px,r->kind==R_KEY?box_w*.45f-2.6f*u:r->kind==R_SLIDER?box_w*.38f:r->kind==R_CHOICE?box_w*.48f:r->kind==R_SLOT?box_w*.31f:box_w*.72f,c,0);
        if (r->kind==R_ACTION && r->go<GO_CLOSE) ui_text(right-4.6f*u,y+ty,">",px,c,0);
        if (r->kind==R_ACTION && r->go==GO_CONTINUE) { snprintf(b,sizeof b,tr("Level %d"),(slot_info(0)->used?slot_info(0)->lv:opt.last_level)+1); ui_text(right-2.6f*u-ui_width(b,px),y+ty,b,px,c,0); }
        if (r->kind==R_SLOT) { const SlotInfo *o=slot_info(r->go); const float *d=s?dark:soft;
            if (!o->used) fit_text(right-2.6f*u,y+ty,tr("leer"),px,30*u,d,1);
            else { snprintf(b,sizeof b,"%d  %s",o->lv+1,level_name_of(o->lv)); fit_text(box_x+box_w*.36f,y+ty+.3f*u,b,3.6f*u,box_w*.32f,c,0); fit_text(right-2*u,y+ty+.6f*u,o->when,3.2f*u,box_w*.29f,d,1); } }
        if (r->kind==R_CHOICE) { const char *v=r->v==&opt.speech&&*r->v?r->choice[*r->v]:tr(r->choice[*r->v]); float mid=right-box_w*.255f, p=px; while (ui_width(v,p)>box_w*.33f) p*=.95f; ui_text(mid-ui_width(v,p)/2,y+(row_h-p*1.42f)/2,v,p,c,0); ui_text(right-box_w*.475f,y+ty,"<",px,c,0); ui_text(right-3.8f*u,y+ty,">",px,c,0); }
        if (r->kind==R_SWITCH) { float bw=8.4f*u,bb=4.4f*u,by=y+(row_h-bb)/2,bx=right-bw-2*u; ui_panel(bx,by,bw,bb,.9f*u,*r->v?on:off); ui_panel(bx+(*r->v?bw-bb+.5f*u:.5f*u),by+.5f*u,bb-u,bb-u,.6f*u,white); }
        if (r->kind==R_SLIDER) { float a=box_x+box_w*.42f,e=box_x+box_w*.86f,yy=y+row_h/2,k=a+(e-a)**r->v/10; char num[8]; snprintf(num,sizeof num,"%d",*r->v);
            ui_panel(a,yy-.75f*u,e-a,1.5f*u,.4f*u,track); if (*r->v) ui_panel(a,yy-.75f*u,k-a,1.5f*u,.4f*u,on); ui_panel(k-1.4f*u,yy-1.9f*u,2.8f*u,3.8f*u,.6f*u,white); ui_text(right-2*u-ui_width(num,px),y+ty,num,px,c,0); }
        if (r->kind==R_KEY) for (int k=0;k<2;k++) { float x=box_x+box_w*(k?.745f:.48f),kw=box_w*.245f; int me=s&&column==k; const char *v=waiting_key&&me?(t-floorf(t)<.6f?tr("Drücken"):""):k?pad_name(opt.pad[i]):key_name(opt.key[i]);
            float p=px; while (ui_width(v,p)>kw-2*u&&p>1.5f*u) p*=.93f;
            ui_panel(x,y+.6f*u,kw,row_h-1.2f*u,.8f*u,me?dark:track); ui_text(x+(kw-ui_width(v,p))/2,y+(row_h-p*1.42f)/2,v,p,me?sel:white,0); }
        y+=row_h+gap;
    }
    int told=note_&&SDL_GetTicks()-note_time<2600;
    const char *help=tr(told?note_:waiting_key?"Neue Taste drücken, Esc bricht ab":page==P_CONTROLS?"Enter: ändern   Links/Rechts: Tastatur oder Gamepad":"Pfeile: wählen, ändern   Enter: bestätigen   Esc: zurück"); float hp=2.5f*u; while (ui_width(help,hp)>box_w-2*u) hp*=.95f;
    ui_text(box_x+1*u,y+1.0f*u,help,told?3*u:hp,told?sel:soft,0);
}
