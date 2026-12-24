#include "pixels.h"
#include "../game/state.h"
#include "../game/game.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define Q (1/12.f)
Part parts[MAX_PART]; int n_part; u8 layer[N_LAYER][144];

/* ---------- reading pictures: the same run-length format as host/blit.c ---------- */
static struct { u32 sh; int have,left; u16 p; } in;
static u32 bits(int n){ if (in.left<=n) return 0; while (in.have<n) { in.sh=in.sh<<8|ram[in.p++]; in.have+=8; } in.have-=n; in.left-=n; return in.sh>>in.have&((1u<<n)-1); }
int picture_of(u16 list,Pic *o){
    enum { S=48, O=20 }; static u8 b[S][S]; static u8 pen[16];
    if (!(list&0xFF00)) return 0;
    u8 c0=ram[list],c1=ram[(u16)(list+1)]; u16 p=list+5,data=W(p); p+=6; int depth=c1>>4&3,bpp=(c0>>6)+1,literal=c1>>7,type=c0&7; u16 hs_=0x100,vs_=0x100;
    memset(b,CLEAR,sizeof b);
    if (depth>0) { hs_=W(p); vs_=W(p+2); p+=4; } if (depth>1) p+=2; if (depth>2) p+=2;
    if (!(c1&8)) for (int i=0;i<16;i+=2,p++) { pen[i]=ram[p]>>4; pen[i+1]=ram[p]&15; }
    int quad=(c1&1)?((c1&2)?2:3):((c1&2)?1:0), h0=0,v0=0;
    for (int q=0;q<4;q++,quad=(quad+1)&3){
        int hs=quad<2?1:-1,vs=(quad==0||quad==3)?1:-1; if (c0&0x10) vs=-vs; if (c0&0x20) hs=-hs; if (!q) { h0=hs; v0=vs; }
        int y=O+(vs!=v0?vs:0); u16 va=vs>0?0x7F:0; u8 size;
        for (;;data+=size){
            size=ram[data]; if (size<2) break;
            va+=vs_; int rows=va>>8; va&=255;
            for (;rows>0;rows--,y+=vs){
                in.p=data+1; in.have=0; in.left=(size-1)*8; int run=literal?in.left/bpp:0,mode=literal?1:0,color=0,x=O+(hs!=h0?hs:0); u16 ha=0x7F;
                for (;;){
                    int c;
                    if (!run) { if (mode==1) break; mode=bits(1)?2:3; run=bits(4); if (mode==3) { if (!run) break; color=pen[bits(bpp)]; } run++; }
                    run--; if (mode==3) c=color; else { u32 v=bits(bpp); if (mode==1&&!run&&!v) break; c=pen[v]; }
                    ha+=hs_; int w=ha>>8; ha&=255;
                    for (;w>0;w--,x+=hs) if (x>=0&&x<S&&y>=0&&y<S && (type<2 || (c && !(type==2&&c>=14) && !(type==3&&c==15)))) b[y][x]=c;
                }
            }
        }
        if (!size) break;
        data++;
    }
    int x0=S,x1=-1,y0=S,y1=-1; for (int y=0;y<S;y++) for (int x=0;x<S;x++) if (b[y][x]!=CLEAR) { if (x<x0) x0=x; if (x>x1) x1=x; if (y<y0) y0=y; if (y>y1) y1=y; }
    if (x1<0) return 0;
    o->x=x0-O; o->y=y0-O; o->w=x1-x0+1; o->h=y1-y0+1; for (int y=0;y<o->h;y++) memcpy(o->p+y*o->w,&b[y0+y][x0],o->w);
    return 1;
}
#define TILE_LIST 0x2DBB
void read_layers(void){
    Pic q; for (int t=0;t<N_LAYER;t++){
        int i=TYPE(BLOCK)<<2; if (!picture_of(t==L_BLOCK?ram[0x2BDB+i]|ram[0x2CCB+i]<<8:W(TILE_LIST+t*2),&q)) continue;
        for (int y=0;y<12;y++) for (int x=0;x<12;x++) { int a=x-q.x,b=y-q.y; layer[t][y*12+x]=a>=0&&b>=0&&a<q.w&&b<q.h&&q.p[b*q.w+a]!=CLEAR?q.p[b*q.w+a]:0; }
    }
}

/* ---------- baking ---------- */
static float *bv; static u32 *bi; static int nv,ni,cv,ci;
static void corner(int way,float a,float b,float h,const float *n,const float *c){
    if (nv>=cv) bv=realloc(bv,(cv=cv?cv*2:4096)*9*sizeof *bv);
    float *v=bv+9*nv++; v[0]=a; if (way==LYING) { v[1]=h; v[2]=b; } else { v[1]=.55f-b; v[2]=h; } v[3]=n[0]; v[4]=n[1]; v[5]=n[2]; v[6]=c[0]; v[7]=c[1]; v[8]=c[2];
}
/* four corners given as (a,b,h); n = direction in the same frame */
static void face(int way,const float p[4][3],float na,float nb,float nh,const float *c){
    float n[3]={na,way==LYING?nh:-nb,way==LYING?nb:nh}; int s=nv; for (int k=0;k<4;k++) corner(way,p[k][0],p[k][1],p[k][2],n,c);
    const float *v=bv+9*s; float e[3],f[3]; for (int k=0;k<3;k++) { e[k]=v[9+k]-v[k]; f[k]=v[18+k]-v[k]; }
    int out=(e[1]*f[2]-e[2]*f[1])*n[0]+(e[2]*f[0]-e[0]*f[2])*n[1]+(e[0]*f[1]-e[1]*f[0])*n[2]>0;
    if (ni+6>ci) bi=realloc(bi,(ci=ci?ci*2:8192)*sizeof *bi);
    static const int o[2][6]={{0,2,1,0,3,2},{0,1,2,0,2,3}}; for (int k=0;k<6;k++) bi[ni++]=s+o[out][k];
}
int bake(int way,int w,int h,float ox,float oy,const u32 *rgb,const float *lo,const float *hi,int reuse){
    nv=ni=0;
    for (int y=0;y<h;y++) for (int x=0;x<w;x++){
        int i=y*w+x; if (!rgb[i]) continue;
        float c[3]; for (int k=0;k<3;k++) c[k]=powf((rgb[i]>>(16-8*k)&255)/255.f,2.2f);
        float a=(ox+x)*Q-.5f,b=(oy+y)*Q-.5f,l=lo?lo[i]:0,t=hi[i];
        if (!x||rgb[i-1]!=rgb[i]||hi[i-1]!=t||(lo&&lo[i-1]!=l)){                 /* start of a run: one long face */
            int n=1; while (x+n<w&&rgb[i+n]==rgb[i]&&hi[i+n]==t&&(!lo||lo[i+n]==l)) n++;
            float e=a+n*Q, f[4][3]={{a,b,t},{e,b,t},{e,b+Q,t},{a,b+Q,t}}; face(way,f,0,0,1,c);
            if (way==STANDING) { float g[4][3]={{a,b,l},{e,b,l},{e,b+Q,l},{a,b+Q,l}}; face(way,g,0,0,-1,c); }
        }
        static const int dx[4]={-1,1,0,0},dy[4]={0,0,-1,1};
        for (int d=0;d<4;d++){
            int X=x+dx[d],Y=y+dy[d],j=Y*w+X,on=X>=0&&Y>=0&&X<w&&Y<h&&rgb[j]; float jl=on&&lo?lo[j]:0,jh=on?hi[j]:0;
            float a0=dx[d]>0?a+Q:a,a1=dx[d]<0?a:a+Q,b0=dy[d]>0?b+Q:b,b1=dy[d]<0?b:b+Q, from[2]={on&&jh>l?jh:l,l},to[2]={t,on&&jl<t?jl:l};
            for (int s=0;s<2;s++) if (to[s]>from[s]+1e-4f){ float u=from[s],v=to[s], f[4][3]={{a0,b0,u},{a1,b1,u},{a1,b1,v},{a0,b0,v}}; face(way,f,dx[d],dy[d],0,c); }
        }
    }
    return ni?make_mesh(bv,nv,bi,ni,reuse):-1;
}
/* a mesh is baked once per picture and shape */
enum { ITEM_FLAT, ITEM_LOW, ITEM_UP, KEY_UP, FLAMES, SPECKS, CORNER, THIN_WALL, S_CHIP, S_TEETH, S_BALL, S_CREATURE=20 };
static struct { u32 key; int mesh; } cache[4096];
static int inside(const Pic *s,int x,int y){               /* steps to the outline */
    for (int d=1;d<7;d++) for (int j=-d;j<=d;j++) for (int i=-d;i<=d;i++){ if (abs(i)+abs(j)>d) continue; int a=x+i,b=y+j; if (a<0||b<0||a>=s->w||b>=s->h||s->p[b*s->w+a]==CLEAR) return d; }
    return 7;
}
static int solid(const Pic *s,int shape,float thick){
    u32 k=2166136261u; const u8 head[6]={s->x,s->y,s->w,s->h,shape,(u8)(thick*100)}; for (int i=0;i<6;i++) k=(k^head[i])*16777619u; for (int i=0;i<s->w*s->h;i++) k=(k^s->p[i])*16777619u;
    for (int i=0;i<16;i++) k=(k^pen_rgb(i))*16777619u;
    if (!k) k=1; int at=k&4095; while (cache[at].key&&cache[at].key!=k) at=(at+1)&4095; if (cache[at].key) return cache[at].mesh;
    static u32 rgb[48*48]; static float lo[48*48],hi[48*48]; int way=shape==ITEM_UP||shape==KEY_UP||shape==S_CHIP||shape==S_TEETH?STANDING:LYING;
    for (int y=0;y<s->h;y++) for (int x=0;x<s->w;x++){
        int i=y*s->w+x,c=s->p[i],d=inside(s,x,y); rgb[i]=c==CLEAR?0:pen_rgb(c)|0x01000000; float t;
        if (way==STANDING) { t=thick*(.5f+.5f*(d<3?d:3)/3); lo[i]=-t/2; hi[i]=t/2; continue; }
        t=thick*sqrtf(d<4?d:4)*.5f; if (shape==FLAMES) t=(c==8?.42f:c==9?.32f:c==10?.22f:.12f)*(1+.25f*(y+s->y<6)); if (shape==SPECKS) t=.09f; if (shape==CORNER||shape==THIN_WALL) t=thick;
        lo[i]=0; hi[i]=t;
    }
    cache[at].key=k; return cache[at].mesh=bake(way,s->w,s->h,s->x,s->y,rgb,lo,hi,-1);
}
void read_object(int o,int *mesh,int *hop){
    u8 s=obj_state[o]; Pic q; *mesh=-1; *hop=0; if (!s) return;
    u16 list; int kind=(s&OBJ_TYPE)>>2;
    if (s&OBJ_DYING) list=ram[0x2BB7+(s&0x3F)]|ram[0x2BC9+(s&0x3F)]<<8;
    else { if (!(s&0x38)) s+=VAR(0x4E); u8 f=obj_x[o]|obj_y[o], i=s<<2|(f>>1&2)|(f>>1&1); if (kind==BALL) i=s<<2|2; list=ram[0x2BDB+i]|ram[0x2CCB+i]<<8; }
    if (!picture_of(list,&q)) return;
    if (obj_state[o]&OBJ_DYING) { *mesh=solid(&q,S_CREATURE,.25f); return; }
    if (kind==BALL) { for (int i=0;i<q.w*q.h;i++) if (q.p[i]==4) q.p[i]=CLEAR; *hop=1; }      /* its drawn shadow becomes a real one */
    static const float thick[16]={[BUG]=.32f,[PARAMECIUM]=.32f,[FIREBALL]=.42f,[GLIDER]=.30f,[BALL]=.55f,[TANK]=.36f,[WALKER]=.32f,[BLOB]=.44f};
    if (kind==BLOCK) return;
    *mesh=kind<=CHIP?solid(&q,S_CHIP,.36f):kind==TEETH?solid(&q,S_TEETH,.42f):solid(&q,S_CREATURE,thick[kind&15]);
}

int figure(int kind,int dir){
    Pic q; int i=(kind<<2|dir)<<2|(kind==BALL?2:0); if (!picture_of(ram[0x2BDB+i]|ram[0x2CCB+i]<<8,&q)) return -1;
    if (kind==BALL) for (int j=0;j<q.w*q.h;j++) if (q.p[j]==4) q.p[j]=CLEAR;
    return kind==CHIP?solid(&q,S_CHIP,.36f):kind==TEETH?solid(&q,S_TEETH,.42f):solid(&q,S_CREATURE,.34f);
}
int lettering(const char *text,u32 rgb){
    enum { MAXW=8*24 }; static u32 px[9*MAXW]; static float hi[9*MAXW]; u8 c[25],b[7]; int n=text_codes(text,c,24),w=n*8; memset(px,0,sizeof px);
    for (int i=0;i<n;i++) { letter_rows(c[i],b); for (int y=0;y<7;y++) for (int x=0;x<8;x++) if (b[y]>>(7-x)&1) { px[y*w+i*8+x]=rgb|0x01000000; hi[y*w+i*8+x]=.30f; } }
    return bake(LYING,w,7,6-w/2.f,2.5f,px,0,hi,-1);
}
/* ---------- placing ---------- */
static float M[12];
static void at(float x,float y,float z){ static const float id[12]={1,0,0,0, 0,1,0,0, 0,0,1,0}; memcpy(M,id,48); M[3]=x; M[7]=y; M[11]=z; }
static void scale(float s){ for (int r=0;r<3;r++) for (int c=0;c<3;c++) M[r*4+c]*=s; }
static void shift(float x,float y,float z){ for (int r=0;r<3;r++) M[r*4+3]+=M[r*4]*x+M[r*4+1]*y+M[r*4+2]*z; }
static void lean(float a){ float c=cosf(a),s=sinf(a); for (int r=0;r<3;r++) { float p=M[r*4+1],q=M[r*4+2]; M[r*4+1]=p*c+q*s; M[r*4+2]=q*c-p*s; } }
static Inst *part(int mesh){ if (n_part>=MAX_PART) n_part=MAX_PART-1; Part *p=&parts[n_part++]; memset(p,0,sizeof *p); p->mesh=mesh; memcpy(p->i.m,M,48); p->i.mat[0]=.35f; return &p->i; }
static void box(float cy,float hx,float hy,float hz,float r,u32 rgb){
    Inst *i=part(-1); i->m[3]+=M[1]*cy; i->m[7]+=M[5]*cy; i->m[11]+=M[9]*cy; float s[4]={hx,hy,hz,r}; memcpy(i->size,s,16); for (int k=0;k<3;k++) i->color[k]=powf((rgb>>(16-8*k)&255)/255.f,2.2f);
}
static void tex(int l,float cy,float half,float hy,float bevel){ box(cy,half,hy,half,0,0); Inst *i=&parts[n_part-1].i; i->color[0]=l; i->color[1]=bevel; i->mat[3]=7; if (hy>.07f) i->mat[0]=.3f; else i->mat[0]=.45f; }
static void plate(int l){ tex(l,-.06f,.5f,.06f,0); }
static void block(int l,float h){                /* two bevelled steps and a flat top, as the original draws it */
    float a=h*.66f,b=h*.86f; tex(l,(a-.1f)/2,.5f-.002f,(a+.1f)/2,1); tex(l,b/2,5*Q-.002f,b/2,1); tex(l,h/2,4*Q-.002f,h/2,0);
}
static void mesh(int m,int way,float glow){ if (m<0) return; Inst *i=part(m); i->size[0]=i->size[1]=i->size[2]=1; i->mat[0]=.3f; i->mat[2]=glow; i->mat[3]=way==LYING?8:9; }
static void upright(int m,float s,float angle){ scale(s); shift(0,0,.30f); lean(angle); mesh(m,STANDING,0); }
void add_mesh(int m,float x,float y,float z,float size,float back){ at(x,y,z); if (back!=0) upright(m,size,-back); else { scale(size); mesh(m,LYING,0); } }
void parts_clear(void){ n_part=0; }
void add_board(void){
    static const u32 rim=0x9999CC; at(16,0,16); box(-.42f,40,.2f,40,.0f,0x24244C); box(-.22f,16.1f,.1f,16.1f,0,0x333366);
    for (int s=-1;s<=1;s+=2) { at(16,0,16+s*16.42f); box(-.02f,16.84f,.22f,.40f,.08f,rim); at(16+s*16.42f,0,16); box(-.02f,.40f,.22f,16.0f,.08f,rim); }
}
/* the part of a tile's picture that stands on the floor */
static Pic raised(int t,int margin,int only){
    Pic q={0,0,12,12,{0}}; for (int i=0;i<144;i++) { int x=i%12,y=i/12,in=x>=margin&&y>=margin&&x<12-margin&&y<12-margin; u8 c=layer[t][i]; q.p[i]=in&&(only<0?c!=0:c==only)?c:CLEAR; } return q;
}
void add_tile(int cell,int tile,int pressed){
    at((cell&31)+.5f,0,(cell>>5)+.5f); Pic q; if (tile>=L_BLOCK) tile=T_FLOOR;
    switch (tile){
    case T_WALL: case T_FAKE_WALL: case T_HIDDEN_WALL3: block(tile,.62f); return;
    case T_TOGGLE_CLOSED: block(tile,.5f); return;
    case T_SOCKET: case T_CLONER: block(tile,.42f); return;
    case T_DOOR0: case T_DOOR1: case T_DOOR2: case T_DOOR3: block(tile,.55f); return;
    case T_FIRE: plate(T_FLOOR); q=raised(tile,1,-1); mesh(solid(&q,FLAMES,0),LYING,.45f); return;
    case T_ICE_SKATES: case T_FIRE_BOOTS: case T_SUCTION_BOOTS: case T_FLIPPERS: case T_THIEF: case T_HINT: plate(T_FLOOR); q=raised(tile,1,-1); upright(solid(&q,ITEM_UP,.20f),1,-.62f); return;
    case T_KEY0: case T_KEY1: case T_KEY2: case T_KEY3: plate(T_FLOOR); q=raised(tile,1,-1); upright(solid(&q,KEY_UP,.16f),1,-.62f); return;
    case T_COMPUTER_CHIP: case T_EXTRA_CHIP: case T_BOMB: case T_TRAP: plate(T_FLOOR); q=raised(tile,1,-1); mesh(solid(&q,ITEM_FLAT,.26f),LYING,0); return;
    case T_GREEN_BUTTON: case T_RED_BUTTON: case T_BLUE_BUTTON: case T_BROWN_BUTTON: plate(T_FLOOR); q=raised(tile,1,-1); mesh(solid(&q,ITEM_LOW,pressed?.06f:.17f),LYING,0); return;
    case T_ICE_CORNER1: case T_ICE_CORNER2: case T_ICE_CORNER3: case T_ICE_CORNER4: {
        /* everything joined to the corner that is not ice is a wall with a round inner side */
        static const u8 from[4]={0,11,143,132}; plate(tile); q=raised(tile,0,-1); u8 in[144]={0},todo[144]; int n=0; todo[n++]=from[tile-T_ICE_CORNER1]; in[todo[0]]=1;
        while (n) { int i=todo[--n]; for (int d=0;d<4;d++) { static const s8 dx[4]={-1,1,0,0},dy[4]={0,0,-1,1}; int x=i%12+dx[d],y=i/12+dy[d],k=y*12+x; if (x<0||y<0||x>11||y>11||in[k]||layer[tile][k]==7) continue; in[k]=1; todo[n++]=k; } }
        for (int i=0;i<144;i++) q.p[i]=in[i]?layer[tile][i]:CLEAR;
        mesh(solid(&q,CORNER,.34f),LYING,0); return; }
    case T_DIRT: plate(tile); q=raised(tile,0,-1); for (int i=0;i<144;i++) if (q.p[i]==14) q.p[i]=CLEAR; mesh(solid(&q,SPECKS,0),LYING,0); return;
    case 0x29: case 0x2A: case 0x2B: plate(T_FLOOR); q=raised(tile,0,4); mesh(solid(&q,THIN_WALL,.32f),LYING,0); return;
    default: plate(tile); return;
    }
}
void add_object(int kind,int dying,int m,float x,float z,float hop){
    at(x,.04f,z);
    if (dying) { M[7]=.12f; mesh(m,LYING,.5f); return; }
    switch (kind){
    case BLOCK: M[7]=0; block(L_BLOCK,.60f); break;
    case TEETH: upright(m,1,-.62f); break;
    case FIREBALL: M[7]=.08f; mesh(m,LYING,.45f); break;
    case BALL: { float s=.62f+.3f*hop; scale(s); M[7]=.03f+.42f*hop; mesh(m,LYING,0); break; }
    case BUG: case PARAMECIUM: case GLIDER: case TANK: case WALKER: case BLOB: mesh(m,LYING,0); break;
    default: M[7]=0; upright(m,1.12f,-.50f); break;
    }
}
void add_bit(float x,float y,float z,float s,u32 rgb,float glow){ at(x,y,z); box(0,s,s,s,0,rgb); parts[n_part-1].i.mat[2]=glow; }
void lift_parts(int from,float up){ for (int i=from;i<n_part;i++) parts[i].i.m[7]+=up; }
void add_relief(int m,float w,float h){
    at(0,0,0); box(-.70f,60,.2f,60,0,0x24244C); mesh(m,LYING,0);
    for (int s=-1;s<=1;s+=2) { at(0,0,s*(h/2+.27f)); box(-.05f,w/2+.54f,.32f,.27f,.08f,s<0?0xCCCCFF:0x9999CC); at(s*(w/2+.27f),0,0); box(-.05f,.27f,.32f,h/2+.02f,.08f,s<0?0xFFFFFF:0x9999CC); }
}
