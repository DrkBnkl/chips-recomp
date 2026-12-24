/* Selects the translated block for the current PC. Blocks are only used while the
   code they were made from is actually in memory. There is no interpreter here. */
#include "recomp.h"

#include <stdio.h>
#include <string.h>
static u16 first[65536]; static const Block *cur[65536]; static u32 gen[65536];
u16 missing_pc;
void dispatch_init(void){
    for (int i=n_blocks-1;i>=0;i--){
        const Block *b=&blocks[i]; first[b->pc]=i+1;
        for (int k=0;k<b->len;k++) if (!b->mask||b->mask[k]) codemap[(u16)(b->pc+k)]=1;
    }
}
static int match(const Block *b){
    const u8 *p=ram+b->pc;
    if (!b->mask) return !memcmp(p,b->bytes,b->len);
    for (int k=0;k<b->len;k++) if ((p[k]&b->mask[k])!=b->bytes[k]) return 0;
    return 1;
}
const Block *lookup(void){
    u16 pc=PC;
    if (gen[pc]==code_gen) return cur[pc];
    for (int i=first[pc]; i && i<=n_blocks && blocks[i-1].pc==pc; i++)
        if (match(&blocks[i-1])){ gen[pc]=code_gen; return cur[pc]=&blocks[i-1]; }
    missing_pc=pc; halted=3;
    fprintf(stderr,"no translated code for $%04X (bytes %02X %02X %02X)\n",pc,ram[pc],ram[pc+1],ram[pc+2]);
    return 0;
}
void step_original(void){ const Block *b=lookup(); if (b) b->fn(); }
