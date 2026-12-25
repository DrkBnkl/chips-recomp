/* Progress, saved games and level names. */
#ifndef SAVES_H
#define SAVES_H
#include "../game/plat.h"
enum { N_LEVEL=144, N_SLOT=4 };                /* slot 0 is written automatically */
typedef struct { int used,lv,exact; char when[24]; } SlotInfo;   /* exact: in the middle of the level */
extern int reached; extern short best[N_LEVEL];   /* highest open level; time left when solved, -1 = not solved */
const char *data_dir(void);                    /* where everything the player makes is kept, with a separator at the end; 0 if there is none */
void saves_load(void);
void progress_reach(int lv); void progress_solved(int lv,int time_left);
const SlotInfo *slot_info(int slot);
int  slot_save(int slot,int lv,int exact);     /* 0 if the file could not be written */
int  slot_open(int slot);                         /* read it; slot_apply puts it into the running level */
int  slot_apply(void);
const char *level_name_of(int lv);             /* read from the cartridge */
#endif
