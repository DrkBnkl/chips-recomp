#ifndef RECOMP_H
#define RECOMP_H
#include "lynx.h"
typedef struct { u16 pc; u8 len; const u8 *bytes, *mask; void (*fn)(void); } Block;
extern const Block blocks[]; extern const int n_blocks;
extern u16 missing_pc;             /* set when no translated block exists */
void dispatch_init(void);
#endif
