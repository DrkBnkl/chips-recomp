/* Shared by the SDL program and the tests: memory, palette, frame timing. */
#include "system.h"
#include "synth.h"
#include "../game/game.h"
#include <string.h>
u8 ram[0x10000]; u16 display_page; u32 picture[102*160]; int flipped;
static const u8 *rom; static u32 pal[16]; static u64 clock_, next_tick; static int sound_on;
u8 cart_byte(u32 p){ return rom[p&0x1FFFF]; }
void set_palette(u16 a){ for (int i=0;i<16;i++) { u8 g=ram[a+i], b=ram[a+16+i]; pal[i]=(b&15)*0x110000u|(g&15)*0x1100u|(b>>4)*0x11u; } }
void clear_palette(void){ memset(pal,0,sizeof pal); }
void flip_screen(void){ flipped=!flipped; }
void system_init(const u8 *cartridge){ rom=cartridge; memset(ram,0,sizeof ram); synth_reset(); clock_=0; next_tick=0; }
void stop_sound_driver(void){ sound_on=0; }
void start_sound(void){ sound_on=1; next_tick=clock_; }
/* one 59.9 Hz frame: the music driver runs from its own timer in between */
void system_frame(void){
    u64 end=clock_+FRAME_TICKS;
    if (sound_on) while (next_tick<end) { if (next_tick>clock_) synth_run(next_tick); sound_tick(); next_tick+=sound_period(); }
    synth_run(end); clock_=end; convert_picture();
}
void convert_picture(void){
    u16 a=display_page;
    for (int i=0;i<102*80;i++,a++){
        int o=flipped?102*160-1-2*i:2*i, s=flipped?-1:1;
        picture[o]=pal[ram[a]>>4]; picture[o+s]=pal[ram[a]&15];
    }
}
/* the cartridge's start picture, normally shown while the console checks the cartridge */
void show_boot_picture(void){
    load_raw(0); blit_x=blit_y=0; blit_target=0x0400; blit(0xA7E0); set_palette(0xA7C0); display_page=0x0400;
}
