#ifndef GAME_H
#define GAME_H
#include "plat.h"
#define W(a)       ((u16)(ram[(u16)(a)]|ram[(u16)((a)+1)]<<8))
#define SETW(a,v)  do{ u16 _v=(v); ram[(u16)(a)]=(u8)_v; ram[(u16)((a)+1)]=_v>>8; }while(0)
/* unpack.c */
void load_raw(int file); u16 load_packed(int file,u16 dst);
/* text.c */
void render_text(u16 text,u16 sprite); void letter_rows(u8 code,u8 *rows); int letter_parts(u8 code,u8 *rows); int text_codes(const char *utf8,u8 *codes,int max); void draw_chip_count(void); void draw_level_number(void); void draw_time(void);
void init_panel(void); int text_width_of(u16 text,int line,int word,int *from); void set_text_colors(u8 body,u8 last); void set_message_color(u8 c);
void select_text(u8 n); void text_line(void); void text_block(void);
void show_score(void);
/* render.c */
void animate_tiles(void); void draw_scene(void); void show_frame(void); void draw(u16 list);
/* logic.c */
void make_passwords(void); void choose_moves(void); void move_objects(void); void run_clock(void);
void slide_sounds(void); void place_objects(void); void start_level(void); u8 rng(void);
/* sound.c */
void sound_init(void); void sound_tick(void); int sfx_channel(u8 id); void stop_channel(u8 ch);
void music_start(u16 song); void music_stop(void); void music_toggle(void); u32 sound_period(void);
/* menu.c */
int pad_event(u8 *buttons); void hotkeys(void); void wait_release(void); void play_music(u8 n); void play_level_music(void);
void pause_text(void); void draw_messages(void);
void game_main(void); void back_to_game(void);
/* intro.c */
void title_screen(void); void ending(void);
/* mandel.c */
void mandelbrot(void);
#endif
