/* Game state of Chip's Challenge (Lynx). While the decompilation is in progress all
   state keeps its original address, so original and reconstructed code can share it. */
#ifndef STATE_H
#define STATE_H
#include "plat.h"

/* ---- objects: slot 0 is always Chip ---- */
#define MAX_OBJ 128
static u8 *const obj_state = ram+0x1000;  /* bits 0-1 direction, 2-5 type, 6 dying, 7 wants to move */
static u8 *const obj_x     = ram+0x1080;  /* position in 1/8 cells */
static u8 *const obj_y     = ram+0x1100;
static u8 *const obj_under = ram+0x1200;  /* the tile the object stands on */
enum { OBJ_DYING=0x40, OBJ_MOVING=0x80, OBJ_TYPE=0x7C };
enum { DIR_N, DIR_E, DIR_S, DIR_W };
enum { CHIP=1, BUG, PARAMECIUM, FIREBALL, GLIDER, BALL, BLOCK, TANK, WALKER, BLOB, TEETH };
#define TYPE(t) ((t)<<2)
#define DEAD_CHIP   (OBJ_DYING|0x06)      /* first frame of the death animations */
#define DEAD_SPLASH (OBJ_DYING|0x0C)

/* ---- tiles; a map cell with bit 7 set holds object number (cell & 0x7F) ---- */
enum { T_FLOOR, T_WALL, T_ICE, T_DIRT, T_FAKE_WALL,
       T_FORCE_N, T_FORCE_E, T_FORCE_S, T_FORCE_W, T_FORCE_RANDOM,
       T_ICE_CORNER1, T_ICE_CORNER2, T_ICE_CORNER3, T_ICE_CORNER4, T_TELEPORT,
       T_ICE_SKATES, T_FIRE_BOOTS, T_SUCTION_BOOTS, T_FLIPPERS,
       T_FIRE, T_WATER, T_THIEF, T_POPUP_WALL, T_TOGGLE_OPEN, T_TOGGLE_CLOSED, T_GREEN_BUTTON,
       T_DOOR0, T_DOOR1, T_DOOR2, T_DOOR3, T_KEY0, T_KEY1, T_KEY2, T_KEY3,
       T_BLUE_BUTTON, T_COMPUTER_CHIP, T_SOCKET, T_EXIT, T_HIDDEN_WALL1, T_HIDDEN_WALL2,
       T_BOMB=0x2C, T_TRAP, T_BROWN_BUTTON, T_CLONER, T_RED_BUTTON, T_EXTRA_CHIP, T_HIDDEN_WALL3, T_HINT };
#define MAP      0x0C00                   /* 32 x 32 cells */
#define LINK_LO  0x0400                   /* per cell: button target / teleport destination */
#define LINK_HI  0x0800
static u8 *const tile_block = ram+0x3D73; /* who may not enter: bits 0-3 side, 4-6 class of object */
static u8 *const tile_flags = ram+0x3DA7; /* bits 0-3 sides that cannot be left, 5 ice, 6 slides, 7 special */

/* ---- variables ---- */
#define VAR(a) ram[a]
#define cur_lo        VAR(0x0B)           /* map address of the object being handled */
#define cur_hi        VAR(0x0C)
#define dst_lo        VAR(0x0D)           /* map address it wants to enter */
#define dst_hi        VAR(0x0E)
#define level         VAR(0x0A)           /* 0-based */
#define scroll_x      VAR(0x1C)
#define scroll_y      VAR(0x1D)
#define has_skates    VAR(0x20)
#define has_suction   VAR(0x21)
#define has_fireboots VAR(0x22)
#define has_flippers  VAR(0x23)
#define chip_gone     VAR(0x24)
#define tank_phase    VAR(0x25)
#define chips_lo      VAR(0x26)           /* computer chips still needed */
#define chips_hi      VAR(0x27)
#define level_done    VAR(0x28)          /* 1 = exit reached, 2 = score shown */
#define last_move     VAR(0x29)
static u8 *const keys = ram+0x2A;
#define probing       VAR(0x2E)           /* 1: only test a move, 0: do it, 0x80: test after teleport */
#define turn          VAR(0x2F)
#define skip_counter  VAR(0x39)          /* tries left until skipping is offered */
#define try_timer     VAR(0x3A)
#define death_cause   VAR(0x3D)           /* 1 time, 2 creature / fire / water / bomb */
#define rng_lo        VAR(0x44)
#define rng_hi        VAR(0x45)
#define pad_left      VAR(0x47)           /* directions not tried yet this turn */
#define random_floor  VAR(0x4A)
#define pushed        VAR(0x4F)
#define time_lo       VAR(0x1180)
#define time_hi       VAR(0x1181)
#define time_div      VAR(0x3BDB)
#define pad_prev      VAR(0x1D48)
#define pad_newest    VAR(0x1D49)

/* ---- constant tables that stay in the game data ---- */
static const u8 *const pad_to_state  = ram+0x1D4A;
static const u8 *const pad_bit       = ram+0x1E15;  /* pad bit for each direction */
static const u8 *const step_delta    = ram+0x1CF7;  /* dy at [d], dx at [d+1] */
static const u8 *const type_speed    = ram+0x3E26;
static const u8 *const death_next    = ram+0x3C40;
static const u8 *const turn_order    = ram+0x3D3F;
static const u8 *const block_mask    = ram+0x3DF6;
static u8 *const password = ram+0x1280;             /* 4 pages, one letter each */

/* ---- functions ---- */
enum { SFX_CLICK=0, SFX_POPUP=1, SFX_THIEF=2, SFX_EXIT=3, SFX_DOOR=5, SFX_ICE=6, SFX_BOOTSTEP=7,
       SFX_BUMP=8, SFX_DEATH=9, SFX_CLEAR=0x0B, SFX_SPLASH=0x0C, SFX_FORCE=0x0E, SFX_PUSH=0x0F,
       SFX_FIREWALK=0x10, SFX_SWIM=0x11 };
u8   rng(void);
void sfx(u8 id);
int  sfx_channel(u8 id);                  /* channel used, or -1 */
void cell_of(u8 o);
void follow_link(u8 o);
int  is_dead(u8 o);
int  try_move(u8 o);                      /* 0 = free (and pushes/unlocks unless probing) */
void update_object(u8 o);
void enter_tile(u8 o, int arrived);
void remove_object(u8 o);
void reset_boots(void);
void swap_toggle_walls(void);
#endif
