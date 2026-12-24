/* Runs the translated original and records every finished picture. */
#include "recomp.h"
#include "script.h"
void step_original(void);
static int drop;
void step_block(void){
    if (PC==0x1C6E) { memset(ram,0,256); memset(ram+0x200,0,0x1680); }                  /* garbage left by the console start-up */
    if (PC==0x30D8) script_picture(ram,&joystick,&switches);
    if (PC==0x39CA && (joystick||switches)) drop=1;     /* waiting for release: let go */
    if (PC==0x39C7 && drop) { joystick=switches=0; drop=0; }
    step_original();
}
int main(int c,char **v){ static u8 rom[0x20040]; FILE *f=fopen(v[1],"rb"); size_t n=fread(rom,1,sizeof rom,f); script_load(v[2]); out_=fopen(v[3],"w");
    if (getenv("ALOG")) { extern FILE *audio_log; audio_log=fopen(getenv("ALOG"),"w"); }
    if (hw_init(rom,n)) return 1; dispatch_init(); while (!halted) { run_frame(); audio_n=0; } fclose(out_); return halted; }
