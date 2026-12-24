#ifndef SYSTEM_H
#define SYSTEM_H
#include "../game/plat.h"
#define FRAME_TICKS 267120u                /* 16 MHz / 59.9 */
extern u32 picture[102*160]; extern int flipped;
void system_init(const u8 *cartridge);
void system_frame(void); void convert_picture(void);
void show_boot_picture(void);
#endif
