/* Draws the running game with solid pixels. The renderer only reads the game's state: it
   keeps the last two pictures and moves everything smoothly from one to the next. */
#include "toy.h"
#include "gl.h"
#include "shaders.h"
#include "pixels.h"
#include "font.h"
#include "options.h"
#include "../host/lang.h"
#include "../host/png.h"
#include "../game/game.h"
#include "../game/state.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define X(t,n) t p##n;
GL_LIST(X)
#undef X
static SDL_Window *win; static SDL_GLContext ctx;
static GLuint prog_solid,prog_depth,prog_post,prog_flat, vao_box,vbo_part,ibo_box, vao_none,vao_flat,vbo_flat, tex_font,tex_pic,tex_tile;
static int n_box; enum { MAX_MESH=4096 }; static struct { GLuint vao,vbo,ibo; int n; } baked[MAX_MESH]; static int n_baked;
static GLuint fb_shadow,tex_shadow,fb_top,tex_top,fb_ms,rb_col,rb_dep,fb_res,tex_res,tex_dep; static int W_,H_,samples; static int RW,RH,quality;          /* window and internal size */
enum { SHADOW=2048, TOP=512 };

/* ---------- small helpers ---------- */
typedef struct { float m[16]; } M4;                       /* column major */
static M4 mmul(M4 a,M4 b){ M4 r; for (int c=0;c<4;c++) for (int i=0;i<4;i++) { float s=0; for (int k=0;k<4;k++) s+=a.m[k*4+i]*b.m[c*4+k]; r.m[c*4+i]=s; } return r; }
static void norm(float *v){ float l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]); v[0]/=l; v[1]/=l; v[2]/=l; }
static M4 look(const float *e,const float *c,const float *up){
    float f[3]={c[0]-e[0],c[1]-e[1],c[2]-e[2]}; norm(f);
    float s[3]={f[1]*up[2]-f[2]*up[1],f[2]*up[0]-f[0]*up[2],f[0]*up[1]-f[1]*up[0]}; norm(s);
    float u[3]={s[1]*f[2]-s[2]*f[1],s[2]*f[0]-s[0]*f[2],s[0]*f[1]-s[1]*f[0]};
    M4 r={{s[0],u[0],-f[0],0, s[1],u[1],-f[1],0, s[2],u[2],-f[2],0, 0,0,0,1}};
    r.m[12]=-(s[0]*e[0]+s[1]*e[1]+s[2]*e[2]); r.m[13]=-(u[0]*e[0]+u[1]*e[1]+u[2]*e[2]); r.m[14]=f[0]*e[0]+f[1]*e[1]+f[2]*e[2]; return r;
}
static M4 persp(float fov,float asp,float n,float f){ float t=1/tanf(fov/2); M4 r={{t/asp,0,0,0, 0,t,0,0, 0,0,(f+n)/(n-f),-1, 0,0,2*f*n/(n-f),0}}; return r; }
static M4 ortho(float l,float r_,float b,float t,float n,float f){ M4 r={{2/(r_-l),0,0,0, 0,2/(t-b),0,0, 0,0,-2/(f-n),0, -(r_+l)/(r_-l),-(t+b)/(t-b),-(f+n)/(f-n),1}}; return r; }
static GLuint shader(GLenum k,const char *src){
    GLuint s=gl(CreateShader)(k); GLint ok; gl(ShaderSource)(s,1,&src,0); gl(CompileShader)(s); gl(GetShaderiv)(s,GL_COMPILE_STATUS,&ok);
    if (!ok) { char l[2000]; gl(GetShaderInfoLog)(s,2000,0,l); fprintf(stderr,"shader: %s\n",l); }
    return s;
}
static GLuint program(const char *v,const char *f){
    GLuint p=gl(CreateProgram)(); GLint ok; gl(AttachShader)(p,shader(GL_VERTEX_SHADER,v)); gl(AttachShader)(p,shader(GL_FRAGMENT_SHADER,f)); gl(LinkProgram)(p); gl(GetProgramiv)(p,GL_LINK_STATUS,&ok);
    if (!ok) { char l[2000]; gl(GetProgramInfoLog)(p,2000,0,l); fprintf(stderr,"link: %s\n",l); return 0; }
    return p;
}
#define U(p,n) gl(GetUniformLocation)(p,n)

/* ---------- meshes ---------- */
static float mv[4000]; static unsigned short mi[8000]; static int nv,ni;
static void vert(float ax,float ay,float az,float nx,float ny,float nz){ float v[7]={ax,ay,az,1,nx,ny,nz}; memcpy(mv+nv*7,v,28); nv++; }
static void build_box(void){                               /* a cube sphere, split along its middle lines: any rounded box */
    enum { K=2 }; const float PI=3.14159265f;
    for (int f=0;f<6;f++){
        int ax=f/2, s=f&1?1:-1, base=nv, L=2*(K+1);
        for (int i=0;i<L;i++) for (int j=0;j<L;j++){
            float u=i<=K?-1+(float)i/K:(float)(i-K-1)/K, v=j<=K?-1+(float)j/K:(float)(j-K-1)/K;
            float d[3],c[3]; d[ax]=s; d[(ax+1)%3]=tanf(u*PI/4); d[(ax+2)%3]=tanf(v*PI/4); norm(d);
            c[ax]=s; c[(ax+1)%3]=i<=K?-1:1; c[(ax+2)%3]=j<=K?-1:1; vert(c[0],c[1],c[2],d[0],d[1],d[2]);
        }
        for (int i=0;i<L-1;i++) for (int j=0;j<L-1;j++) { int p=base+i*L+j,q[6]={p,p+1,p+L,p+1,p+L+1,p+L}; for (int k=0;k<6;k++) mi[ni++]=q[s<0?k:5-k]; }
    }
    GLuint b; gl(GenVertexArrays)(1,&vao_box); gl(BindVertexArray)(vao_box);
    gl(GenBuffers)(1,&b); gl(BindBuffer)(GL_ARRAY_BUFFER,b); gl(BufferData)(GL_ARRAY_BUFFER,nv*28,mv,GL_STATIC_DRAW);
    gl(EnableVertexAttribArray)(0); gl(VertexAttribPointer)(0,4,GL_FLOAT,0,28,0); gl(EnableVertexAttribArray)(1); gl(VertexAttribPointer)(1,3,GL_FLOAT,0,28,(void*)16);
    gl(GenBuffers)(1,&ibo_box); gl(BindBuffer)(GL_ELEMENT_ARRAY_BUFFER,ibo_box); gl(BufferData)(GL_ELEMENT_ARRAY_BUFFER,ni*2,mi,GL_STATIC_DRAW); n_box=ni;
    for (int i=0;i<6;i++) { gl(EnableVertexAttribArray)(2+i); gl(VertexAttribDivisor)(2+i,1); }
    gl(GenBuffers)(1,&vbo_part);
}
int make_mesh(const float *v,int n,const u32 *idx,int ni_,int m){
    if (m<0) { if (n_baked>=MAX_MESH) return -1; m=n_baked++; }
    if (!baked[m].vao) { gl(GenVertexArrays)(1,&baked[m].vao); gl(GenBuffers)(1,&baked[m].vbo); gl(GenBuffers)(1,&baked[m].ibo); }
    gl(BindVertexArray)(baked[m].vao); gl(BindBuffer)(GL_ARRAY_BUFFER,baked[m].vbo); gl(BufferData)(GL_ARRAY_BUFFER,n*36,v,GL_STATIC_DRAW);
    gl(EnableVertexAttribArray)(0); gl(VertexAttribPointer)(0,3,GL_FLOAT,0,36,0); gl(EnableVertexAttribArray)(1); gl(VertexAttribPointer)(1,3,GL_FLOAT,0,36,(void*)12); gl(EnableVertexAttribArray)(8); gl(VertexAttribPointer)(8,3,GL_FLOAT,0,36,(void*)24);
    gl(BindBuffer)(GL_ELEMENT_ARRAY_BUFFER,baked[m].ibo); gl(BufferData)(GL_ELEMENT_ARRAY_BUFFER,ni_*4,idx,GL_STATIC_DRAW); baked[m].n=ni_;
    for (int i=0;i<6;i++) { gl(EnableVertexAttribArray)(2+i); gl(VertexAttribDivisor)(2+i,1); }
    gl(BindVertexArray)(0); return m;
}

/* ---------- start ---------- */
static GLuint texture(int w,int h,GLint in,GLenum fmt,GLenum type,const void *d,GLint filter){
    GLuint t; gl(GenTextures)(1,&t); gl(BindTexture)(GL_TEXTURE_2D,t); gl(TexImage2D)(GL_TEXTURE_2D,0,in,w,h,0,fmt,type,d);
    gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter); gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE); gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE); return t;
}
static GLuint depth_target(int n,GLuint *t,int compare){
    GLuint f; *t=texture(n,n,GL_DEPTH_COMPONENT24,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,0,GL_LINEAR);
    if (compare) { gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE); gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL); }
    float w[4]={1,1,1,1}; gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER); gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER); gl(TexParameterfv)(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,w);
    gl(GenFramebuffers)(1,&f); gl(BindFramebuffer)(GL_FRAMEBUFFER,f); gl(FramebufferTexture2D)(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,*t,0); gl(DrawBuffer)(GL_NONE); gl(ReadBuffer)(GL_NONE); return f;
}
int toy_init(SDL_Window *w){
    win=w; ctx=SDL_GL_CreateContext(w); if (!ctx) return 0;
    int ok=1;
#define X(t,n) p##n=(t)SDL_GL_GetProcAddress("gl" #n); if (!p##n) ok=0;
    GL_LIST(X)
#undef X
    if (!ok) { SDL_GL_DeleteContext(ctx); return 0; }
    SDL_GL_SetSwapInterval(1);
    prog_solid=program(VS_SOLID,FS_SOLID); prog_depth=program(VS_SOLID,FS_DEPTH); prog_post=program(VS_QUAD,FS_POST); prog_flat=program(VS_FLAT,FS_FLAT);
    if (!prog_solid||!prog_depth||!prog_post||!prog_flat) { SDL_GL_DeleteContext(ctx); return 0; }
    build_box(); fb_shadow=depth_target(SHADOW,&tex_shadow,1); fb_top=depth_target(TOP,&tex_top,0);
    gl(PixelStorei)(GL_UNPACK_ALIGNMENT,1); tex_font=texture(FONT_W,FONT_H,GL_R8,GL_RED,GL_UNSIGNED_BYTE,font_sdf,GL_LINEAR);
    tex_pic=texture(160,102,GL_RGBA8,GL_BGRA,GL_UNSIGNED_BYTE,0,GL_NEAREST); tex_tile=texture(12,12*N_LAYER,GL_RGBA8,GL_BGRA,GL_UNSIGNED_BYTE,0,GL_NEAREST);
    gl(GenVertexArrays)(1,&vao_none); gl(GenVertexArrays)(1,&vao_flat); gl(BindVertexArray)(vao_flat); gl(GenBuffers)(1,&vbo_flat); gl(BindBuffer)(GL_ARRAY_BUFFER,vbo_flat);
    for (int i=0;i<3;i++) { gl(EnableVertexAttribArray)(i); gl(VertexAttribPointer)(i,4,GL_FLOAT,0,48,(void*)(size_t)(i*16)); }
    gl(GetIntegerv)(GL_MAX_SAMPLES,&samples); if (samples>4) samples=4;
    return 1;
}
static void resize(int w,int h){
    static const float scale[4]={1,.78f,.6f,.45f}; static const int fixed[4]={0,0,1,2}; int q=opt.quality?fixed[opt.quality]:quality; float k=scale[q]; if (h*k>1440) k=1440.f/h;
    int rw=w*k,rh=h*k; W_=w; H_=h; static int lastq=-1; if (rw==RW&&rh==RH&&q==lastq) return;
    lastq=q;
    if (RW) { gl(DeleteFramebuffers)(1,&fb_ms); gl(DeleteFramebuffers)(1,&fb_res); gl(DeleteRenderbuffers)(1,&rb_col); gl(DeleteRenderbuffers)(1,&rb_dep); gl(DeleteTextures)(1,&tex_res); gl(DeleteTextures)(1,&tex_dep); }
    RW=w=rw; RH=h=rh; int samples_=q>1?samples/2:samples; if (samples_<1) samples_=1;
    gl(GenFramebuffers)(1,&fb_ms); gl(BindFramebuffer)(GL_FRAMEBUFFER,fb_ms);
    gl(GenRenderbuffers)(1,&rb_col); gl(BindRenderbuffer)(GL_RENDERBUFFER,rb_col); gl(RenderbufferStorageMultisample)(GL_RENDERBUFFER,samples_,GL_RGBA16F,w,h); gl(FramebufferRenderbuffer)(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,rb_col);
    gl(GenRenderbuffers)(1,&rb_dep); gl(BindRenderbuffer)(GL_RENDERBUFFER,rb_dep); gl(RenderbufferStorageMultisample)(GL_RENDERBUFFER,samples_,GL_DEPTH_COMPONENT24,w,h); gl(FramebufferRenderbuffer)(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,rb_dep);
    gl(GenFramebuffers)(1,&fb_res); gl(BindFramebuffer)(GL_FRAMEBUFFER,fb_res);
    tex_res=texture(w,h,GL_RGBA16F,GL_RGBA,GL_HALF_FLOAT,0,GL_LINEAR); gl(TexParameteri)(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    tex_dep=texture(w,h,GL_DEPTH_COMPONENT24,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,0,GL_NEAREST);
    gl(FramebufferTexture2D)(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex_res,0); gl(FramebufferTexture2D)(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,tex_dep,0);
}

/* ---------- reading the game ---------- */
typedef struct {                                          /* what is remembered about one picture */
    u8 map[1024], under[128], state[128], x[128], y[128]; int mesh[128],hop[128];
    u8 inv[8]; int chips,time,level_no,level_view,pic,scene;
    struct { u8 s[48]; u8 y; } line[16]; int lines, done, dead;
} Shot;
static Shot prev_,cur_,next_; static int have; static float since;       /* frames since the last picture */
static u8 kinds[MAX_OBJ]; static float cam_x,cam_z; static int cam_set;
u32 pen_rgb(int i){ u8 g=ram[0x7637+i],b=ram[0x7647+i]; return (b&15)*0x110000u|(g&15)*0x1100u|(b>>4)*0x11u; }     /* the palette of the levels */
void toy_note_level(void){ next_.level_view=1; }
void toy_note_menu(int which){ next_.pic=which; }
static float pic_start; static long tick;
#ifdef TESTING
static float seconds(void){ return tick/60.f; }
#else
static float seconds(void){ return SDL_GetTicks()*.001f; }
#endif
void toy_note_text(const u8 *t,u8 y){
    if (next_.lines>=16) return;
    int n=0; u8 *o=next_.line[next_.lines].s; while (t[n]&&n<47) { o[n]=t[n]; n++; }
    o[n]=0; next_.line[next_.lines++].y=y;
}

/* ---------- effects: loose pixels and short lights ---------- */
typedef struct { float x,y,z,vx,vy,vz,age,life,size,glow,fall; u32 rgb; } Bit;
enum { MAX_BIT=900, MAX_FLASH=12 };
static Bit bits[MAX_BIT]; static int n_bit; static struct { float x,z,age,life,power; } flash_[MAX_FLASH]; static int n_flash;
static int events_,quiet_,map_on; static float map_k,built=-10; static u32 seed_=1; static const char *banner_; static float banner_full;
static float rnd(void){ seed_=seed_*1664525u+1013904223u; return (seed_>>8)/16777216.f; }
int  toy_events(void){ int e=events_; events_=0; return e; }
void toy_quiet(int yes){ quiet_=yes; if (yes) n_bit=n_flash=0; }
void toy_map(int on){ map_on=on; }
void toy_banner(const char *g,float full){ banner_=g; banner_full=full; }
static Bit *new_bit(float x,float y,float z,u32 rgb,float size,float life){
    if (n_bit>=MAX_BIT) return 0; Bit *b=&bits[n_bit++]; memset(b,0,sizeof *b); b->x=x; b->y=y; b->z=z; b->rgb=rgb; b->size=size; b->life=life*(.7f+.6f*rnd()); b->fall=9; return b;
}
static void spray(float x,float z,int n,float out,float up,float size,float life,float glow,const u32 *c,int nc){
    for (int i=0;i<n;i++) { float a=rnd()*6.283f,v=out*(.3f+.7f*rnd()); Bit *b=new_bit(x+cosf(a)*.15f,.15f+.2f*rnd(),z+sinf(a)*.15f,c[(int)(rnd()*nc)%nc],size*(.6f+.7f*rnd()),life); if (!b) return; b->vx=cosf(a)*v; b->vz=sinf(a)*v; b->vy=up*(.5f+.6f*rnd()); b->glow=glow; }
}
static void flash(float x,float z,float power,float life){ if (n_flash<MAX_FLASH) { flash_[n_flash].x=x; flash_[n_flash].z=z; flash_[n_flash].age=0; flash_[n_flash].life=life; flash_[n_flash++].power=power; } }
/* a tile goes to pieces: its own pixels fly off */
static void shatter(int tile,int cell,float out,float up,float glow){
    if (tile>=N_LAYER) return;
    for (int i=0;i<144;i++) { int x=i%12,y=i/12; u8 c=layer[tile][i]; if (!c||x<1||y<1||x>10||y>10||rnd()<.45f) continue;
        Bit *b=new_bit((cell&31)+(x+.5f)/12,.12f+.25f*rnd(),(cell>>5)+(y+.5f)/12,pen_rgb(c),.04f,.55f); if (!b) return; float dx=(x-5.5f)/6,dz=(y-5.5f)/6; b->vx=dx*out*(.6f+.8f*rnd()); b->vz=dz*out*(.6f+.8f*rnd()); b->vy=up*(.5f+.7f*rnd()); b->glow=glow; }
}
static const u32 C_WATER[4]={0x0055FF,0x00AAFF,0x66FFFF,0xFFFFFF},C_BLAST[5]={0xFFDD00,0xDD7700,0xFFDD00,0xAA0000,0x333366},C_EXIT[4]={0x00AAFF,0x66FFFF,0xFFDD00,0xFFFFFF},C_EMBER[3]={0xFFDD00,0xDD7700,0xAA0000},C_ICE[2]={0x66FFFF,0xFFFFFF};
static void splash(float x,float z){ spray(x,z,46,2.2f,4.4f,.045f,.75f,.12f,C_WATER,4); events_|=EV_SPLASH; }
static void blast(float x,float z){ spray(x,z,60,3.4f,5.2f,.055f,.8f,.9f,C_BLAST,5); flash(x,z,5,.55f); events_|=EV_BLAST; }
static u8 ground(const Shot *s,int cell){ u8 v=s->map[cell]; for (int g=0;v&0x80&&g<4;g++) v=s->under[v&127]; return v&0x7F; }
static void notice(void){                                 /* what changed between the last two pictures */
    for (int c=0;c<1024;c++){
        u8 a=ground(&prev_,c),b=ground(&cur_,c); if (a==b) continue; float x=(c&31)+.5f,z=(c>>5)+.5f;
        if (a==T_WATER&&b==T_DIRT) splash(x,z);
        else if (a==T_DIRT&&b==T_FLOOR) shatter(a,c,1.1f,1.6f,0);
        else if (a==T_BOMB) blast(x,z);
        else if (b==T_FLOOR&&((a>=T_DOOR0&&a<=T_DOOR3)||a==T_SOCKET||a==T_FAKE_WALL)) shatter(a,c,2.4f,3,0);
        else if ((a>=T_KEY0&&a<=T_KEY3)||a==T_COMPUTER_CHIP||a==T_EXTRA_CHIP||(a>=T_ICE_SKATES&&a<=T_FLIPPERS)) shatter(a,c,1.3f,3.2f,.35f);
    }
    for (int o=0;o<MAX_OBJ;o++) if (cur_.state[o]&OBJ_DYING && !(prev_.state[o]&OBJ_DYING)) { float x=cur_.x[o]/8.f+.5f,z=cur_.y[o]/8.f+.5f; if ((cur_.state[o]&0x3F)>=(DEAD_SPLASH&0x3F)) splash(x,z); else blast(x,z); }
    if (cur_.done&&!prev_.done) { float x=prev_.x[0]/8.f+.5f,z=prev_.y[0]/8.f+.5f; spray(x,z,90,1.7f,6.5f,.05f,1.3f,.7f,C_EXIT,4); flash(x,z,3,.9f); events_|=EV_DONE; }
    if (cur_.state[0]&&(cur_.x[0]!=prev_.x[0]||cur_.y[0]!=prev_.y[0])&&cur_.under[0]>=T_ICE&&(cur_.under[0]==T_ICE||(cur_.under[0]>=T_ICE_CORNER1&&cur_.under[0]<=T_ICE_CORNER4))&&!cur_.inv[4]) spray(cur_.x[0]/8.f+.5f,cur_.y[0]/8.f+.6f,2,.9f,1.3f,.03f,.4f,.2f,C_ICE,2);
}
static void move_bits(float dt){
    for (int i=0;i<n_bit;){ Bit *b=&bits[i]; b->age+=dt; if (b->age>=b->life) { *b=bits[--n_bit]; continue; }
        b->vy-=b->fall*dt; b->x+=b->vx*dt; b->y+=b->vy*dt; b->z+=b->vz*dt; if (b->y<b->size&&b->fall>0) { b->y=b->size; b->vy*=-.38f; b->vx*=.6f; b->vz*=.6f; } i++; }
    for (int i=0;i<n_flash;) { flash_[i].age+=dt; if (flash_[i].age>=flash_[i].life) flash_[i]=flash_[--n_flash]; else i++; }
}
static float lamps_[8][7]; static int n_lamp;
static void lamp(float x,float y,float z,float r,float cr,float cg,float cb){ if (n_lamp<8) { float v[7]={x,y,z,r,cr,cg,cb}; memcpy(lamps_[n_lamp++],v,sizeof v); } }

void toy_capture(void){
    prev_=cur_; memcpy(next_.map,ram+MAP,1024); memcpy(next_.under,obj_under,128); memcpy(next_.state,obj_state,128); memcpy(next_.x,obj_x,128); memcpy(next_.y,obj_y,128);
    for (int i=0;i<4;i++) next_.inv[i]=keys[i];
    next_.inv[4]=has_skates; next_.inv[5]=has_suction; next_.inv[6]=has_fireboots; next_.inv[7]=has_flippers;
    next_.chips=chips_lo|chips_hi<<8; next_.time=time_lo|time_hi<<8; next_.level_no=level+1; next_.scene=ram[0x52]; next_.done=level_done!=0; next_.dead=!obj_state[0]&&!level_done;
    cur_=next_; memset(&next_,0,sizeof next_); since=0; have=cur_.level_view||cur_.pic;
    if (cur_.pic!=prev_.pic) pic_start=seconds();
    if (!cur_.level_view) return;
    if (!prev_.level_view||prev_.level_no!=cur_.level_no) { prev_=cur_; cam_set=0; n_bit=n_flash=0; if (!quiet_) built=seconds(); }
    static u32 px[N_LAYER*144]; read_layers(); for (int i=0;i<N_LAYER*144;i++) px[i]=pen_rgb(layer[i/144][i%144])|0xFF000000u;
    gl(BindTexture)(GL_TEXTURE_2D,tex_tile); gl(TexSubImage2D)(GL_TEXTURE_2D,0,0,0,12,12*N_LAYER,GL_BGRA,GL_UNSIGNED_BYTE,px);
    for (int o=0;o<MAX_OBJ;o++){
        u8 s=cur_.state[o]; if (s&&!(s&OBJ_DYING)) kinds[o]=s>>2&31;
        read_object(o,&cur_.mesh[o],&cur_.hop[o]);
        if (!prev_.state[o]||abs(cur_.x[o]-prev_.x[o])>8||abs(cur_.y[o]-prev_.y[o])>8) { prev_.x[o]=cur_.x[o]; prev_.y[o]=cur_.y[o]; }
    }
    if (!quiet_&&cur_.time<=prev_.time&&cur_.chips<=prev_.chips) notice();          /* not after a restart */
}

/* ---------- overlay ---------- */
typedef struct { float p[4],c[4],e[4]; } FV; static FV fv[6*9000]; static int nf, runs_start[64], runs_kind[64], n_runs; static float scr_w,scr_h;
static void run(int kind){ if (n_runs&&runs_kind[n_runs-1]==kind) return; if (n_runs<64) { runs_kind[n_runs]=kind; runs_start[n_runs++]=nf; } }
static void quad(float x,float y,float w,float h,float u0,float v0,float u1,float v1,const float *c,float ex,float ey,float ez,float ew){
    if (nf+6>(int)(sizeof fv/sizeof *fv)) return;
    float q[6][4]={{x,y,u0,v0},{x+w,y,u1,v0},{x,y+h,u0,v1},{x+w,y,u1,v0},{x+w,y+h,u1,v1},{x,y+h,u0,v1}};
    for (int i=0;i<6;i++,nf++) { memcpy(fv[nf].p,q[i],16); memcpy(fv[nf].c,c,16); float e[4]={ex,ey,ez,ew}; memcpy(fv[nf].e,e,16); }
}
static void panel(float x,float y,float w,float h,float r,const float *c){ run(0); quad(x-1,y-1,w+2,h+2,-w/2-1,-h/2-1,w/2+1,h/2+1,c,w/2,h/2,r,0); }
static void soft_shadow(float x,float y,float w,float h,float r,float blur,float dark){   /* what floats over the board darkens it */
    const float c[4]={0,0,.05f,dark}; run(0); quad(x-blur,y-blur,w+2*blur,h+2*blur,-w/2-blur,-h/2-blur,w/2+blur,h/2+blur,c,w/2,h/2,r,-blur); }
static int glyph(unsigned c){ for (int i=0;i<(int)(sizeof font_glyph/sizeof *font_glyph);i++) if (font_glyph[i].code==c) return i; return 0; }
static unsigned utf8(const char **s){ unsigned c=(unsigned char)*(*s)++; if (c>=0xE0) { c=(c&15)<<12|((*s)[0]&63)<<6|((*s)[1]&63); *s+=2; } else if (c>=0xC0) c=(c&31)<<6|(*(*s)++&63); return c; }
static float text_width(const char *s,float px){ float w=0; while (*s) w+=font_glyph[glyph(utf8(&s))].adv; return w*px/FONT_PX; }
static void text(float x,float y,const char *s,float px,const float *c,const float *edge){
    float k=px/FONT_PX; run(1);
    for (int pass=edge?0:1;pass<2;pass++){ float cx=x; const char *p=s;
        while (*p) { unsigned ch=utf8(&p); int g=glyph(ch); if (ch==32) { cx+=font_glyph[g].adv*k; continue; } float w=font_glyph[g].w-2,X=font_glyph[g].x+1,Y=font_glyph[g].y+1,H=FONT_LINE-2;
            quad(cx-(FONT_PAD-1)*k,y-(FONT_PAD-1)*k+(pass?0:.05f*px),w*k,H*k,X/FONT_W,Y/FONT_H,(X+w)/FONT_W,(Y+H)/FONT_H,pass?c:edge,k,pass?0:4.2f*k,0,1); cx+=font_glyph[g].adv*k; } }
}
static void flush(void){
    gl(UseProgram)(prog_flat); gl(Uniform2f)(U(prog_flat,"screen"),scr_w,scr_h); gl(Uniform1i)(U(prog_flat,"tex"),0); gl(ActiveTexture)(GL_TEXTURE0);
    gl(Disable)(GL_DEPTH_TEST); gl(Disable)(GL_CULL_FACE); gl(Enable)(GL_BLEND); gl(BlendFunc)(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl(BindVertexArray)(vao_flat); gl(BindBuffer)(GL_ARRAY_BUFFER,vbo_flat); gl(BufferData)(GL_ARRAY_BUFFER,nf*sizeof(FV),fv,GL_STREAM_DRAW);
    for (int i=0;i<n_runs;i++) { int e=i+1<n_runs?runs_start[i+1]:nf; gl(BindTexture)(GL_TEXTURE_2D,runs_kind[i]==2?tex_pic:runs_kind[i]==3?tex_tile:tex_font); gl(DrawArrays)(GL_TRIANGLES,runs_start[i],e-runs_start[i]); }
    gl(Disable)(GL_BLEND); nf=n_runs=0;
}
void ui_panel(float x,float y,float w,float h,float r,const float *c){ panel(x,y,w,h,r,c); }
void ui_text(float x,float y,const char *s,float px,const float *c,const float *e){ text(x,y,s,px,c,e); }
float ui_width(const char *s,float px){ return text_width(s,px); }
static const float C_WHITE[4]={1,1,1,1},C_EDGE[4]={.10f,.11f,.20f,.95f},C_YELLOW[4]={1,.80f,.16f,1};
/* the game's own 8x7 letters */
static void col(float *c,u32 h){ c[0]=(h>>16&255)/255.f; c[1]=(h>>8&255)/255.f; c[2]=(h&255)/255.f; c[3]=1; }
static void bar(float x,float y,float w,float h,float r,u32 rgb){ float c[4]; col(c,rgb); panel(x,y,w,h,r,c); }
static void letters_of(float x,float y,const u8 *s,float px,u32 rgb){
    for (int p=0;p<2;p++) { float cx=x,o=p?0:px*.8f,c[4]; col(c,p?rgb:0x000019); for (const u8 *q=s;*q;q++,cx+=8*px){
        u8 b[7]; if (*q==1) continue; int m=letter_parts(*q,b);
        if (m==2) { panel(cx+3*px+o,y+7*px+o,2*px,px,0,c); panel(cx+2*px+o,y+8*px+o,2*px,px,0,c); }
        else if (m>2) for (int i=0;i<8;i++) if (m>>(7-i)&1) panel(cx+i*px+o,y-1.9f*px+o,px+.35f,1.3f*px,0,c);
       
        for (int j=0;j<7;j++) for (int i=0;i<8;){ if (!(b[j]>>(7-i)&1)) { i++; continue; } int n=1; while (i+n<8&&(b[j]>>(7-i-n)&1)) n++; panel(cx+i*px+o,y+j*px+o,n*px+.35f,px+.35f,0,c); i+=n; } } }
}
static int letters(float x,float y,const char *s,float px,u32 rgb){ u8 c[64]; int n=text_codes(s,c,60); if (px>0) letters_of(x,y,c,px,rgb); return n; }
/* field of view: near, normal, far */
static const float field_rows[3]={10.5f,12.2f,15}, field_cols[3]={11.6f,14,17.5f}, side_part[3]={.50f,.46f,.44f};
/* the part of the picture that the side panel needs, with the gap around it; the board goes on behind it */
static float side_width(void){ return fminf(scr_h*side_part[opt.zoom],scr_w*.31f); }
static void side_panel(void){                             /* the same frame as in the original, floating over the board */
    float gap=scr_h*.026f, W=side_width()-1.5f*gap, X=scr_w-W-gap, Y=gap, H=scr_h-2*gap, u=H/102, v_=fminf(u,W/45); char b[16];
    soft_shadow(X-.2f*gap,Y+.5f*gap,W+.4f*gap,H,3*v_,1.5f*gap,.62f);
    bar(X,Y,W,H,3*v_,0x333366); bar(X+.5f*v_,Y+.5f*v_,W-1*v_,H-1*v_,2.6f*v_,0xCCCCFF); bar(X+1.7f*v_,Y+1.7f*v_,W-2.9f*v_,H-2.9f*v_,1.8f*v_,0x9999CC);
    bar(X+4.4f*v_,Y+5.4f*u,W-8.8f*v_,66*u,1*v_,0x333366); bar(X+5.4f*v_,Y+6.4f*u,W-10.8f*v_,64*u,.8f*v_,0x000033);
    int wide=5; for (int k=0;k<4;k++) { int n=letters(0,0,caption(k),0,0); if (n>wide) wide=n; }
    float px=fminf(.98f*u,(W-13.5f*v_)/40), cx=X+W/2, y=Y+9.2f*u+(.98f*u-px)*3.5f; int v[3]={cur_.level_no,cur_.time,cur_.chips};
    for (int i=0,k=0;k<4;k++){ float q=px*5/wide; int n=letters(0,0,caption(k),0,0); if (wide>5) q=fminf(px,(W-13.5f*v_)/(8*wide)); letters(cx-(n*4-.5f)*q,y+(px-q)*3.5f,caption(k),q,0x00AAFF); y+=8.7f*u; if (k==2) continue;
        if (i==1&&!v[1]) snprintf(b,sizeof b,"---"); else snprintf(b,sizeof b,"%03d",v[i]); letters(cx-12*px,y,b,px,i==1&&v[1]&&v[1]<=15?0xFF3322:0x00AA00); i++; y+=8.7f*u; }
    bar(X+4.4f*v_,Y+72.8f*u,W-8.8f*v_,25.6f*u,1*v_,0x000033); bar(X+5.4f*v_,Y+73.8f*u,W-10.8f*v_,23.6f*u,.7f*v_,0x666699);
    float cw=(W-12.4f*v_)/4, s=fminf(cw*.94f,11*u); static const u8 tile[8]={T_KEY0,T_KEY1,T_KEY2,T_KEY3,T_ICE_SKATES,T_SUCTION_BOOTS,T_FIRE_BOOTS,T_FLIPPERS};
    for (int i=0;i<8;i++) if (cur_.inv[i]) { float x=X+6.2f*v_+(i&3)*cw+(cw-s)/2, yy=Y+74.2f*u+(i>>2)*11.6f*u+(11.6f*u-s)/2, t=tile[i]; run(3); quad(x,yy,s,s,0,t/N_LAYER,1,(t+1)/N_LAYER,C_WHITE,0,0,0,2);
        if (i<3&&cur_.inv[i]>1) { snprintf(b,sizeof b,"%d",cur_.inv[i]); float q=s/20; letters(x+s-8.4f*q,yy+s-8.4f*q,b,q,0xFFFFFF); } }
}
static void messages(void){                                /* they keep their height on the screen; lines that belong together share a card */
    float W=scr_w-side_width(), u=scr_h/102;
    for (int i=0;i<cur_.lines;){
        int e=i+1; while (e<cur_.lines&&cur_.line[e].y+12==cur_.line[e-1].y) e++;
        int longest=1,n=0; static const u8 code[5]={0x0E,0x1A,0x0F,0x10,0x2E}; const u8 *l[16]; for (int k=i;k<e;k++) { if (!memcmp(cur_.line[k].s,code,5)) continue; l[n++]=cur_.line[k].s; int c=strlen((char*)cur_.line[k].s); if (c>longest) longest=c; }
        float px=fminf(fminf(.62f*u,W*.88f/(longest*8)),42*u/(n*11+6)), step=11*px, w=longest*8*px+9*px, h=n*step+6*px, y=scr_h*(.17f+.66f*(0xAA-cur_.line[i].y)/96.f);
        if (y+h>scr_h-3*u) y=scr_h-2*u-h;
        if (n>1&&cur_.line[i].y==0xAA) y=cur_.state[0]&&cur_.y[0]/8.f>cam_z+1?3*u:scr_h-3*u-h;      /* hints keep clear of Chip */
        if (n) { bar((W-w)/2-px*1.6f,y-px*1.6f,w+px*3.2f,h+px*3.2f,px*2,0xCCCCFF); bar((W-w)/2-px*.8f,y-px*.8f,w+px*2.4f,h+px*2.4f,px*1.5f,0x9999CC); bar((W-w)/2,y,w,h,px,0x333366); }
        for (int k=0;k<n;k++) letters_of((W-strlen((char*)l[k])*8*px)/2,y+4*px+k*step,l[k],px,0xFFDD00);
        i=e;
    }
}

static float clampf(float v,float a,float b);
static void centered(float cx,float y,const char *s,float px,const float *c,const float *e){ text(cx-text_width(s,px)/2,y,s,px,c,e); }
static int has_pad; void toy_gamepad(int yes){ has_pad=yes; }
/* a note over the picture, with a bar if there is something to measure */
static void note(float W,float y,const char *s,float full){
    float u=fminf(scr_h/100,scr_w/140), px=3.8f*u; while (text_width(s,px)>W*.86f) px*=.95f;
    float w=text_width(s,px)+8*u, h=px*1.42f+3*u+(full>=0?2.6f*u:0), x=(W-w)/2;
    bar(x-1.2f*u,y-1.2f*u,w+2.4f*u,h+2.4f*u,1.6f*u,0xCCCCFF); bar(x-.6f*u,y-.6f*u,w+1.8f*u,h+1.8f*u,1.2f*u,0x9999CC); bar(x,y,w,h,.8f*u,0x000033);
    centered(W/2,y+1.4f*u,s,px,C_WHITE,0);
    if (full>=0) { bar(x+3*u,y+h-2.6f*u,w-6*u,1.3f*u,.4f*u,0x333366); bar(x+3*u,y+h-2.6f*u,(w-6*u)*(full>1?1:full),1.3f*u,.4f*u,0xFFDD00); }
}
static void notes(int classic){
    float W=classic?scr_w:scr_w-side_width(), u=fminf(scr_h/100,scr_w/140);
    if (map_on) { note(W,scr_h-10*u,tr("Karte schließen: beliebige Taste"),-1); return; }
    if (banner_) note(W,4*u,tr(banner_),banner_full);
    else if (cur_.level_view&&cur_.dead) { char b[96]; snprintf(b,sizeof b,tr("%s halten: zurückspulen"),action_name(ACT_REWIND,has_pad)); note(W,scr_h-10*u,b,-1); }
}
static void menu_overlay(float t){
    float u=fminf(scr_h/100,scr_w/140); char help[128]=""; const char *ok=action_name(ACT_A,has_pad), *dir=tr(has_pad?"Steuerkreuz":"Pfeile");
    if (cur_.pic==PIC_TITLE&&t-1.6f*floorf(t/1.6f)<1.15f) snprintf(help,sizeof help,tr("%s: Start     %s: Einstellungen"),ok,has_pad?"Back":"Esc");
    if (cur_.pic==PIC_STORY) snprintf(help,sizeof help,tr("%s: weiter"),ok);
    if (cur_.pic==PIC_PASSWORD) snprintf(help,sizeof help,tr("%s: Buchstaben     %s: Start"),dir,ok);
    if (cur_.pic==PIC_SKIP) snprintf(help,sizeof help,tr("%s: wählen     %s: bestätigen"),dir,ok);
    centered(scr_w/2,scr_h-6.3f*u,help,3.4f*u,C_WHITE,C_EDGE);
}

/* ---------- drawing ---------- */
static char shot_file[512]; static GLuint out_fb;
/* parts of the same mesh are drawn together */
static struct { int mesh,first,n; } group[MAX_PART]; static int n_group;
static int by_mesh(const void *a,const void *b){ return ((const Part*)a)->mesh-((const Part*)b)->mesh; }
static void send(void){
    static Inst raw[MAX_PART]; qsort(parts,n_part,sizeof *parts,by_mesh); n_group=0;
    for (int i=0;i<n_part;i++) { raw[i]=parts[i].i; if (!n_group||group[n_group-1].mesh!=parts[i].mesh) { group[n_group].mesh=parts[i].mesh; group[n_group].first=i; group[n_group++].n=0; } group[n_group-1].n++; }
    gl(BindBuffer)(GL_ARRAY_BUFFER,vbo_part); gl(BufferData)(GL_ARRAY_BUFFER,n_part*sizeof(Inst),raw,GL_STREAM_DRAW);
}
static void draw_all(void){
    for (int g=0;g<n_group;g++){
        int m=group[g].mesh; gl(BindVertexArray)(m<0?vao_box:baked[m].vao); gl(BindBuffer)(GL_ARRAY_BUFFER,vbo_part);
        for (int i=0;i<6;i++) gl(VertexAttribPointer)(2+i,4,GL_FLOAT,0,sizeof(Inst),(void*)(size_t)(group[g].first*sizeof(Inst)+i*16));
        gl(DrawElementsInstanced)(GL_TRIANGLES,m<0?n_box:baked[m].n,m<0?GL_UNSIGNED_SHORT:GL_UNSIGNED_INT,0,group[g].n);
    }
}
typedef struct { float eye[3],at[3],fov,shift,right; } Camera;      /* right: the middle of what is lit, seen from `at` */
static float clampf(float v,float a,float b){ return v<a?a:v>b?b:v; }
static void render(const Camera *c,float R);
static void place(int o,float k,float *x,float *z){ if (kinds[o]==WALKER||kinds[o]==BLOB) k=1;      /* their feet stand still between steps */
    *x=(prev_.x[o]+(cur_.x[o]-prev_.x[o])*k)/8+.5f; *z=(prev_.y[o]+(cur_.y[o]-prev_.y[o])*k)/8+.5f; }
/* a new level is put together cell by cell, starting around Chip: height above its place, or -1 = not there yet */
static float drop(float x,float z,float age,float late){
    if (age>2.4f||age<0) return 0;
    float dx=x-cam_x,dz=z-cam_z; int n=(int)x*7919+(int)z*104729; float wait=.05f*sqrtf(dx*dx+dz*dz)+.22f*((n&63)/63.f)+late, e=(age-wait)/.38f;
    return e<=0?-1:e>=1?0:3.2f*(1-e)*(1-e);
}
static float mix(float a,float b,float k){ return a+(b-a)*k; }
static void scene(float now){
    float k=clampf(since/3,0,1), asp=(float)W_/H_, pw=side_width()/scr_h; static u8 blocked[1024]; memset(blocked,0,sizeof blocked);
    static const float tilts[3]={.84f,1.02f,1.22f}; float el=tilts[opt.tilt], rows=fmaxf(field_rows[opt.zoom],field_cols[opt.zoom]/(.93f*(asp-pw))), half=.93f*rows*(asp-pw)/2, deep=.465f*rows/sinf(el), dist;
    map_k+=((map_on?1:0)-map_k)*.13f; if (map_k<.002f) map_k=0; if (map_k>.998f) map_k=1;       /* the camera rises to show the whole level */
    static float mx=16,mz=16,mw=32,mh=32;                  /* the part of the board that is used */
    if (map_on&&map_k<.2f) {
        int a=32,b=-1,c=32,d=-1; for (int i=0;i<1024;i++) if (cur_.map[i]!=T_FLOOR) { int x=i&31,z=i>>5; if (x<a) a=x; if (x>b) b=x; if (z<c) c=z; if (z>d) d=z; }
        if (b>=0) { mx=(a+b+1)/2.f; mz=(c+d+1)/2.f+.9f; mw=fmaxf(b-a+1,12); mh=fmaxf(d-c+1,12)+2.2f; }
    }
    if (map_k>0) { rows=mix(rows,fmaxf((mh+2.4f)*sinf(1.32f)/.93f,(mw+2.4f)/(.93f*(asp-pw))),map_k); el=mix(el,1.32f,map_k); }
    dist=rows*.465f/tanf(.19f);
    if (cur_.state[0]||!cam_set) { float x=cam_x,z=cam_z; if (cur_.state[0]) place(0,k,&x,&z);
        x=half>16.4f?16:clampf(x,half-.7f,32.7f-half); z=deep>16.4f?16:clampf(z,deep-.7f,32.7f-deep);
        if (!cam_set) { cam_x=x; cam_z=z; cam_set=1; } cam_x+=(x-cam_x)*.25f; cam_z+=(z-cam_z)*.25f; }
    if (map_k>0) { half=.93f*rows*(asp-pw)/2; deep=.465f*rows/sinf(el); }
    float vx=mix(cam_x,mx,map_k),vz=mix(cam_z,mz,map_k);
    Camera c={{vx,sinf(el)*dist,vz+cosf(el)*dist},{vx,0,vz},.38f,-pw/asp,0};
    float wide=half*(asp+pw)/(asp-pw); c.right=(wide-half)/2*(1-map_k);      /* the board goes on behind the side panel */
    float dt=menu_is_open()||map_on?0:1/60.f, age=now-built; move_bits(dt); n_lamp=0;
    parts_clear(); add_board();
    for (int o=0;o<MAX_OBJ;o++) if (cur_.state[o]) { int cell=(cur_.y[o]>>3)*32+(cur_.x[o]>>3); if (cell<1024) blocked[cell]=1; }
    int x0=(int)(vx-half*1.25f-1.5f),x1=(int)(vx+wide*1.25f+1.5f),z0=(int)(vz-deep*1.25f-2),z1=(int)(vz+deep+2);
    for (int z=z0<0?0:z0;z<=z1&&z<32;z++) for (int x=x0<0?0:x0;x<=x1&&x<32;x++){
        int cell=z*32+x, from=n_part, tile=ground(&cur_,cell); float up=drop(x+.5f,z+.5f,age,0); if (up<0) continue;
        add_tile(cell,tile,blocked[cell]); if (up>0) lift_parts(from,up);
        if (tile==T_FIRE&&dt>0&&n_bit<MAX_BIT*2/3&&rnd()<.03f) { Bit *b=new_bit(x+.2f+.6f*rnd(),.35f,z+.2f+.6f*rnd(),C_EMBER[(int)(rnd()*3)%3],.026f,.9f); if (b) { b->fall=-.6f; b->vy=.7f+.5f*rnd(); b->vx=.5f*(rnd()-.5f); b->vz=.4f*(rnd()-.5f); b->glow=1.4f; } }
    }
    for (int i=0;i<n_flash;i++) { float q=1-flash_[i].age/flash_[i].life; lamp(flash_[i].x,.9f,flash_[i].z,5.5f,flash_[i].power*q,flash_[i].power*q*.62f,flash_[i].power*q*.22f); }
    for (int o=0;o<MAX_OBJ;o++) if (cur_.state[o]) { float x,z; place(o,k,&x,&z); if (x<x0-1||x>x1+2||z<z0-1||z>z1+2) continue;
        float up=drop(x,z,age,.12f); if (up<0) continue; int from=n_part;
        int kind=kinds[o]; float f=(x-.5f)+(z-.5f), hop=cur_.hop[o]?sinf(3.14159f*(f-floorf(f))):0; add_object(kind?kind:CHIP,cur_.state[o]&OBJ_DYING,cur_.mesh[o],x,z,hop); if (up>0) lift_parts(from,up);
        if (kind==FIREBALL&&!(cur_.state[o]&OBJ_DYING)&&x-vx>-half&&x-vx<wide&&fabsf(z-vz)<deep) { float q=.9f+.15f*sinf(now*23+o); lamp(x,.7f,z,3,1.5f*q,.75f*q,.2f*q); if (dt>0&&rnd()<.15f) { Bit *b=new_bit(x,.3f,z,C_EMBER[(int)(rnd()*3)%3],.03f,.5f); if (b) { b->fall=0; b->vy=.5f*rnd(); b->glow=1.2f; } } } }
    for (int i=0;i<n_bit;i++) { const Bit *b=&bits[i]; float q=b->life-b->age; add_bit(b->x,b->y,b->z,b->size*(q<.25f?q*4:1),b->rgb,b->glow); }
    if (map_k>.05f&&cur_.state[0]) {                      /* an arrow over Chip */
        float x,z,q=.105f*map_k*fmaxf(1,rows/20),b=.8f+.35f*fabsf(sinf(now*4)); place(0,k,&x,&z); for (int p=0;p<2;p++) for (int i=0;i<8;i++) { int w=i<4?i:1; for (int j=-w-p;j<=w+p;j++) add_bit(x+j*2*q,1.2f-.2f*p,z-b-i*2*q-(p?0:0),q*(p?1.6f:1),p?0x000033:0xFFDD00,p?0:.8f); } }
    render(&c,fmaxf(9.5f,(half+c.right)*1.2f+2));
}
/* Title, story, code and ending: the original picture as a relief of 160 x 102 pixels */
static float height_of(u32 c,int pic,int night){
    int r=c>>16&255,g=c>>8&255,b=c&255,mx=r>g?r:g,mn=r<g?r:g; if (b>mx) mx=b; if (b<mn) mn=b; float px=1/12.f, l=(r*.3f+g*.59f+b*.11f)/255;
    if (pic==PIC_STORY||pic==PIC_SKIP||pic==PIC_PASSWORD) return c==0x666699?.01f:c==0x000033?1.2f*px:4*px;
    int board=g>r&&g<150&&b<60&&g>b+40&&r<g*1.02f, track=r>=g*.75f&&b<40&&g>60&&g<190&&r<190;      /* circuit board and its wires */
    if (pic==PIC_TITLE) { if (track) return .7f*px; if (board) return .01f; if (c==0x000033) return 3*px; if (c==0x333366) return 4.2f*px; if (mx-mn<30&&mn>100) return 2.6f*px; return 5*px; }
    if (night) { if (c==0x000033) return 5*px; if (b>180) return .5f*px; if (track) return 7.5f*px; if (board) return 6.5f*px; return 1.5f*px; }
    if (track) return .7f*px; if (board) return .01f; if (c==0x666699||c==0x9999CC||c==0x0077FF) return 5.5f*px;
    return (3.2f+2.2f*l)*px;
}
static void relief(const u32 *pic,float t){
    static u32 last[160*102],rgb[160*102]; static float hi[160*102]; static int m=-1,kind,known;
    if (!known||kind!=cur_.pic||memcmp(last,pic,sizeof last)){
        memcpy(last,pic,sizeof last); known=1; kind=cur_.pic; int night=cur_.scene>=7;
        for (int i=0;i<160*102;i++) { u32 c=pic[i]&0xFFFFFF; rgb[i]=c|0x01000000; hi[i]=height_of(c,kind,night); }
        m=bake(LYING,160,102,-74,-45,rgb,0,hi,m);
    }
    float a=t-pic_start, in=1-clampf(a/1.4f,0,1); in*=in*in; float el=1.27f-.42f*in+.035f*sinf(t*.31f), yaw=.055f*sinf(t*.43f)+.25f*in;
    float asp=(float)W_/H_, dist=fmaxf(9.9f,14.6f/asp)*.5f/tanf(.17f)*(1+.25f*in);
    Camera c={{sinf(yaw)*cosf(el)*dist,sinf(el)*dist,.28f+cosf(yaw)*cosf(el)*dist},{0,0,.28f},.34f,0,0};
    parts_clear(); add_relief(m,160/12.f,102/12.f); render(&c,9.5f);
}
static void render(const Camera *c,float R){
    const float up[3]={0,1,0}, *e=c->eye, near_=6, far_=120; M4 pr=persp(c->fov,(float)W_/H_,near_,far_); pr.m[8]=-c->shift; M4 view=mmul(pr,look(e,c->at,up));
    float sun[3]={-.42f,.80f,.36f}; norm(sun); const float sp[3]={floorf((c->at[0]+c->right)*4)/4,0,floorf(c->at[2]*4)/4}, T=map_k>0&&cur_.level_view?17.5f:13; float se[3]={sp[0]+sun[0]*30,sun[1]*30,sp[2]+sun[2]*30}, deep=fmaxf(9,R*.85f);
    M4 light=mmul(ortho(-R,R,-deep,deep,10,50),look(se,sp,up));
    const float te[3]={sp[0],4,sp[2]},tc[3]={sp[0],0,sp[2]},tu[3]={0,0,-1}; M4 top=mmul(ortho(-T,T,-T,T,0,8),look(te,tc,tu));
#ifdef TESTING
    if (!shot_file[0]&&!out_fb) return;
#endif
    send();
    gl(Enable)(GL_DEPTH_TEST); gl(Enable)(GL_CULL_FACE); gl(CullFace)(GL_BACK);
    gl(UseProgram)(prog_depth);
    gl(BindFramebuffer)(GL_FRAMEBUFFER,fb_shadow); gl(Viewport)(0,0,SHADOW,SHADOW); gl(Clear)(GL_DEPTH_BUFFER_BIT); gl(Enable)(GL_POLYGON_OFFSET_FILL); gl(PolygonOffset)(1.5f,2); gl(UniformMatrix4fv)(U(prog_depth,"view"),1,0,light.m); draw_all(); gl(Disable)(GL_POLYGON_OFFSET_FILL);
    gl(BindFramebuffer)(GL_FRAMEBUFFER,fb_top); gl(Viewport)(0,0,TOP,TOP); gl(Clear)(GL_DEPTH_BUFFER_BIT); gl(UniformMatrix4fv)(U(prog_depth,"view"),1,0,top.m); draw_all();
    gl(BindFramebuffer)(GL_FRAMEBUFFER,fb_ms); gl(Viewport)(0,0,RW,RH); gl(ClearColor)(.02f,.02f,.07f,1); gl(Clear)(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    gl(UseProgram)(prog_solid); gl(UniformMatrix4fv)(U(prog_solid,"view"),1,0,view.m); gl(UniformMatrix4fv)(U(prog_solid,"light"),1,0,light.m); gl(UniformMatrix4fv)(U(prog_solid,"top"),1,0,top.m);
    gl(Uniform3f)(U(prog_solid,"eye"),e[0],e[1],e[2]); gl(Uniform3f)(U(prog_solid,"sun"),sun[0],sun[1],sun[2]);
    gl(ActiveTexture)(GL_TEXTURE0); gl(BindTexture)(GL_TEXTURE_2D,tex_shadow); gl(Uniform1i)(U(prog_solid,"shadow"),0); gl(ActiveTexture)(GL_TEXTURE1); gl(BindTexture)(GL_TEXTURE_2D,tex_top); gl(Uniform1i)(U(prog_solid,"height"),1); gl(ActiveTexture)(GL_TEXTURE2); gl(BindTexture)(GL_TEXTURE_2D,tex_tile); gl(Uniform1i)(U(prog_solid,"tiles"),2);
    gl(Uniform1f)(U(prog_solid,"span"),2*T); gl(Uniform1i)(U(prog_solid,"lamps"),cur_.level_view?n_lamp:0);
    for (int i=0;i<n_lamp;i++) { char n[24]; const float *l=lamps_[i]; snprintf(n,sizeof n,"lamp[%d]",i); gl(Uniform4f)(U(prog_solid,n),l[0],l[1],l[2],l[3]); snprintf(n,sizeof n,"lampc[%d]",i); gl(Uniform3f)(U(prog_solid,n),l[4],l[5],l[6]); }
    draw_all();
    gl(BindFramebuffer)(GL_READ_FRAMEBUFFER,fb_ms); gl(BindFramebuffer)(GL_DRAW_FRAMEBUFFER,fb_res); gl(BlitFramebuffer)(0,0,RW,RH,0,0,RW,RH,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    gl(BindFramebuffer)(GL_FRAMEBUFFER,out_fb); gl(Viewport)(0,0,W_,H_); gl(Clear)(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT); gl(Disable)(GL_DEPTH_TEST); gl(Disable)(GL_CULL_FACE);
    gl(UseProgram)(prog_post); gl(ActiveTexture)(GL_TEXTURE0); gl(BindTexture)(GL_TEXTURE_2D,tex_res); gl(GenerateMipmap)(GL_TEXTURE_2D);
    gl(Uniform1i)(U(prog_post,"img"),0);
    gl(BindVertexArray)(vao_none); gl(DrawArrays)(GL_TRIANGLES,0,3);
}
int toy_screenshot(const char *f){ snprintf(shot_file,sizeof shot_file,"%s",f); return 1; }
static void finish(void){
    if (shot_file[0]) { u8 *p=malloc(W_*H_*3); gl(PixelStorei)(GL_PACK_ALIGNMENT,1); gl(ReadPixels)(0,0,W_,H_,GL_RGB,GL_UNSIGNED_BYTE,p); FILE *f=fopen(shot_file,"wb"); if (f) { fprintf(f,"P6 %d %d 255\n",W_,H_); for (int y=H_-1;y>=0;y--) fwrite(p+y*W_*3,1,W_*3,f); fclose(f); } free(p); shot_file[0]=0; }
    SDL_GL_SwapWindow(win);
}
void toy_present(const u32 *pic,int classic){
    int w,h; SDL_GL_GetDrawableSize(win,&w,&h); if (w<16||h<16) return;
    int menu=menu_is_open(); resize(w,h); scr_w=w; scr_h=h; float t=seconds(); tick++; if (!menu&&!map_on) since++;
    if (have&&!classic) {
        if (cur_.level_view) scene(t); else relief(pic,t);
#ifdef TESTING
        if (!shot_file[0]) return;
#endif
        if (cur_.level_view) { side_panel(); if (!menu) { if (map_k<.5f) messages(); notes(0); } } else if (!menu) menu_overlay(t);
        flush();
    } else {
        gl(BindFramebuffer)(GL_FRAMEBUFFER,0); gl(Viewport)(0,0,w,h); gl(ClearColor)(0,0,0,1); gl(Clear)(GL_COLOR_BUFFER_BIT);
        gl(ActiveTexture)(GL_TEXTURE0); gl(BindTexture)(GL_TEXTURE_2D,tex_pic); gl(TexSubImage2D)(GL_TEXTURE_2D,0,0,0,160,102,GL_BGRA,GL_UNSIGNED_BYTE,pic);
        float s=fminf(w/160.f,h/102.f); run(2); quad((w-160*s)/2,(h-102*s)/2,160*s,102*s,0,0,1,1,C_WHITE,0,0,0,2); if (!menu&&have) notes(1); flush();
    }
    if (!menu) banner_=0;
    if (menu) { menu_draw(w,h,t); flush(); }
    finish();
}
int toy_active(int classic){ return have&&!classic; }
void toy_speed(float s){                                 /* below 52 frames per second for a while: one step down */
    static float sum; static int n; if (!have||s>.25f||opt.quality) return;
    sum+=s; if (++n<90) return;
    if (sum/n>1/52.f && quality<3) quality++;
    sum=n=0;
}
void toy_message(const char *a,const char *b){
    int w,h; SDL_GL_GetDrawableSize(win,&w,&h); if (w<16||h<16) return; resize(w,h); scr_w=w; scr_h=h; float u=fminf(scr_h/100,scr_w/140);
    gl(BindFramebuffer)(GL_FRAMEBUFFER,0); gl(Viewport)(0,0,w,h); gl(ClearColor)(.40f,.40f,.60f,1); gl(Clear)(GL_COLOR_BUFFER_BIT);
    text((w-text_width(a,8*u))/2,h/2-10*u,a,8*u,C_YELLOW,C_EDGE); text((w-text_width(b,4.2f*u))/2,h/2+4*u,b,4.2f*u,C_WHITE,0); flush(); finish();
}

/* ---------- pictures for the Steam library ---------- */
static void art_board(int wide,int deep,int tall){       /* floor with pieces of the game around the middle */
    static const u8 edge[24]={T_WALL,T_WALL,T_WATER,T_WATER,T_COMPUTER_CHIP,T_WALL,T_FIRE,T_DOOR0,T_ICE,T_KEY1,T_WALL,T_DOOR2,T_FLOOR,T_FIRE,T_KEY2,T_WALL,T_WATER,T_COMPUTER_CHIP,T_DOOR1,T_WALL,T_FORCE_E,T_KEY0,T_WALL,T_DOOR3};
    for (int z=16-deep;z<16+deep;z++) for (int x=16-wide;x<16+wide;x++){
        if (x<0||z<0||x>31||z>31) continue;
        int n=(x*7+z*13+(x*z)%5)%24, side=tall?(x<16-4||x>=16+4)&&z>16-1:0, far=tall?z>=16+5||z<16-8:(z<16-3||z>=16+3); add_tile(z*32+x,far||side?edge[n]:T_FLOOR,0); }
}
static int art(const char *dir,const char *name,int w,int h,int kind){
    GLuint t; resize(w,h); scr_w=w; scr_h=h; float asp=(float)w/h;
    if (!out_fb) gl(GenFramebuffers)(1,&out_fb);
    t=texture(w,h,GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE,0,GL_LINEAR); gl(BindFramebuffer)(GL_FRAMEBUFFER,out_fb); gl(FramebufferTexture2D)(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t,0);
    static int a=-2,b,chip; if (a==-2) { a=lettering("CHIP'S",0xFFDD00); b=lettering("CHALLENGE",0xFFDD00); chip=figure(CHIP,DIR_S); }
    if (kind==3) {                                        /* only the lettering, transparent */
        gl(Viewport)(0,0,w,h); gl(ClearColor)(0,0,0,0); gl(Clear)(GL_COLOR_BUFFER_BIT); float p=w/76.f; letters((w-48*p*1.4f)/2,p,"CHIP'S",p*1.4f,0xFFDD00); letters((w-72*p)/2,p*14,"CHALLENGE",p,0xFFDD00); flush();
    } else {
        parts_clear(); n_lamp=0; cur_.level_view=0; float el=kind==0?1.08f:1.0f, rows=kind==0?15.5f:kind==1?8.6f:kind==2?9.5f:4.9f, dist=rows*.465f/tanf(.19f), cx=16, cz=16;
        art_board(kind==0?7:16,kind==0?11:8,kind==0);
        if (kind==0) { add_mesh(a,16,.02f,9.6f,2.1f,0); add_mesh(b,16,.02f,12.0f,1.42f,0); add_mesh(chip,16,0,18.6f,5.2f,.62f); add_mesh(figure(BUG,DIR_E),13.7f,.05f,19.8f,1.6f,0); add_mesh(figure(TEETH,DIR_S),18.6f,0,20.2f,1.7f,.62f); add_mesh(figure(GLIDER,DIR_W),18.4f,.05f,14.4f,1.5f,0); add_mesh(figure(BALL,0),13.6f,.05f,14.6f,1.4f,0); }
        if (kind==1) { add_mesh(a,14.4f,.02f,14.6f,2.0f,0); add_mesh(b,14.4f,.02f,17.0f,1.40f,0); add_mesh(chip,21.4f,0,17.4f,3.9f,.62f); add_mesh(figure(BUG,DIR_E),19.2f,.05f,18.6f,1.2f,0); }
        if (kind==2) { add_mesh(chip,21.5f,0,18.0f,4.4f,.62f); add_mesh(figure(BUG,DIR_W),24.6f,.05f,17.4f,1.6f,0); add_mesh(figure(TEETH,DIR_S),26.8f,0,16.8f,1.8f,.62f); add_mesh(figure(GLIDER,DIR_W),18.4f,.05f,15.2f,1.5f,0); add_mesh(figure(BALL,0),17.6f,.05f,17.9f,1.4f,0); add_mesh(figure(TANK,DIR_E),12.0f,.05f,16.4f,1.7f,0); add_mesh(figure(BLOB,0),7.6f,.05f,17.6f,1.7f,0); }
        if (kind==4) { add_mesh(chip,16,0,17.0f,3.4f,.62f); cz=15.75f; }
        Camera c={{cx,sinf(el)*dist,cz+cosf(el)*dist},{cx,0,cz},.38f,0}; map_k=0; render(&c,fmaxf(9.5f,.465f*rows*asp*1.2f+2));
    }
    u8 *p=malloc(w*h*4),*q=malloc(w*h*4); int ok=p&&q; char file[1200]; snprintf(file,sizeof file,"%s/%s.png",dir,name);
    if (ok) { gl(BindFramebuffer)(GL_FRAMEBUFFER,out_fb); gl(PixelStorei)(GL_PACK_ALIGNMENT,1); gl(ReadPixels)(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,p); for (int y=0;y<h;y++) memcpy(q+y*w*4,p+(h-1-y)*w*4,w*4); if (kind!=3) for (int i=0;i<w*h;i++) q[i*4+3]=255; ok=png_write(file,w,h,q); }
    free(p); free(q); gl(DeleteTextures)(1,&t); return ok;
}
int toy_art(const char *dir){
    static u32 px[N_LAYER*144]; read_layers(); for (int i=0;i<N_LAYER*144;i++) px[i]=pen_rgb(layer[i/144][i%144])|0xFF000000u;
    gl(BindTexture)(GL_TEXTURE_2D,tex_tile); gl(TexSubImage2D)(GL_TEXTURE_2D,0,0,0,12,12*N_LAYER,GL_BGRA,GL_UNSIGNED_BYTE,px); opt.quality=1;
    return art(dir,"hochformat",600,900,0) && art(dir,"querformat",920,430,1) && art(dir,"hintergrund",1920,620,2) && art(dir,"schriftzug",1140,360,3) && art(dir,"symbol",256,256,4);
}
