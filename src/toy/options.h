/* The player's settings and the menu that changes them. */
#ifndef OPTIONS_H
#define OPTIONS_H
#include <SDL.h>
#include "../game/plat.h"
enum { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_A, ACT_B, ACT_RESTART, ACT_MUSIC, ACT_PAUSE, ACT_VIEW, ACT_REWIND, ACT_MAP, N_ACT };
typedef struct {
    int classic, quality, tilt, zoom, full;         /* quality 0 = automatic */
    int volume, music, effects;                           /* 0..10 */
    int last_level;
    int lang, rumble, version;                            /* lang: the language in use */
    int speech;                                           /* the choice: 0 = as the system, else lang+1 */
    int key[N_ACT], pad[N_ACT];
} Options;
extern Options opt;
enum { CMD_NONE, CMD_RESTART, CMD_TITLE, CMD_QUIT, CMD_NEW, CMD_CONTINUE, CMD_LEVEL, CMD_CODE, CMD_SAVE, CMD_LOAD };
void options_load(void); void options_save(void); void options_full_once(void);
void menu_open(int in_level); void menu_open_start(void); int menu_is_open(void); void menu_close(void);
int  menu_event(const SDL_Event *e);       /* 1 = the menu used it */
int  menu_command(void);                   /* what the player chose, once */
int  menu_number(void);                    /* its level (0-based) or slot */
void menu_note(const char *text);          /* answer shown in the open menu */
void menu_draw(float w,float h,float t);   /* called by the renderer */
const char *action_name(int action,int gamepad);   /* the key or button assigned to it */
/* drawing services of the renderer, in pixels */
void ui_panel(float x,float y,float w,float h,float r,const float *rgba);
void ui_text(float x,float y,const char *s,float px,const float *rgba,const float *edge);
float ui_width(const char *s,float px);
#endif
