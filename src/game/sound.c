/* Sound driver. Two layers: "patches" (volume, pitch and timbre envelopes for one of
   the four hardware channels) and a four-voice sequencer that plays patches as notes.
   All arrays are indexed by channel or voice; 16-bit values are split into lo/hi arrays. */
#include "state.h"
#include "game.h"
#define CH(a)   ram[(a)+c]                /* per hardware channel */
#define owner   (ram+0x795B)              /* priority / id of the sound on a channel, 0 = free */
#define REG(c)  ram[0x7957+(c)]
static u8 shl(u16 a){ u8 top=ram[a]>>7; ram[a]<<=1; return top; }   /* one-shot flags live in bit 7 */
static u16 get2(u16 lo,u16 hi){ return ram[lo]|ram[hi]<<8; }
static void set2(u16 lo,u16 hi,u16 v){ ram[lo]=(u8)v; ram[hi]=v>>8; }

/* ---------- patches ---------- */
/* 77CE: read the next segment of a patch, following its two nested loops */
static void next_segment(u8 c,u16 p){
    u8 y,flags;
    for(;;){
        set2(0x79B0+c,0x79B4+c,W(p));      /* start value of the step counter */
        CH(0x79A0)=ram[p+2]; flags=CH(0x79A4)=ram[p+3]; y=4;
        if (shl(0x79D5)) y++;
        else {
            if ((flags&0x40) && (!CH(0x79B8) || --CH(0x79B8))) { p=get2(0x79BC+c,0x79C0+c); ram[0x79D5]=0x80; continue; }
            if (flags&0x80) { set2(0x79BC+c,0x79C0+c,p); CH(0x79B8)=ram[p+y]; y++; }
        }
        if (shl(0x79D6)) y++;
        else {
            if ((flags&0x10) && (!CH(0x79C4) || --CH(0x79C4))) { p=get2(0x79C8+c,0x79CC+c); ram[0x79D6]=0x80; continue; }
            if (flags&0x20) { set2(0x79C8+c,0x79CC+c,p); CH(0x79C4)=ram[p+y]; y++; }
        }
        break;
    }
    u8 which=flags<<4|CH(0x79A0)>>4;       /* which envelopes get new values */
    for (int i=c;i<0x40;i+=8,which<<=1) if (which&0x80) { ram[0x7960+i]=ram[p+y++]; ram[0x7964+i]=ram[p+y++]; }
    ram[0x79D4]=0;
    CH(0x79D0)=(flags&4)?0x80:0;
    CH(0x79E8)=(CH(0x79A0)&8)<<2;
    VAR(0x69)=(u8)p; VAR(0x6A)=p>>8;
    if (CH(0x79A0)&1) { owner[c]=0; audio_write(REG(c)+5,audio_read(REG(c)+5)&0xE7); return; }
    set2(0x79EC+c,0x79F0+c,p+y);
    CH(0x79A8)=ram[p+y]; CH(0x79AC)=ram[p+y+1];               /* step at which it ends */
}
/* 78E9: envelope values -> register values */
static void prepare(u8 c){
    u16 period=get2(0x7960+c,0x7964+c); u8 shift=6;
    if (!(period&0x8000)) { for (;;){ period<<=1; if (period&0x8000) { shift--; break; } if (!--shift) break; } }
    CH(0x79DC)=period>>8;
    CH(0x79E4)=CH(0x796C)<<4;
    u8 hi=CH(0x7974);
    CH(0x79E0)=((hi<<4|CH(0x7970)>>4)&0x3F)|(hi&0xC0);        /* shift register taps */
    CH(0x79D8)=(hi&8)<<4|CH(0x79E8)|shift;
    set2(0x79B0+c,0x79B4+c,get2(0x79B0+c,0x79B4+c)+1);
}
/* 7686, 7705: start a patch on the channel with the lowest priority; -1 if all are more important */
static int start_patch(u16 patch,u8 priority){
    u8 c=3; for (int i=2;i>=0;i--) if (owner[c]>=owner[i]) c=i;
    ram[0x79D7]=priority;
    if (priority<owner[c]) return -1;
    owner[c]=priority;
    set2(0x79EC+c,0x79F0+c,patch);
    for (int i=c+0x38;i>=4;i-=4) ram[0x7960+i]=0;
    next_segment(c,patch); prepare(c);
    CH(0x79F4)=0x80;
    return c;
}
/* 76D1 */
void stop_channel(u8 c){ if (c<4) { audio_write(REG(c)+5,0); owner[c]=0; } }
/* 76C1 */
static void stop_sound(u8 id){ for (int c=3;c>=0;c--) if (owner[c]==id) { stop_channel(c); return; } }

/* 2742 */
int sfx_channel(u8 id){
    int c=start_patch(ram[0x2768+id]|ram[0x277A+id]<<8,ram[0x2751+id]);
    if (c>=0) sound_source(c,0);
    return c;
}
void sfx(u8 id){ sfx_channel(id); }

/* 7720: write registers, then advance the envelopes */
static void update_channels(void){
    for (int c=3;c>=0;c--) if (owner[c]){
        u8 r=REG(c);
        audio_write(r,CH(0x797C)); audio_write(r+4,CH(0x79DC)); audio_write(r+1,CH(0x79E0));
        if ((CH(0x79A0)&4) || shl(0x79D0+c)){
            audio_write(r+7,(audio_read(r+7)&0x0F)|CH(0x79E4)); audio_write(r+3,CH(0x7968));
        }
        audio_write(r+5,(audio_read(r+5)&0x58)|CH(0x79D8));
    }
    for (int c=3;c>=0;c--) if (CH(0x79F4)){
        u8 r=REG(c); audio_write(r+6,audio_read(r+4)); audio_write(r+5,audio_read(r+5)|0x18); CH(0x79F4)=0;
    }
    for (int c=3;c>=0;c--) if (owner[c]){
        if (CH(0x79B0)==CH(0x79A8) && CH(0x79B4)==CH(0x79AC)) next_segment(c,get2(0x79EC+c,0x79F0+c));
        else for (int i=c;i<0x1C;i+=8) set2(0x7960+i,0x7964+i,get2(0x7960+i,0x7964+i)+get2(0x7980+i,0x7984+i));
        prepare(c);
    }
}

/* ---------- sequencer ---------- */
#define V(a)      ram[(a)+v]              /* per voice */
#define playing   (ram+0x801F)
#define muted     ram[0x801E]
#define song      W(0x80B1)
#define PATCH(v)  ram[0x8196+(v)]         /* offset of the voice's own patch, a block at 80BE */
static u16 song_ptr(u8 n){ return W(W(0x6F)+(u8)(n*2))+song; }

/* 7CD9: read commands until the next note */
static void next_note(u8 v){
    u8 y=PATCH(v);
    if (shl(0x802C+v)) { ram[0x80D2+y]=V(0x8030); ram[0x80D3+y]=V(0x8034); ram[0x80DC+y]=V(0x8038); ram[0x80DD+y]=V(0x803C); }
    ram[0x807F]=ram[0x807E]=ram[0x8080]=0;
    if (!ram[0x80BE + y] && V(0x807A)) { ram[0x80BE + y]=V(0x807A); stop_sound(V(0x807A)); V(0x807A)=0; }
    for(;;){
        u16 p=get2(0x8058+v,0x805C+v); u8 c=ram[p];
        VAR(0x69)=(u8)p; VAR(0x6A)=p>>8;
        if (!(c&0x80)){                    /* note: pitch in bits 0-3, length in 4-6 */
            u16 pitch=W(get2(0x8040+v,0x8044+v)+(c&15)*2), len=W(get2(0x8048+v,0x804C+v)+(c>>4)*2);
            SETW(0x80C4+y,pitch); SETW(0x80F0+y,len); set2(0x8068+v,0x806C+v,len);
            u16 gate=get2(0x8050+v,0x8054+v);
            if (!(V(0x8072)&1)) gate=len-gate;
            SETW(0x80E6+y,gate);
            if (W(0x80DC+y)>=gate){        /* shorten the patch to fit */
                V(0x802C)=0x80; SETW(0x80DC+y,gate-1);
                if (W(0x80D2+y)>=W(0x80DC+y)) SETW(0x80D2+y,W(0x80DC+y)-1);
            }
            V(0x8076)=0x80; set2(0x8058+v,0x805C+v,p+1);
            return;
        }
        u8 f=ram[0x8071]=ram[p+1], i=2; ram[0x8070]=c;
        if (f&8){                          /* call a phrase, two levels deep */
            if (!shl(0x8080)){
                if (V(0x8099)) { set2(0x80A9+v,0x80AD+v,p); V(0x80A5)=0x80; }
                else           { set2(0x809D+v,0x80A1+v,p); V(0x8099)=0x80; }
                set2(0x8058+v,0x805C+v,song_ptr(ram[p+i])); continue;
            }
            i++;
        }
        if (!(ram[0x807F]|ram[0x807E]) && (f&0x10) && (!V(0x808D) || --V(0x808D)))
            { set2(0x8058+v,0x805C+v,get2(0x8091+v,0x8095+v)); ram[0x807F]++; continue; }
        if (!(ram[0x807F]|ram[0x807E]) && (f&0x40) && (!V(0x8081) || --V(0x8081)))
            { set2(0x8058+v,0x805C+v,get2(0x8085+v,0x8089+v)); ram[0x807E]++; continue; }
        if (f&0x80) { if (!(ram[0x807F]|ram[0x807E])) { set2(0x8085+v,0x8089+v,p); V(0x8081)=ram[p+i]; } i++; }
        if (f&0x20) { if (!ram[0x807F]) { set2(0x8091+v,0x8095+v,p); V(0x808D)=ram[p+i]; } i++; }
        if (f&3) { V(0x8072)=f&3; V(0x8050)=ram[p+i++]; V(0x8054)=ram[p+i++]; }
        if (c&0x20){                       /* drum: a patch from the song */
            u8 id=ram[0x80BE + y]; V(0x807A)=ram[0x79D4]=id; ram[0x80BE + y]=0;
            if (!(muted&0x80)) { int d=start_patch(song_ptr(ram[p+i]),id); if (d>=0) sound_source(d,1); }
            i++;
        }
        if (c&0x10) i++;
        if (c&8) { set2(0x8048+v,0x804C+v,W(p+i)+song); i+=2; }
        if (c&4) { set2(0x8040+v,0x8044+v,W(p+i)+song); i+=2; }
        if (c&2){                          /* change the voice's patch */
            ram[0x79D4]=y;
            if (ram[p+i]==0xFF) { for (int k=10;k>=0;k--) SETW(0x80BE + (u8)(ram[0x80B3+k]+y),0); i++; }
            for(;;){
                u8 a=ram[p+i]; if (!(a&0x80)) break;
                i++; if (a==0xFF) break;
                u8 x=(a&0x7F)+y; ram[0x80BE + x]=ram[p+i++]; ram[0x80BF+x]=ram[p+i++];
            }
            V(0x8030)=ram[0x80D2+y]; V(0x8034)=ram[0x80D3+y]; V(0x8038)=ram[0x80DC+y]; V(0x803C)=ram[0x80DD+y];
        }
        set2(0x8058+v,0x805C+v,p+i);
        if (!(c&1)) continue;
        /* end of phrase or voice */
        u16 back;
        if (shl(0x80A5+v)) back=get2(0x80A9+v,0x80AD+v);
        else if (shl(0x8099+v)) back=get2(0x809D+v,0x80A1+v);
        else { playing[v]=0; return; }
        set2(0x8058+v,0x805C+v,back); ram[0x8080]=0x80;
    }
}
static void cut_note(u8 v){ u8 c=V(0x8023); if (ram[0x80BE + PATCH(v)]==owner[c]) stop_channel(c); }

/* 7C16: called by timer 6 */
void sound_tick(void){
    for (int v=3;v>=0;v--) if (playing[v]){
        u8 y=PATCH(v); u16 t=get2(0x8060+v,0x8064+v)+1; set2(0x8060+v,0x8064+v,t);
        if (t==get2(0x8068+v,0x806C+v)) { next_note(v); V(0x8060)=V(0x8064)=0; cut_note(v); }
        else if (t>=W(0x80E6+y)){          /* release: stop once the volume has faded */
            u8 c=V(0x8023);
            if (ram[0x80BE + y]==owner[c]){
                u8 vol=CH(0x797C);
                if (!vol || vol>ram[0x80EF+y] || (vol==ram[0x80EF+y] && CH(0x7978)>=ram[0x80EE + y])) stop_channel(c);
            }
        }
    }
    for (int v=3;v>=0;v--) if (shl(0x8076+v)){
        u8 y=PATCH(v); int c=v;
        if (!(muted&0x80)) { c=start_patch(0x80C0+y,ram[0x80BE + y]); if (c<0) c=4; else sound_source(c,1); }
        V(0x8023)=c;
    }
    update_channels();
}
/* 7657, 7B0E */
void sound_init(void){
    for (int c=3;c>=0;c--) { owner[c]=0; CH(0x79F4)=0; audio_write(c*8+5,0); }
    ram[0x7956]=0;
    for (int v=3;v>=0;v--) playing[v]=0;
    muted=0;
    start_sound();
}
u32 sound_period(void){ return (ram[0x79F9]+1u)<<(4+(ram[0x79F8]&7)); }   /* in 1/16 us */
/* 7B2A, 7B5F, 7B9B */
void music_start(u16 at){
    u8 n=ram[at+8]; if (n>4) n=4;
    for (int i=0;i<8;i++) ram[at+i]=0;
    for (int i=n*2-1;i>=0;i--) ram[at+i]=ram[at+9+i];
    SETW(0x69,at); SETW(0x80B1,at); SETW(0x6F,at+9);
    ram[0x8027]=0;
    for (int v=3,i=0;v>=0;v--,i+=2){
        u16 start=W(at+i); playing[v]=0; set2(0x8058+v,0x805C+v,start);
        if (!start) continue;
        set2(0x8058+v,0x805C+v,start+at); playing[v]++;
        V(0x8068)=V(0x806C)=0; V(0x8060)=V(0x8064)=0xFF;
        V(0x8028)=ram[0x8027]++; V(0x8099)=V(0x80A5)=0;
    }
}
/* 7BCF, 7BE2 */
void music_stop(void){ for (int v=3;v>=0;v--) if (playing[v]) { playing[v]=0; stop_sound(ram[0x80BE + PATCH(v)]); } }
/* 7BEF */
void music_toggle(void){
    muted^=0xFF;
    if (muted) for (int v=3;v>=0;v--) if (playing[v]) stop_sound(ram[0x80BE + PATCH(v)]);
}
