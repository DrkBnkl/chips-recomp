/* Native runtime for recompiled Atari Lynx code: shared state and memory access */
#ifndef LYNX_H
#define LYNX_H
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;

/* CPU registers (flags kept unpacked) */
extern u8 A, X, Y, S; extern u16 PC;
extern u8 fC, fZ, fI, fD, fV, fN;      /* fZ: 1 = zero */

extern u8 ram[0x10000];
extern u8 codemap[0x10000];            /* 1 = byte belongs to translated code */
extern u16 code_wr;                    /* address of the latest such change */
extern u32 code_gen;                   /* bumped whenever such a byte changes */
extern u64 now, next_event;            /* 16 MHz ticks */
extern int frame_done, irq_line, halted;
extern u32 framebuf[102*160];          /* XRGB8888 */

enum { BTN_A=0x01, BTN_B=0x02, BTN_OPT2=0x04, BTN_OPT1=0x08,
       BTN_LEFT=0x10, BTN_RIGHT=0x20, BTN_UP=0x40, BTN_DOWN=0x80 };
extern u8 joystick, switches;          /* switches bit0 = pause */

#define AUDIO_RATE 48000
extern s16 audio_out[8192*2]; extern int audio_n;

u8 io_read(u16 a);
void io_write(u16 a, u8 v);
void hw_sync(void);
int  hw_init(const u8 *rom, size_t len); /* 0 = ok; loads the start picture and the start code */
void hw_native_rom(void);                /* services the system ROM's page select */
void run_frame(void);                    /* run until the next vertical blank */

/* one basic block; provided by the recompiled code (or the analysis tool) */
void step_block(void);

static inline u8 RD(u16 a){ return a < 0xFC00 ? ram[a] : io_read(a); }
static inline void WR(u16 a, u8 v){
    if (a < 0xFC00) { if (codemap[a] && ram[a] != v) { code_gen++; code_wr = a; } ram[a] = v; }
    else io_write(a, v);
}
#endif
