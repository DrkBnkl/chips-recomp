/* Runs the reconstruction with the same input. */
#include "script.h"
#include "../src/host/system.h"
#include "../src/host/synth.h"
#include "../src/game/game.h"
static u8 p,z; static int showing; static s16 au[2048]; static int guard; static FILE *wav;
u8 pad(void){ return p; } void menu_picture(int w){ (void)w; } int first_level(void){ return 0; } int choose_start(void){ return START_ORIGINAL; } int start_chosen(void){ return 0; } void level_picture(void){} void text_shown(const u8 *t,u8 y){ (void)t; (void)y; } const char *translated(u16 t){ (void)t; return 0; } int pause_button(void){ return z; }
void frame_ready(void){ script_picture(ram,&p,&z); showing=1; guard=0; }
void wait_vblank(void){
    if (!showing) p=z=0;
    synth_buffer(au,2048); system_frame(); if (wav) fwrite(au,2,synth_samples(),wav);
    if (ram[0x79FA]<=1) showing=0;
    if (++guard>2000) { fprintf(stderr,"stuck\n"); exit(2); }
}
int main(int c,char **v){ static u8 rom[0x20040]; FILE *f=fopen(v[1],"rb"); if (fread(rom,1,sizeof rom,f)!=sizeof rom) return 1; script_load(v[2]); out_=fopen(v[3],"w");
    if (getenv("ALOG")) { extern FILE *audio_log; audio_log=fopen(getenv("ALOG"),"w"); }
    if (c>4) wav=fopen(v[4],"wb"); system_init(rom+64); game_main(); return 0; }
