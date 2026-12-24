#ifndef TOY_H
#define TOY_H
#include <SDL.h>
#include "../game/plat.h"
int  toy_init(SDL_Window *w);              /* 0 if OpenGL 3.3 is not available */
void toy_capture(void);                    /* a finished picture: remember the game state */
void toy_note_level(void); void toy_note_menu(int which); void toy_note_text(const u8 *codes,u8 y);
void toy_gamepad(int connected);           /* which buttons the hints name */
void toy_present(const u32 *picture,int classic); /* one display frame */
int  toy_active(int classic);              /* the game is shown in 3D */
void toy_speed(float seconds);             /* time per frame, to lower the quality if needed */
void toy_message(const char *a,const char *b);
enum { EV_BLAST=1, EV_SPLASH=2, EV_DONE=4, EV_PUSH=8 };
int  toy_events(void);                     /* what happened since the last call */
void toy_quiet(int yes);                   /* going back in time: no effects */
void toy_map(int on);                      /* show the whole level */
void toy_banner(const char *german,float full); /* a note above the picture until the next frame; full < 0: no bar, 0: remove */
int  toy_art(const char *directory);       /* pictures for the Steam library, 0 = failed */
int  toy_screenshot(const char *file);
#endif
