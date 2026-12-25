#include "saves.h"
#include "system.h"
#include "../game/game.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int reached; short best[N_LEVEL]; static SlotInfo info[N_SLOT]; static u8 image[0x10000]; static int image_ok;
static const char magic[8]="CHIPSAV1";
/* a launcher may name the folder (RecompLauncher does, and creates it); otherwise the system's usual place */
const char *data_dir(void){
    static char dir[1024]; if (dir[0]) return dir;
    const char *e=getenv("RECOMPLAUNCHER_DATA");
    if (e && *e && strlen(e)<sizeof dir-1) { char last=e[strlen(e)-1]; snprintf(dir,sizeof dir,"%s%s",e,last=='/'||last=='\\'?"":"/"); return dir; }
    char *d=SDL_GetPrefPath("chips-decomp","chips"); if (!d) return 0;
    snprintf(dir,sizeof dir,"%s",d); SDL_free(d); return dir;
}
static const char *path_of(const char *name){ static char p[1100]; const char *d=data_dir(); if (!d) return 0; snprintf(p,sizeof p,"%s%s",d,name); return p; }
/* write beside the old file first, so that a crash never leaves half a file */
static FILE *begin(const char *name){ char t[40]; snprintf(t,sizeof t,"%s.neu",name); const char *p=path_of(t); return p?fopen(p,"wb"):0; }
static int commit(FILE *f,const char *name){
    int ok=!ferror(f); if (fclose(f)) ok=0; if (!ok) return 0;
    char t[40],from[1100]; snprintf(t,sizeof t,"%s.neu",name); snprintf(from,sizeof from,"%s",path_of(t)); const char *to=path_of(name);
#ifdef _WIN32
    remove(to);
#endif
    return !rename(from,to);
}
static void progress_save(void){
    FILE *f=begin("fortschritt.txt"); if (!f) return;
    fprintf(f,"reached %d\n",reached); for (int i=0;i<N_LEVEL;i++) if (best[i]>=0) fprintf(f,"solved %d %d\n",i+1,best[i]);
    commit(f,"fortschritt.txt");
}
static void slot_name(int s,char *n){ snprintf(n,24,s?"stand%d.sav":"automatik.sav",s); }
static int read_head(FILE *f,SlotInfo *o){
    char m[8]; u8 h[12]; if (fread(m,1,8,f)!=8||memcmp(m,magic,8)||fread(h,1,12,f)!=12||h[0]>=N_LEVEL+5) return 0;
    long long t=0; for (int i=0;i<8;i++) t|=(long long)h[4+i]<<(8*i); time_t w=(time_t)t; struct tm *l=localtime(&w);
    o->used=1; o->lv=h[0]; o->exact=h[1]; o->when[0]=0; if (l) strftime(o->when,sizeof o->when,"%d.%m.%Y %H:%M",l); return 1;
}
void saves_load(void){
    for (int i=0;i<N_LEVEL;i++) best[i]=-1;
    const char *p=path_of("fortschritt.txt"); FILE *f=p?fopen(p,"r"):0; char k[16]; int a,b;
    while (f&&fscanf(f,"%15s %d",k,&a)==2){ if (!strcmp(k,"reached")&&a>=0&&a<N_LEVEL) reached=a; if (!strcmp(k,"solved")) { if (fscanf(f,"%d",&b)!=1) break; if (a>=1&&a<=N_LEVEL&&b>=0&&b<1000) best[a-1]=b; } }
    if (f) fclose(f);
    for (int s=0;s<N_SLOT;s++){ char n[24]; slot_name(s,n); memset(&info[s],0,sizeof info[s]); p=path_of(n); f=p?fopen(p,"rb"):0; if (f) { read_head(f,&info[s]); fclose(f); } }
}
void progress_reach(int l){ if (l<N_LEVEL&&l>reached) { reached=l; progress_save(); } }
void progress_solved(int l,int t){ if (l<0||l>=N_LEVEL) return; if (t>best[l]) best[l]=t; if (l+1<N_LEVEL&&l+1>reached) reached=l+1; progress_save(); }
const SlotInfo *slot_info(int s){ return &info[s]; }
int slot_save(int s,int l,int exact){
    char n[24]; slot_name(s,n); FILE *f=begin(n); if (!f) return 0;
    u8 h[12]={(u8)l,(u8)exact}; long long t=(long long)time(0); for (int i=0;i<8;i++) h[4+i]=(u8)(t>>(8*i));
    fwrite(magic,1,8,f); fwrite(h,1,12,f); if (exact) fwrite(ram,1,0x10000,f);
    if (!commit(f,n)) return 0;
    const char *p=path_of(n); f=fopen(p,"rb"); if (!f) return 0;
    int ok=read_head(f,&info[s]); fclose(f); return ok;
}
int slot_open(int s){
    char n[24]; slot_name(s,n); image_ok=0; const char *p=path_of(n); FILE *f=p?fopen(p,"rb"):0; SlotInfo i; if (!f) return 0;
    int ok=read_head(f,&i); if (ok&&i.exact) image_ok=fread(image,1,0x10000,f)==0x10000&&image[0x0A]==i.lv;
    fclose(f); return ok;
}
int slot_apply(void){
    if (!image_ok||image[0x0A]!=ram[0x0A]) { image_ok=0; return 0; }
    memcpy(ram,image,0x10000); image_ok=0; display_page=W(0x18AD); ram[0x5D]=1;      /* the palette is sent again */
    return 1;
}
const char *level_name_of(int l){
    static char names[N_LEVEL][24]; static int have; static u8 keep[0x10000];
    if (!have){                                /* each level file carries its name behind the map */
        have=1; memcpy(keep,ram,0x10000);
        static const char punct[]="!\"'(),-.:;?";
        for (int n=0;n<N_LEVEL;n++){ load_packed(n+0x16,0x0C00); u16 t=ram[0x33C1+4]|ram[0x33CD+4]<<8; int k=0; for (u8 c;k<23&&(c=ram[t]);t++) names[n][k++]=c>=0x0C&&c<=0x25?'A'+c-0x0C:c>=2&&c<=11?'0'+c-2:c>=0x26&&c<=0x30?punct[c-0x26]:' '; names[n][k]=0; }
        memcpy(ram,keep,0x10000);
    }
    return l>=0&&l<N_LEVEL?names[l]:"";
}
