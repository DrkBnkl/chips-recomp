/* Native replacement for the Lynx custom chips (Suzy: sprites + maths, Mikey:
   timers, sound, display) and the cartridge port.
   Behavioural reference: Handy, (c) 2004 K. Wilkins (zlib-style licence). */
#include "lynx.h"
#include <string.h>
#include <stdio.h>

u8 A,X,Y,S; u16 PC; u8 fC,fZ,fI,fD,fV,fN;
u8 ram[0x10000], codemap[0x10000]; u32 code_gen=1; u16 code_wr;
u64 now, next_event; int frame_done, irq_line, halted;
u32 framebuf[102*160];
u8 joystick, switches;
s16 audio_out[8192*2]; int audio_n;

static u8 cart[0x20000];
static u8 mapctl;

/* ---------- cartridge ---------- */
static u32 cart_counter; static u8 cart_shift, cart_data, cart_strobe;
static u8 cart_read(void){
    u8 v = cart[((u32)cart_shift<<9 | (cart_counter & 0x1ff)) & 0x1ffff];
    if (!cart_strobe) cart_counter = (cart_counter+1) & 0x7ff;
    return v;
}
static void cart_set_strobe(int s){
    if (s) { cart_counter = 0; if (!cart_strobe) cart_shift = cart_shift<<1 | cart_data; }
    cart_strobe = s;
}
static void cart_select(u8 page){ cart_shift = page; cart_counter = 0; }

/* ---------- start: the program's own first file ---------- */
/* The console's start-up code is not reproduced. Directory entries (8 bytes each, from
   position 512) name page, offset, flags, load address and length; file 1 is the start code. */
static u16 load_file(int n){
    const u8 *e=cart+512+n*8; u32 pos=e[0]*512+e[1]+e[2]*256; u16 a=e[4]|e[5]<<8, len=e[6]|e[7]<<8, at=a;
    while (len--) ram[a++]=cart[pos++&0x1ffff];
    return at;
}
void hw_native_rom(void){
    if (PC==0xFE00){            /* select cartridge page in A, then RTS */
        cart_select(A);
        u8 l=ram[0x100|++S], h=ram[0x100|++S]; PC=(u16)((l|h<<8)+1);
    } else { fprintf(stderr,"unexpected system ROM call at %04X\n",PC); halted=1; }
    now += 2000;
}

/* ---------- timers and sound ---------- */
typedef struct { u8 bkup, ctl, done, cnt, last; u64 base;
                 u8 vol, fb; u16 lfsr; s8 out; } Timer;
static Timer t[12];             /* 0..7 = system timers, 8..11 = audio channels */
static const s8 link_to[12] = {2,3,4,5,-1,7,-1,8,9,10,11,1};
static u8 int_status, int_mask;
static u8 atten[4], pan, stereo;
static int out_l, out_r; static u64 aud_time;
static int64_t acc_l, acc_r; static u64 smp_phase; /* phase in ticks*AUDIO_RATE */

static void audio_run(u64 to){          /* box-filter the level into output samples */
    while (aud_time < to){
        u64 need = (16000000ull - smp_phase + AUDIO_RATE-1)/AUDIO_RATE;
        u64 dt = to-aud_time; int full = dt>=need; if (full) dt=need;
        acc_l += (int64_t)out_l*(int64_t)dt; acc_r += (int64_t)out_r*(int64_t)dt;
        smp_phase += dt*AUDIO_RATE; aud_time += dt;
        if (full){
            smp_phase -= 16000000ull;
            if (audio_n < 8192){
                audio_out[audio_n*2]   = (s16)(acc_l*60/333);
                audio_out[audio_n*2+1] = (s16)(acc_r*60/333);
                audio_n++;
            }
            acc_l=acc_r=0;
        }
    }
}
static void audio_mix(u64 at){
    audio_run(at);
    int l=0,r=0;
    for (int i=0;i<4;i++){
        int o=t[8+i].out;
        if (!(stereo & 0x10<<i)) l += (pan & 0x10<<i) ? o*(atten[i]>>4)/16 : o;
        if (!(stereo & 0x01<<i)) r += (pan & 0x01<<i) ? o*(atten[i]&15)/16 : o;
    }
    out_l=l; out_r=r;
}

static int  running(Timer *m){ return (m->ctl&8) && ((m->ctl&0x10) || !m->done); }
static int  clocked(Timer *m){ return (m->ctl&7)!=7; }
static u64  due(Timer *m){ return m->base + ((u64)(m->cnt+1) << (4+(m->ctl&7))); }
static void settle(Timer *m, u64 at){   /* fold elapsed time into cnt */
    if (running(m) && clocked(m)){
        int sh=4+(m->ctl&7); u64 n=(at-m->base)>>sh;
        if (n>m->cnt) n=m->cnt;
        m->cnt-=(u8)n; m->base+=n<<sh;
    } else m->base=at;
}

/* ---------- display ---------- */
static u16 dispadr, lineadr; static u8 dispctl, green[16], bluered[16];
static int line, dma_lines, rest_sig;
static void line_start(void){
    if (!(dispctl&1)) return;
    int b=t[2].bkup;
    rest_sig = line==b-2||line==b-3||line==b-4;
    if (line==b-3){ lineadr = (dispadr&0xfffc) + ((dispctl&2)?3:0); dma_lines=102; }
    if (line) line--;
    if (!dma_lines) return;
    u32 *d = framebuf + (102-dma_lines)*160; dma_lines--;
    u32 pal[16];
    for (int i=0;i<16;i++) pal[i] = (bluered[i]&15)*0x11<<16 | (green[i]&15)*0x11<<8 | (bluered[i]>>4)*0x11;
    for (int i=0;i<80;i++){
        u8 b=ram[lineadr];
        if (dispctl&2){ lineadr--; *d++=pal[b&15]; *d++=pal[b>>4]; }
        else          { lineadr++; *d++=pal[b>>4]; *d++=pal[b&15]; }
    }
    now += 180*4;               /* bus time taken by video DMA and refresh */
}

static void fire(int i, u64 at){
    Timer *m=&t[i];
    m->base=at; m->last=1;
    if (m->ctl&0x10) m->cnt=m->bkup; else { m->done=1; m->cnt=0; }
    if (i<8){
        if (i!=4 && (int_mask>>i&1)) { int_status|=1<<i; irq_line=1; }
        if (i==0) line_start();
        if (i==2) { dma_lines=0; line=m->bkup; frame_done=1; }
    } else {
        if (m->bkup || (m->ctl&7)){
            u16 f=(m->fb&0x3f)|(m->ctl&0x80)|(m->fb&0xc0)<<4;
            m->lfsr = ((m->lfsr<<1)&0xffe) | !__builtin_parity(m->lfsr&f);
        }
        int v=(s8)m->vol, o;
        if (m->ctl&0x20){ o=m->out+((m->lfsr&1)?v:-v); if(o>127)o=127; if(o<-128)o=-128; }
        else { o=(m->lfsr&1)?v:-v; if (o>127) o=127; }
        if (o!=m->out){ m->out=(s8)o; audio_mix(at); }
    }
    int n=link_to[i];
    if (n>=0 && running(&t[n]) && !clocked(&t[n])){
        if (t[n].cnt) t[n].cnt--; else fire(n,at);
    }
}
void hw_sync(void){
    for(;;){
        u64 best=~0ull; int bi=-1;
        for (int i=0;i<12;i++) if (running(&t[i]) && clocked(&t[i])){
            u64 d=due(&t[i]); if (d<best){best=d;bi=i;} }
        next_event=best;
        if (best>now) return;
        fire(bi,best);
    }
}
static void timer_write(int i, int r, u8 v){
    Timer *m=&t[i]; settle(m,now);
    switch (r){
    case 0: m->bkup=v; break;
    case 1:
        if (i<8 && i!=4){ int_mask = (int_mask & ~(1<<i)) | (v>>7)<<i; }
        m->ctl=v&~0x40; if (v&0x40) m->done=0;
        if (v&0x48) m->base=now;
        break;
    case 2: m->cnt=v; m->base=now; break;
    case 3: m->done=v>>3&1; m->last=v&1; break;
    }
    next_event=now;
}
static u8 timer_read(int i, int r){
    Timer *m=&t[i]; settle(m,now);
    switch (r){
    case 0: return m->bkup;
    case 1: return m->ctl | (i<8 && (int_mask>>i&1) ? 0x80:0);
    case 2: return m->cnt;
    default:return m->done<<3 | m->last;
    }
}

/* ---------- Suzy: maths ---------- */
static u16 sz[0x18];            /* the 16-bit engine registers FC00..FC2F */
enum { TMPADR,TILTACUM,HOFF,VOFF,VIDBAS,COLLBAS,VIDADR,COLLADR,SCBNEXT,SPRDLINE,
       HPOS,VPOS,HSIZ,VSIZ,STRETCH,TILT,SPRDOFF,SPRVPOS,COLLOFF,VSIZACUM,HSIZOFF,
       VSIZOFF,SCBADR,PROCADR };
static u32 mABCD,mEFGH,mJKLM; static u16 mNP; static int sAB=1,sCD=1;
static u8 last_carry, sprsys, mathbit, busen, sprgo, spc0,spc1,spcoll;
static void math_mul(void){
    mathbit=0;
    mEFGH=(mABCD>>16)*(mABCD&0xffff);
    if ((sprsys&0x80) && sAB+sCD==0) mEFGH=0u-mEFGH;
    if (sprsys&0x40) { mJKLM+=mEFGH; last_carry=mJKLM<mEFGH; }
}
static void math_div(void){
    if (mNP){ u32 n=mEFGH; mABCD=n/mNP; mJKLM=n%mNP; mathbit=0; }
    else { mABCD=~0u; mJKLM=0; mathbit=1; }
}
static u16 sgn(u16 w, int *s){ if ((u16)(w-1)&0x8000){*s=-1; return (u16)-w;} *s=1; return w; }
#define SB(r,n,v) r=(r&~(0xffu<<(n)))|(u32)(v)<<(n)

/* ---------- Suzy: sprites ---------- */
static u8 pen[16]; static int cyc;
static u32 sh, shn, rep, bitsleft; static int ltype, lpix; static u16 lp;
static u32 vbase, cbase; static int coll;
#define LEND 0x80
static u32 bits(u32 n){
    if (bitsleft<=n) return 0;
    if (shn<n){
        sh = sh<<24 | ram[lp]<<16 | ram[(u16)(lp+1)]<<8 | ram[(u16)(lp+2)];
        lp+=3; shn+=24; cyc+=9;
    }
    u32 v=sh>>(shn-n)&((1u<<n)-1);
    shn-=n; bitsleft-=n; return v;
}
static u32 line_init(int v){
    sh=shn=rep=0; lpix=0; ltype=0; bitsleft=0xffff; lp=sz[SPRDLINE];
    u32 off=bits(8); int bpp=(spc0>>6)+1;
    bitsleft=(off-1)*8;
    if (spc1&0x80){ ltype=1; rep=(off-1)*8/bpp; }
    vbase=sz[VIDBAS]+v*80; cbase=sz[COLLBAS]+v*80;
    return off;
}
static int get_pixel(void){
    int bpp=(spc0>>6)+1;
    if (!rep){
        if (ltype==1) return lpix=LEND;
        ltype = bits(1)?2:3;
        rep=bits(4);
        if (ltype==3) lpix = rep ? pen[bits(bpp)] : LEND;
        rep++;
    }
    if (lpix!=LEND || ltype!=3){
        if (lpix==LEND) return LEND;
        rep--;
        if (ltype==1){ int p=bits(bpp); lpix=(!rep&&!p)?LEND:pen[p]; }
        else if (ltype==2) lpix=pen[bits(bpp)];
    }
    return lpix;
}
static void put4(u16 a,int x,int p){ ram[a]=(x&1)?(ram[a]&0xf0)|p:(ram[a]&0x0f)|p<<4; cyc+=6; }
static int  get4(u16 a,int x){ cyc+=3; return (x&1)?ram[a]&15:ram[a]>>4; }
static void plot(int x,int p){
    /* per type: opaque-F, collide-E, opaque-0, detect, buffer, xor */
    int type=spc0&7, col = !(spcoll&0x20) && !(sprsys&0x20);
    u16 va=vbase+x/2, ca=cbase+x/2; int draw=0, hit=0;
    switch(type){
    case 0: put4(va,x,p); if (col&&p!=0xe) put4(ca,x,spcoll&15); return;
    case 1: put4(va,x,p); return;
    case 2: draw=p&&p!=0xe&&p!=0xf; hit=p&&p!=0xe; break;
    case 3: draw=p&&p!=0xf; hit=p!=0; break;
    case 4: draw=hit=p!=0; break;
    case 5: if (p) put4(va,x,p); return;
    case 6: if (p) put4(va,x,get4(va,x)^p); hit=p&&p!=0xe; break;
    case 7: draw=p!=0; hit=p&&p!=0xe; break;
    }
    if (draw) put4(va,x,p);
    if (hit&&col){ int c=get4(ca,x); if (c>coll) coll=c; put4(ca,x,spcoll&15); }
}
#define RW(a) (ram[(u16)(a)]|ram[(u16)((a)+1)]<<8)
static void paint_sprites(void){
    if (!busen || !(sprgo&1)) return;
    int count=0; cyc=0;
    static int vq,hq;
    while (sz[SCBNEXT]&0xff00){
        if (++count>4096){ fprintf(stderr,"sprite list loops\n"); break; }
        u16 p=sz[SCBADR]=sz[SCBNEXT]; int ever=0;
        spc0=ram[p]; spc1=ram[(u16)(p+1)]; spcoll=ram[(u16)(p+2)];
        sz[SCBNEXT]=RW(p+3); p+=5; cyc+=15; coll=0;
        if (spc1&4) continue;
        sz[SPRDLINE]=RW(p); sz[HPOS]=RW(p+2); sz[VPOS]=RW(p+4); p+=6; cyc+=18;
        int depth=spc1>>4&3;
        if (depth){
            sz[HSIZ]=RW(p); sz[VSIZ]=RW(p+2); p+=4; cyc+=12;
            if (depth>1){ sz[STRETCH]=RW(p); p+=2; cyc+=6; }
            if (depth>2){ sz[TILT]=RW(p); p+=2; cyc+=6; }
        }
        if (!(spc1&8)){ for (int i=0;i<8;i++){ u8 b=ram[p++]; pen[2*i]=b>>4; pen[2*i+1]=b&15; } cyc+=24; }
        int sx=(s16)sz[HOFF], sy=(s16)sz[VOFF];
        int clip=(s16)sz[HPOS]<sx||(s16)sz[HPOS]>=sx+160||(s16)sz[VPOS]<sy||(s16)sz[VPOS]>=sy+102;
        int quad=(spc1&1)?((spc1&2)?2:3):((spc1&2)?1:0);
        for (int q=0;q<4;q++,quad=(quad+1)&3){
            int hs=(quad<2)?1:-1, vs=(quad==0||quad==3)?1:-1, render=1;
            if (spc0&0x10) vs=-vs;
            if (spc0&0x20) hs=-hs;
            if (clip){
                int h=sz[HPOS], v=sz[VPOS], hm=sx+80, vm=sy+51;
                int H=(hs>0)?(h<sx+160||h>=hm):(h>=sx||h<=hm);
                int V=(vs>0)?(v<sy+102||v>=vm):(v>=sy||v<=vm);
                render=H&&V;
            }
            if (!render){
                for(;;){ u32 o=line_init(0); sz[SPRDOFF]=o; sz[SPRDLINE]+=o;
                    if (o==1) break; if (o==0){ q=4; break; } }
                continue;
            }
            int vo=(s16)sz[VPOS]-sy;
            sz[TILTACUM]=0; sz[VSIZACUM]=(vs==1)?sz[VSIZOFF]:0;
            if (q==0) vq=vs;
            if (vs!=vq) vo+=vs;
            for(;;){
                sz[VSIZACUM]+=sz[VSIZ]; int ph=sz[VSIZACUM]>>8; sz[VSIZACUM]&=0xff;
                u32 o=line_init(0); sz[SPRDOFF]=o;
                if (o==1){ sz[SPRDLINE]++; break; }
                if (o==0){ q=4; break; }
                for (int vl=0;vl<ph;vl++){
                    if (vs==1&&vo>=102) break;
                    if (vs==-1&&vo<0) break;
                    if (vo>=0&&vo<102){
                        sz[HPOS]+=(s16)sz[TILTACUM]>>8; sz[TILTACUM]&=0xff;
                        int ho=(s16)sz[HPOS]-sx, on=0, px;
                        u16 ha=sz[HSIZOFF];
                        if (q==0) hq=hs;
                        if (hs!=hq) ho+=hs;
                        line_init(vo);
                        while ((px=get_pixel())!=LEND){
                            ha+=sz[HSIZ]; int pw=ha>>8; ha&=0xff;
                            for (int i=0;i<pw;i++){
                                if (ho>=0&&ho<160){ plot(ho,px); on=ever=1; }
                                else if (on) break;
                                ho+=hs;
                            }
                        }
                    }
                    vo+=vs;
                    if (depth>1) sz[HSIZ]+=sz[STRETCH];
                    if (depth>2) sz[TILTACUM]+=sz[TILT];
                }
                if (sprsys&0x10) sz[VSIZ]+=sz[STRETCH]*ph;
                sz[SPRDLINE]+=o;
            }
        }
        u16 cd=sz[SCBADR]+sz[COLLOFF]; int ty=spc0&7;
        if (!(spcoll&0x20)&&!(sprsys&0x20)&&(ty==2||ty==3||ty==4||ty==6||ty==7)) ram[cd]=coll;
        if (sprgo&4) ram[cd]=ever?ram[cd]&0x7f:ram[cd]|0x80;
    }
    sprgo&=~1; code_gen++;
    now+=cyc;
}

/* ---------- register space ---------- */
static u8 iodir, iodat, serctl, rxdat, rxrdy; static u64 rxtime;
static u8 suzy_read(u8 r){
    if (r<0x30){ u16 w=sz[r>>1]; return (r&1)?w>>8:w; }
    switch(r){
    case 0x52:case 0x53:case 0x54:case 0x55: return mABCD>>8*(r-0x52);
    case 0x56:return mNP; case 0x57:return mNP>>8;
    case 0x60:case 0x61:case 0x62:case 0x63: return mEFGH>>8*(r-0x60);
    case 0x6c:case 0x6d:case 0x6e:case 0x6f: return mJKLM>>8*(r-0x6c);
    case 0x88: return 1;
    case 0x92: return (sprsys&0x1a)|(mathbit?0x40:0)|(last_carry?0x20:0);
    case 0xb0: if (sprsys&8) return joystick;
        return (joystick&0x0f)|(joystick&0x50)<<1|(joystick&0xa0)>>1;
    case 0xb1: return switches;
    case 0xb2: return cart_read();
    case 0xb3: if (!cart_strobe) cart_counter=(cart_counter+1)&0x7ff; return 0xff;
    }
    return 0xff;
}
static void suzy_write(u8 r,u8 v){
    if (r<0x30){ u16 *w=&sz[r>>1]; *w=(r&1)?(*w&0xff)|v<<8:v; return; }
    switch(r){
    case 0x52: SB(mABCD,0,v); v=0; /* fallthrough: writing D clears C */
    case 0x53: SB(mABCD,8,v); if (sprsys&0x80) mABCD=(mABCD&0xffff0000)|sgn(mABCD,&sCD); break;
    case 0x54: mABCD=(mABCD&0xffff)|(u32)v<<16; break;
    case 0x55: SB(mABCD,24,v); if (sprsys&0x80) mABCD=(mABCD&0xffff)|(u32)sgn(mABCD>>16,&sAB)<<16;
               math_mul(); break;
    case 0x56: mNP=v; break;
    case 0x57: mNP=(mNP&0xff)|v<<8; break;
    case 0x60: mEFGH=(mEFGH&0xffff0000)|v; break;
    case 0x61: SB(mEFGH,8,v); break;
    case 0x62: mEFGH=(mEFGH&0xffff)|(u32)v<<16; break;
    case 0x63: SB(mEFGH,24,v); math_div(); break;
    case 0x6c: mJKLM=(mJKLM&0xffff0000)|v; mathbit=0; break;
    case 0x6d: SB(mJKLM,8,v); break;
    case 0x6e: mJKLM=(mJKLM&0xffff)|(u32)v<<16; break;
    case 0x6f: SB(mJKLM,24,v); break;
    case 0x80: spc0=v; break; case 0x81: spc1=v; break; case 0x82: spcoll=v; break;
    case 0x90: busen=v&1; break;
    case 0x91: sprgo=v; break;
    case 0x92: sprsys=v; break;
    }
}
static u8 mikey_read(u8 r){
    if (r<0x20) return timer_read(r>>2,r&3);
    if (r<0x40){
        Timer *m=&t[8+(r>>3&3)]; settle(m,now);
        switch(r&7){
        case 0:return m->vol; case 1:return m->fb; case 2:return m->out; case 3:return m->lfsr;
        case 4:return m->bkup; case 5:return m->ctl; case 6:return m->cnt;
        default:return (m->lfsr>>4&0xf0)|m->last;
        }
    }
    if (r<0x44) return atten[r&3];
    if (r>=0xa0&&r<0xb0) return green[r&15];
    if (r>=0xb0&&r<0xc0) return bluered[r&15];
    switch(r){
    case 0x44:return pan; case 0x50:return stereo;
    case 0x80:case 0x81:return int_status;
    case 0x84:case 0x85:return 0;
    case 0x86:return 0x80; case 0x88:return 1;
    case 0x8b:{ u8 v=iodat&0x10;
        v|=(iodir&8)?(((iodat&8)&&rest_sig)?0:8):0;
        v|=(iodir&4)?iodat&4:0; v|=(iodir&2)?iodat&2:0; v|=(iodir&1)?iodat&1:1; return v; }
    case 0x8c:return 0xa0|((rxrdy&&now>=rxtime)?0x40:0);
    case 0x8d:rxrdy=0; return rxdat;
    }
    return 0xff;
}
FILE *audio_log;
static void mikey_write(u8 r,u8 v){
    if (audio_log && r>=0x20 && r<0x40) fprintf(audio_log,"%02X %02X\n",r-0x20,v);
    if (r<0x20){ timer_write(r>>2,r&3,v); return; }
    if (r<0x40){
        int i=8+(r>>3&3); Timer *m=&t[i];
        switch(r&7){
        case 0:m->vol=v;break; case 1:m->fb=v;break;
        case 2:m->out=v;audio_mix(now);break;
        case 3:m->lfsr=(m->lfsr&0xf00)|v;break;
        case 4:timer_write(i,0,v);break; case 5:timer_write(i,1,v);break;
        case 6:timer_write(i,2,v);break;
        case 7:m->lfsr=(m->lfsr&0xff)|(v&0xf0)<<4; m->last=v&1;break;
        }
        return;
    }
    if (r<0x44){ atten[r&3]=v; audio_mix(now); return; }
    if (r>=0xa0&&r<0xb0){ green[r&15]=v&15; return; }
    if (r>=0xb0&&r<0xc0){ bluered[r&15]=v; return; }
    switch(r){
    case 0x44:pan=v;audio_mix(now);break;
    case 0x50:stereo=v;audio_mix(now);break;
    case 0x80:int_status&=~v; irq_line=int_status!=0; break;
    case 0x81:int_status|=v; irq_line=int_status!=0; break;
    case 0x87:cart_set_strobe(v&1); if(!(v&2)) halted=2; break;
    case 0x8a:iodir=v;break;
    case 0x8b:iodat=v; cart_data=v>>1&1; break;
    case 0x8c:serctl=v;break;
    case 0x8d:rxdat=v; rxrdy=1; rxtime=now+11*16*16; break; /* the port hears itself */
    case 0x91:paint_sprites(); break;
    case 0x92:dispctl=v;break;
    case 0x94:dispadr=(dispadr&0xff00)|v;break;
    case 0x95:dispadr=(dispadr&0xff)|v<<8;break;
    }
}
u8 io_read(u16 a){
    if (a<0xfd00){ if(!(mapctl&1)){ now+=5; return suzy_read(a); } return ram[a]; }
    if (a<0xfe00){ if(!(mapctl&2)){ if (now>=next_event) hw_sync(); return mikey_read(a); } return ram[a]; }
    if (a==0xfff9) return mapctl;
    return ram[a];
}
void io_write(u16 a,u8 v){
    if (a<0xfd00 && !(mapctl&1)){ suzy_write(a,v); return; }
    if (a>=0xfd00 && a<0xfe00 && !(mapctl&2)){ if (now>=next_event) hw_sync(); mikey_write(a,v); return; }
    if (a==0xfff9){ mapctl=v&15; return; }
    if (codemap[a]&&ram[a]!=v){ code_gen++; code_wr=a; }
    ram[a]=v;
}

int hw_init(const u8 *rom,size_t len){
    if (len>=64 && !memcmp(rom,"LYNX",4)){ rom+=64; len-=64; }
    if (len!=0x20000) return -1;
    memcpy(cart,rom,len);
    memset(ram,0,sizeof ram); memset(t,0,sizeof t);
    now=0; mapctl=0; S=0xff; fI=1; sz[HSIZOFF]=sz[VSIZOFF]=0x7f; busen=1;
    t[0].bkup=t[0].cnt=0x9e; t[0].ctl=0x18; t[2].bkup=t[2].cnt=0x68; t[2].ctl=0x1f; line=0x68;
    dispctl=0x09; pan=0; stereo=0;
    load_file(0); PC=load_file(1); code_gen++;
    return 0;
}
static void take_irq(void){
    ram[0x100|S--]=PC>>8; ram[0x100|S--]=PC;
    ram[0x100|S--]=fN<<7|fV<<6|0x20|fD<<3|fI<<2|fZ<<1|fC;
    fI=1; fD=0; PC=ram[0xfffe]|ram[0xffff]<<8; now+=7*5;
}
void run_frame(void){
    u64 limit=now+16000000/20;      /* never hang if the program stops the display timer */
    frame_done=0;
    while (!frame_done && !halted && now<limit){
        if (now>=next_event) hw_sync();
        if (irq_line && !fI) take_irq();
        if (PC>=0xFE00 && !(mapctl&4)) hw_native_rom(); else step_block();
    }
    audio_run(now);
}
