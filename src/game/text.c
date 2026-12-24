/* Text, digits and the score panel. */
#include "state.h"
#include "game.h"
#define TEXT_PTR 0x13                      /* next text line */
#define TEXT_Y   VAR(0x17)
#define GLYPHS   0x4630
#define LINE_BUF 0x1757                    /* sprite data of one text line */

/* 7A96: write characters into a 1-bit sprite, eight pixels per character, padding with blanks */
void render_text(u16 text,u16 sprite){
    u8 width=ram[sprite];
    for (u8 left=width-1; ram[text]||left; left--){
        u8 c=ram[text];
        u16 glyph=GLYPHS, at=++sprite;
        if (c) { glyph+=(c-1)*7; text++; }
        for (int y=6;y>=0;y--) { ram[at]=ram[glyph+y]; at+=width; }
    }
}

/* 32C3 */
static void show_number(u16 v,int field){
    for (int i=0;i<3;i++){ u8 d=2; while (v>=ram[0x333A+i]) { v-=ram[0x333A+i]; d++; } ram[0x3308+i]=d; }
    render_text(0x3308,ram[0x330C+field]|ram[0x330F+field]<<8);
}
void draw_chip_count(void){ show_number(chips_lo|chips_hi<<8,0); }      /* 32BD */
void draw_level_number(void){ show_number((u8)(level+1),1); }           /* 3312 */
void draw_time(void){                                                   /* 331B */
    if (time_lo|time_hi) { show_number(time_lo|time_hi<<8,2); return; }
    ram[0x3308]=ram[0x3309]=ram[0x330A]=0x2C;                           /* "---" */
    render_text(0x3308,ram[0x330E]|ram[0x3311]<<8);
}

/* 3233, 3270 */
static void score_line(u32 v,int line){
    for (int i=0;i<7;i++){
        u32 p=ram[0x32A8+i]|ram[0x32AF+i]<<8|ram[0x32B6+i]<<16; u8 d=2;
        while (v>=p) { v-=p; d++; }
        ram[0x3298+i]=d;
    }
    u16 to=ram[0x32A0+line]|ram[0x32A4+line]<<8, from=0x3298+ram[0x3294+line];
    do ram[to++]=ram[from]; while (ram[from++]);
}
/* 346B: time x 10, level bonus shrinking with every attempt, at least 500 */
void show_score(void){
    u16 time_bonus=(time_lo|time_hi<<8)*10;
    score_line(time_bonus,0);
    int tries=VAR(0x46)<5?VAR(0x46):5;
    u32 bonus=(u32)(ram[0x352B+tries]|ram[0x3531+tries]<<8)*(u8)(level+1);
    if (bonus<500) bonus=500;
    score_line(bonus,1);
    bonus+=time_bonus; score_line(bonus,2);
    VAR(0x61)=(u8)bonus; VAR(0x62)=bonus>>8; VAR(0x63)=bonus>>16;
    u32 total=(VAR(0x64)|VAR(0x65)<<8|VAR(0x66)<<16)+bonus;
    VAR(0x64)=(u8)total; VAR(0x65)=total>>8; VAR(0x66)=total>>16;
    score_line(total&0xFFFFFF,3);
}

/* 3950, 3540: colours are pen numbers inside the text sprites */
void set_text_colors(u8 body,u8 last){
    ram[0x47C6]=ram[0x47D6]=ram[0x47E6]=ram[0x47F6]=body; ram[0x4806]=last;
}
void set_message_color(u8 c){ ram[0x47C5]=ram[0x47D5]=ram[0x47E5]=ram[0x47F5]=ram[0x4805]=c; }

/* 3960: empty sprites for the numbers, then the four captions */
void init_panel(void){
    for (int i=7;i>=0;i--){
        u16 sprite=ram[0x3991+i]|ram[0x3999+i]<<8, p=sprite; u8 w=ram[0x39A1+i];
        for (int y=0;y<7;y++) { ram[p]=w; p+=w; }
        ram[p]=0;
        if (i<4) render_text(ram[0x39A9+i]|ram[0x39AD+i]<<8,sprite);
    }
}

/* 33AD: message 0 depends on how often this level was tried */
void select_text(u8 n){
    TEXT_Y=ram[0x33D9+n];
    if (n) { SETW(TEXT_PTR,ram[0x33C1+n]|ram[0x33CD+n]<<8); return; }
    if (obj_state[0]) remove_object(0);
    int i=0; u8 tries=VAR(0x46)-1;
    while (i<4 && tries>=ram[0x3411+i]) i++;
    SETW(TEXT_PTR,ram[0x3407+i]|ram[0x340C+i]<<8);
}
/* ---------- other languages ----------
   Codes from 0x80 on are letters with an accent: the original letter squeezed to five rows
   under a one-row accent. */
static const struct { unsigned short c; char base; u8 mark; } accents[]={
    {0xC4,'A',0x66},{0xD6,'O',0x66},{0xDC,'U',0x66},{0xCB,'E',0x66},{0xCF,'I',0x66},
    {0xC1,'A',0x0C},{0xC9,'E',0x0C},{0xCD,'I',0x0C},{0xD3,'O',0x0C},{0xDA,'U',0x0C},
    {0xC0,'A',0x60},{0xC8,'E',0x60},{0xCC,'I',0x60},{0xD2,'O',0x60},{0xD9,'U',0x60},
    {0xC2,'A',0x18},{0xCA,'E',0x18},{0xCE,'I',0x18},{0xD4,'O',0x18},{0xDB,'U',0x18},
    {0xD1,'N',0x36},{0xC7,'C',0},{0xBF,'?',1},{0xA1,'!',1}};
#define N_ACCENT ((int)(sizeof accents/sizeof *accents))
static u8 plain_code(char c){
    static const char punct[]="!\"'(),-.:;?";
    if (c>='A'&&c<='Z') return c-'A'+0x0C; if (c>='0'&&c<='9') return c-'0'+2;
    for (int i=0;punct[i];i++) if (punct[i]==c) return 0x26+i;
    return 1;                              /* blank */
}
/* the seven rows of a letter, top first */
void letter_rows(u8 c,u8 *r){
    if (c<0x80) { for (int y=0;y<7;y++) r[y]=c?ram[GLYPHS+(c-1)*7+6-y]:0; return; }
    int k=c-0x80; u8 b[7]; if (k>=N_ACCENT) { for (int y=0;y<7;y++) r[y]=0; return; }
    letter_rows(plain_code(accents[k].base),b);
    if (accents[k].mark==1) { for (int y=0;y<7;y++) r[y]=b[6-y]; return; }                  /* upside down */
    static const u8 keep[5]={0,2,3,4,6}; int top=accents[k].mark?2:0;
    r[0]=accents[k].mark; r[1]=0; for (int y=0;y<5;y++) r[top+y]=b[keep[y]];
    if (!top) { r[5]=0x18; r[6]=0x30; }                                                    /* cedilla */
}
int text_codes(const char *s,u8 *out,int max){
    int n=0; const u8 *p=(const u8*)s;
    while (*p && *p!='|' && n<max){
        if (*p<0x80) { out[n++]=plain_code(*p++); continue; }
        int c=(*p&31)<<6|(p[1]&63); p+=2; u8 v=1; for (int i=0;i<N_ACCENT;i++) if (accents[i].c==c) v=0x80+i;
        out[n++]=v;
    }
    out[n]=0; return n;
}
/* the unsqueezed letter; returns its accent: 0 none, 1 turned upside down, 2 cedilla, else the row above */
int letter_parts(u8 c,u8 *r){
    if (c<0x80 || c-0x80>=N_ACCENT) { letter_rows(c,r); return 0; }
    int m=accents[c-0x80].mark; if (m==1) { letter_rows(c,r); return 1; }
    letter_rows(plain_code(accents[c-0x80].base),r); return m?m:2;
}
/* accents = 1: only the marks, on the last but one row of a line of their own */
static void render_codes(const u8 *text,u16 sprite,int marks){
    u8 width=ram[sprite], r[7];
    for (u8 left=width-1; *text||left; left--){
        int m=letter_parts(*text?*text++:1,r); if (m==2) letter_rows(text[-1],r);
        if (marks) { for (int y=0;y<7;y++) r[y]=0; if (m>2) r[5]=m; }
        u16 at=++sprite; for (int y=0;y<7;y++) { ram[at]=r[y]; at+=width; }
    }
}
static void show_line(const u8 *codes,int len){
    text_shown(codes,TEXT_Y);
    int marks=0; for (const u8 *c=codes;*c;c++) marks|=*c>=0x80;
    for (int k=marks;k>=0;k--){
        render_codes(codes,LINE_BUF,k);
        blit_x=(u8)(len*4); blit_y=TEXT_Y+7*k;     /* centred */
        draw(0x47B7);
    }
    TEXT_Y-=12;
}
/* where a word of a translated line begins and ends on the screen; used for the cursor */
int text_width_of(u16 text,int line,int word,int *from){
    const char *s=translated(text); u8 c[64]; if (!s) return 0;
    while (line--) { while (*s&&*s!='|') s++; if (!*s++) return 0; }
    int n=text_codes(s,c,20), i=0;
    for (;;) { while (i<n&&c[i]==1) i++; int b=i; while (i<n&&c[i]!=1) i++; if (b==i) return 0; if (!word--) { *from=80-n*4+b*8; return (i-b)*8; } }
}
/* 3627 */
void text_line(void){
    u16 t=W(TEXT_PTR); u8 len=0, c[64]; while (ram[(u16)(t+len)]) { if (len<63) c[len]=ram[(u16)(t+len)]; len++; }
    c[len<63?len:63]=0; const char *other=translated(t); int n=other?text_codes(other,c,20):len;
    show_line(c,n);
    SETW(TEXT_PTR,t+len+1);
}
/* 3619 */
void text_block(void){
    const char *s=translated(W(TEXT_PTR));
    if (s) for (u8 c[64];;){
        int n=text_codes(s,c,20); show_line(c,n); if (TEXT_Y<0x4B) return;
        while (*s&&*s!='|') s++;
        if (!*s++) return;
    }
    while (ram[W(TEXT_PTR)]) { text_line(); if (TEXT_Y<0x4B) break; }
}
