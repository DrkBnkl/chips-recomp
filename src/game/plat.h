/* Services the reconstructed game needs from the machine it runs on. */
#ifndef PLAT_H
#define PLAT_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
extern u8 ram[0x10000];                    /* game data, loaded from the cartridge */

/* pad() bits */
enum { P_A=1, P_B=2, P_OPT2=4, P_OPT1=8, P_LEFT=0x10, P_RIGHT=0x20, P_UP=0x40, P_DOWN=0x80 };
u8   pad(void);
int  pause_button(void);
void flip_screen(void);                    /* pause + option 2: left-handed grip */

/* sprite lists: origin and target buffer stay set between calls */
extern u16 blit_x, blit_y, blit_target, blit_round;
void blit(u16 list);

enum { PIC_NONE, PIC_TITLE, PIC_ENDING, PIC_STORY, PIC_SKIP, PIC_PASSWORD };
void menu_picture(int which);              /* one of these screens is being drawn */
int  first_level(void);                    /* suggested at the start (0-based) */
enum { START_ORIGINAL=-1, START_STORY=-2, START_TITLE=-3, START_CODE=-4 };
int  choose_start(void);                   /* after the title: a level (0-based) or one of these */
int  start_chosen(void);                   /* a start is already chosen: no title */
void sound_source(u8 channel,int music);   /* what is now playing on a channel */
void level_picture(void);                  /* the level is being drawn (not a menu) */
void text_shown(const u8 *codes,u8 y);     /* a line of text is being drawn */
const char *translated(u16 text);          /* the same text in the player's language, lines split by |, or 0 */
void frame_ready(void);                    /* a complete picture is in the back buffer */
void wait_vblank(void);                    /* shows `display_page` for one frame */
extern u16 display_page;
void set_palette(u16 table);               /* 16 green, then 16 blue/red bytes */
void clear_palette(void);
void stop_sound_driver(void);
void start_sound(void);                    /* from now on sound_tick() runs every sound_period() */

u8   cart_byte(u32 pos);
void audio_write(u8 reg,u8 v);             /* 4 channels x 8 registers */
u8   audio_read(u8 reg);
#endif
