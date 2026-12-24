/* Languages: menus and the game's own texts. English game texts come from the cartridge. */
#ifndef LANG_H
#define LANG_H
#include "../game/plat.h"
enum { L_DE, L_EN, L_FR, L_ES, L_IT, N_LANG };
const char *tr(const char *german);           /* menu text in the chosen language */
const char *caption(int i);                   /* side panel: level, time, chips, left */
int  system_language(void);
void texts_check(void);                       /* self test: every text must fit the screen */
#endif
