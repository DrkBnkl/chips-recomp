/* Going back in time: for every step of the game the parts of its memory that changed are kept. */
#ifndef REWIND_H
#define REWIND_H
void  rewind_reset(void);                  /* a level begins: nothing before this moment */
void  rewind_note(void);                   /* once per step of the game */
int   rewind_step(void);                   /* one step back; 0 = beginning reached */
int   rewind_steps(void);                  /* how many are possible */
#endif
