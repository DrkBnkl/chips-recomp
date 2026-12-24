/* Input by picture number, identical for original and reconstruction:
   lines "picture pad(hex) pause" or "picture m addr value" */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef struct { int at,kind; unsigned a,b; } Ev;
static Ev ev[60000]; static int nev, pos_, pic, last_pic; static FILE *out_;
static void script_load(const char *f){ FILE *s=fopen(f,"r"); char l[99],k[20]; unsigned a,b; int at; last_pic=1<<30;
    while (s&&fgets(l,99,s)){ if (sscanf(l,"%d %19s",&at,k)!=2) continue;
        if (k[0]=='q') { last_pic=at; break; }
        if (k[0]=='m') { sscanf(l,"%*d m %x %x",&a,&b); ev[nev++]=(Ev){at,1,a,b}; }
        else { sscanf(l,"%*d %x %u",&a,&b); ev[nev++]=(Ev){at,0,a,b}; } } }
static uint64_t hs(uint64_t s,const uint8_t *b,int n){ while (n--) s=(s^*b++)*1099511628211ull; return s; }
static const struct { int a,n; } areas[]={{0x0A,1},{0x1C,0x17},{0x35,1},{0x38,3},{0x3D,2},{0x44,4},{0x4A,2},{0x4F,1},{0x51,1},{0x60,7},{0xC00,0x400},{0x1000,0x300},{0x1D07,1},{0x268B,4},{0x3D73,0x70}};
/* called when a picture is finished in the back buffer */
static void script_picture(uint8_t *m,uint8_t *padv,uint8_t *pausev){
    uint16_t back=m[0x18AB]|m[0x18AC]<<8; uint64_t pix=1469598103934665603ull, st=pix;
    for (int i=0;i<8160;i++) pix=(pix^m[(uint16_t)(back+i)])*1099511628211ull;
    for (unsigned i=0;i<sizeof areas/sizeof *areas;i++) st=hs(st,m+areas[i].a,areas[i].n);
    fprintf(out_,"%d %016llx %016llx\n",pic,(unsigned long long)pix,(unsigned long long)st);
    if (getenv("DUMP") && atoi(getenv("DUMP"))==pic) { FILE *f=fopen(getenv("DUMPTO"),"wb"); fwrite(m,1,65536,f); fclose(f); }
    if (++pic>=last_pic) { fclose(out_); exit(0); }
    while (pos_<nev && ev[pos_].at<=pic) { Ev *e=&ev[pos_++]; if (e->kind) m[e->a]=e->b; else { *padv=e->a; *pausev=e->b; } }
}
