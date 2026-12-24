/* Four sound channels: each is a counter clocking a 12-bit shift register with
   selectable taps; the output is +/- volume, or its running sum ("integrate"). */
#include "synth.h"
#include <string.h>
typedef struct { u8 vol,taps,reload,ctl,count,done,carry; u16 reg; s8 out; u64 since; } Channel;
static Channel ch[4]; static int is_music[4], gain[2]={256,256};      /* effects, music */ static u64 now_, mixed; static int level_; static int64_t sum; static u32 phase;
static s16 *buf; static int cap, used;
void synth_reset(void){ memset(ch,0,sizeof ch); now_=mixed=0; level_=0; sum=0; phase=0; }

static void mix_to(u64 t){
    while (mixed<t){
        u64 need=(16000000u-phase+SYNTH_RATE-1)/SYNTH_RATE, dt=t-mixed; int full=dt>=need; if (full) dt=need;
        sum+=(int64_t)level_*(int64_t)dt; phase+=dt*SYNTH_RATE; mixed+=dt;
        if (full){ phase-=16000000u; if (used<cap) buf[used++]=(s16)(sum*60/(333*256)); sum=0; }
    }
}
static void set_out(int c,int v,u64 t){ if (v!=ch[c].out) { mix_to(t); level_+=(v-ch[c].out)*gain[is_music[c]]; ch[c].out=(s8)v; } }
static void relevel(void){ mix_to(now_); level_=0; for (int c=0;c<4;c++) level_+=ch[c].out*gain[is_music[c]]; }
void sound_source(u8 c,int music){ if (is_music[c]!=music) { is_music[c]=music; relevel(); } }
void synth_volume(int effects,int music){ gain[0]=effects; gain[1]=music; relevel(); }
static int runs(Channel *c){ return (c->ctl&8) && ((c->ctl&0x10)||!c->done); }
static void clock_channel(int i,u64 t){
    Channel *c=&ch[i]; c->since=t; c->carry=1;
    if (c->ctl&0x10) c->count=c->reload; else { c->done=1; c->count=0; }
    if (c->reload||(c->ctl&7)){
        u16 f=(c->taps&0x3F)|(c->ctl&0x80)|(c->taps&0xC0)<<4, x=c->reg&f; x^=x>>8; x^=x>>4; x^=x>>2; x^=x>>1;
        c->reg=((c->reg<<1)&0xFFE)|!(x&1);
    }
    int v=(c->reg&1)?(s8)c->vol:-(s8)c->vol;
    if (c->ctl&0x20) v+=c->out;
    set_out(i,v>127?127:v<-128?-128:v,t);
    if (i<3 && runs(&ch[i+1]) && (ch[i+1].ctl&7)==7) { if (ch[i+1].count) ch[i+1].count--; else clock_channel(i+1,t); }
}
void synth_run(u64 until){
    for(;;){
        u64 best=until; int bi=-1;
        for (int i=0;i<4;i++) if (runs(&ch[i]) && (ch[i].ctl&7)!=7){
            u64 d=ch[i].since+((u64)(ch[i].count+1)<<(4+(ch[i].ctl&7)));
            if (d<=best) { if (bi<0||d<best) { best=d; bi=i; } }
        }
        if (bi<0) break;
        clock_channel(bi,best);
    }
    now_=until; mix_to(until);
}
void synth_buffer(s16 *b,int n){ buf=b; cap=n; used=0; }
int  synth_samples(void){ return used; }
static void settle(Channel *c){
    if (runs(c) && (c->ctl&7)!=7){ int s=4+(c->ctl&7); u64 n=(now_-c->since)>>s; if (n>c->count) n=c->count; c->count-=n; c->since+=n<<s; }
    else c->since=now_;
}
#ifdef SYNTH_LOG
#include <stdio.h>
FILE *audio_log;
#endif
void audio_write(u8 r,u8 v){
#ifdef SYNTH_LOG
    if (audio_log) fprintf(audio_log,"%02X %02X\n",r,v);
#endif
    Channel *c=&ch[r>>3&3];
    switch (r&7){
    case 0: c->vol=v; break;            case 1: c->taps=v; break;
    case 2: set_out(r>>3&3,(s8)v,now_); break;
    case 3: c->reg=(c->reg&0xF00)|v; break;
    case 4: settle(c); c->reload=v; break;
    case 5: settle(c); c->ctl=v&~0x40; if (v&0x40) c->done=0; if (v&0x48) c->since=now_; break;
    case 6: c->count=v; c->since=now_; break;
    default:c->reg=(c->reg&0xFF)|(v&0xF0)<<4; c->carry=v&1;
    }
}
u8 audio_read(u8 r){
    Channel *c=&ch[r>>3&3]; settle(c);
    switch (r&7){ case 0:return c->vol; case 1:return c->taps; case 2:return c->out; case 3:return (u8)c->reg;
    case 4:return c->reload; case 5:return c->ctl; case 6:return c->count; default:return (c->reg>>4&0xF0)|c->carry; }
}
