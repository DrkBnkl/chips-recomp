#ifndef PNG_H
#define PNG_H
#include "../game/plat.h"
u32 crc32(const u8 *p,int n);
int png_write(const char *file,int w,int h,const u8 *rgba);      /* not compressed */
#endif
