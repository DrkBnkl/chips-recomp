#include "rewind.h"
#include "../game/plat.h"
#include <stdlib.h>
#include <string.h>
enum { BLOCK=64, END=0x8000, KEPT=6000 };  /* above END: music, sound driver, the two screens; 6000 steps = 5 minutes */
typedef struct { int n; struct { u16 at; u8 old[BLOCK]; } c[]; } Step;
static u8 shadow[END]; static Step *step_[KEPT]; static int first,count;
/* what must run on: which screen is shown, frame counter, sound effects */
static int stays(int a){ return (a>=0x18AB&&a<=0x18B6)||(a>=0x7950&&a<=0x79FA)||a==0x5D; }
void rewind_reset(void){ while (count) { count--; free(step_[(first+count)%KEPT]); } first=0; memcpy(shadow,ram,END); }
int  rewind_steps(void){ return count; }
void rewind_note(void){
    u16 list[END/BLOCK]; int n=0;
    for (int b=0;b<END/BLOCK;b++) if (memcmp(shadow+b*BLOCK,ram+b*BLOCK,BLOCK)) list[n++]=b;
    Step *s=malloc(sizeof *s+n*sizeof s->c[0]); if (!s) { rewind_reset(); return; }
    s->n=n; for (int i=0;i<n;i++) { int a=list[i]*BLOCK; s->c[i].at=a; memcpy(s->c[i].old,shadow+a,BLOCK); memcpy(shadow+a,ram+a,BLOCK); }
    if (count==KEPT) { free(step_[first]); first=(first+1)%KEPT; count--; }
    step_[(first+count++)%KEPT]=s;
}
int rewind_step(void){
    if (!count) return 0;
    /* first undo what happened since the last step was kept */
    for (int a=0;a<END;a++) if (ram[a]!=shadow[a] && !stays(a)) ram[a]=shadow[a];
    Step *s=step_[(first+--count)%KEPT];
    for (int i=0;i<s->n;i++) for (int k=0;k<BLOCK;k++) { int a=s->c[i].at+k; shadow[a]=s->c[i].old[k]; if (!stays(a)) ram[a]=shadow[a]; }
    free(s); return 1;
}
