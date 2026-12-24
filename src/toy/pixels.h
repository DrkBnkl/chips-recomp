/* Turns the game's own 12x12 pictures into solid objects made of pixels. All pictures are
   read from the running game (that is, from the player's ROM). Unit = one map cell. */
#ifndef PIXELS_H
#define PIXELS_H
#include "../game/plat.h"
enum { LYING, STANDING };
enum { N_LAYER=53, L_BLOCK=52 };              /* pictures of all tiles, then the movable block */
#define CLEAR 255
typedef struct { int x,y,w,h; u8 p[48*48]; } Pic;
/* solid parts: a textured box (mesh -1) or a baked pixel mesh */
typedef struct { float m[12], size[4], color[4], mat[4]; } Inst;
typedef struct { int mesh; Inst i; } Part;
enum { MAX_PART=9000 };
extern Part parts[MAX_PART]; extern int n_part;
extern u8 layer[N_LAYER][144];
int  picture_of(u16 list,Pic *out);            /* decode one sprite of the game */
void read_layers(void);                        /* the tiles as they look right now */
void read_object(int o,int *mesh,int *ball);   /* the picture object o shows right now */
int  figure(int kind,int direction);           /* a mesh of its own, not from the running level */
int  lettering(const char *text,u32 rgb);      /* a word in the game's letters, lying; 8 pixels per letter */
void add_mesh(int mesh,float x,float y,float z,float size,float lean_back);   /* lean_back 0: lying */
void parts_clear(void);
void add_board(void);
void add_tile(int cell,int tile,int pressed);
void add_object(int kind,int dying,int mesh,float x,float z,float hop);
void add_bit(float x,float y,float z,float size,u32 rgb,float glow);   /* a loose pixel */
void lift_parts(int from,float up);            /* everything placed since then */
void add_relief(int mesh,float w,float h);
int  bake(int way,int w,int h,float ox,float oy,const u32 *rgb,const float *lo,const float *hi,int reuse); /* rgb 0 = empty */
u32  pen_rgb(int pen);
int  make_mesh(const float *v,int nv,const u32 *idx,int ni,int reuse);   /* renderer: 9 floats per corner */
#endif
