#ifndef SYNTH_H
#define SYNTH_H
#include "../game/plat.h"
#define SYNTH_RATE 48000
void synth_reset(void);
void synth_buffer(s16 *mono,int n);
void synth_run(u64 until);                 /* time in 1/16 us */
int  synth_samples(void);
void synth_volume(int effects,int music);  /* 256 = full */
#endif
