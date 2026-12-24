/* Analysis tool: runs the program, follows every statically reachable branch and
   records each basic block (address + bytes) as input for the recompiler. */
#include "ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void step_insn(void); extern const u8 op_len[256], op_kind[256], op_odd[256];
typedef struct B { struct B*next; u16 pc; u8 len, exec; u32 t; u8 b[]; } B;
static B *tab[65536]; static B *cur[65536]; static u32 curgen[65536]; static int nb;
static B *find(u16 pc){ for(B*b=tab[pc];b;b=b->next) if(!memcmp(b->b,ram+pc,b->len)) return b; return 0; }
static u16 stk[65536]; static int sp;
static B *scan1(u16 pc,int running){
    B *f=find(pc); if (f) return f;
    if (pc<0x200||pc>0xFBF0) return 0;
    int n=0; u8 k;
    for(;;){ u8 o=ram[pc+n]; if(!running&&(op_odd[o])) return 0; k=op_kind[o]; n+=op_len[o]; if(k||n>120||pc+n>=0xFBF8) break; }
    B *b=malloc(sizeof *b+n); b->pc=pc;b->len=n;b->exec=0;b->t=now/16000; memcpy(b->b,ram+pc,n);
    b->next=tab[pc]; tab[pc]=b; nb++; memset(codemap+pc,1,n); return b;
}
static u32 mark[65536], mk;
static void descend(u16 pc){
    mk++; sp=0; stk[sp++]=pc;
    while(sp){
        u16 p=stk[--sp]; if(mark[p]==mk) continue; mark[p]=mk;
        B*b=scan1(p,0); if(!b) continue;
        /* a run of BRKs is data, not code */
        u16 e=p+b->len; u8*o=ram+e; int k=0; 
        for(int i=0;i<b->len;){ k=op_kind[b->b[i]]; o=ram+p+i; i+=op_len[b->b[i]]; }
        u16 t=o[1]|o[2]<<8, r=e+(s8)o[1];
        if (sp>65000) break;
        if (k==1){ stk[sp++]=e; stk[sp++]=r; } else if(k==5) stk[sp++]=r;
        else if(*o==0x7C){ /* jump table: follow entries while they look like code addresses */
            u32 lim=0x10000; for(int i=0;i<64&&t+2*i<(int)lim&&sp<65000;i++){ u16 x=W16(t+2*i); if(x<0x200||x>=0xFBF0) break; if(x>t&&x<lim) lim=x; stk[sp++]=x; } }
        else if(k==2) stk[sp++]=t; else if(k==4){ stk[sp++]=t; stk[sp++]=e; } else if(!k) stk[sp++]=e;
    }
}
static void table(u16 t){ /* word table of handlers: ends at the lowest handler above it */
    u32 lim=0x10000; for(int i=0;i<256&&t+2*i<(int)lim;i++){ u16 x=W16(t+2*i); if(x<0x200||x>=0xFBF0) break; if(x>t&&x<lim) lim=x; descend(x); } }
long blocks; static u16 hist[64]; static int hi;
void step_block(void){
    u16 pc=PC; hist[hi++&63]=pc; blocks++;
    if (!cur[pc]||curgen[pc]!=code_gen){
        B*b=find(pc);
        if(!b) b=scan1(pc,1);
        if(!b){ fprintf(stderr,"wild PC %04X; from",pc); for(int i=8;i>1;i--) fprintf(stderr," %04X",hist[(hi-i)&63]); fprintf(stderr,"\n"); halted=1; return; }
        if(!b->exec){ b->exec=1; descend(pc); }
        cur[pc]=b; curgen[pc]=code_gen;
    }
    u16 end=pc+cur[pc]->len; u8 k;
    u32 g;
    do { g=code_gen; k=op_kind[ram[PC]]; step_insn(); } while(!k && PC!=end && (code_gen==g || code_wr<PC || code_wr>=end));
}
static void shot(const char*n){ FILE*f=fopen(n,"wb"); fprintf(f,"P6\n160 102\n255\n"); for(int i=0;i<160*102;i++){ fputc(framebuf[i]>>16,f);fputc(framebuf[i]>>8,f);fputc(framebuf[i],f);} fclose(f); }
#ifndef SCRIPT_ONLY
int main(int c,char**v){  /* analyse rom script outprefix ; script lines: frame hexbuttons | frame s name | frame m addr val | frame d name | frame q */
    static u8 rom[200000]; FILE*f=fopen(v[1],"rb"); size_t n=fread(rom,1,sizeof rom,f); fclose(f);
    int e=hw_init(rom,n); if(e){printf("init %d\n",e);return 1;}
    FILE*s=fopen(v[2],"r"); char line[200]; int fr=452; /* session.txt counts from console power-on; the game's own code starts about here */
    while(fgets(line,200,s)){
        int at; char cmd[8],a[100]="",b[20]=""; if(sscanf(line,"%d %7s %99s %19s",&at,cmd,a,b)<2) continue;
        while(fr<at&&!halted){ run_frame(); fr++; audio_n=0;
            if(fr%30==0) for(int p=0x200;p<0xFC00;p++){ B*x=tab[p]?find(p):0; if(x&&x->exec) descend(p);} }
        if(halted){ printf("halted=%d frame %d PC %04X\n",halted,fr,PC); break; }
        if(cmd[0]=='s') shot(a);
        else if(cmd[0]=='d'){ FILE*o=fopen(a,"wb"); fwrite(ram,1,65536,o); fclose(o);} 
        else if(cmd[0]=='m') ram[strtol(a,0,16)]=strtol(b,0,16);
        else if(cmd[0]=='x') descend(strtol(a,0,16)); /* extra entry point */
        else if(cmd[0]=='T') table(strtol(a,0,16));
        else if(cmd[0]=='q') break;
        else if(cmd[0]=='p') switches=a[0]=='1';
        else joystick=strtol(cmd+1,0,16);
    }
    printf("frames %d ticks/frame %llu blocks run %ld, blocks known %d PC %04X\n",fr,(unsigned long long)(fr?now/fr:0),blocks,nb,PC);
    int ex=0; if(c>3){ f=fopen(v[3],"w"); for(int p=0;p<65536;p++) for(B*b=tab[p];b;b=b->next){ ex+=b->exec; fprintf(f,"%04X %d %u ",b->pc,b->exec,b->t); for(int i=0;i<b->len;i++) fprintf(f,"%02X",b->b[i]); fputc('\n',f);} fclose(f);} 
    printf("executed %d\n",ex);
}
#endif
