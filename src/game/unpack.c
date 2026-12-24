/* Cartridge files: directory lookup and byte-pair decompression. */
#include "state.h"
#include "game.h"

static u32 cart_pos;
static u8 get(void){ return cart_byte(cart_pos++); }

/* 1BDE, 1AAA: entry = page, offset (2), flags, load address (2), length (2) */
static u32 file_pos(int n,u16 *addr,u16 *len){
    u32 e=512+n*8;
    if (addr) *addr=cart_byte(e+4)|cart_byte(e+5)<<8;
    if (len)  *len =cart_byte(e+6)|cart_byte(e+7)<<8;
    return cart_byte(e)*512+cart_byte(e+1)+cart_byte(e+2)*256;
}
void load_raw(int n){
    u16 a,len; cart_pos=file_pos(n,&a,&len);
    while (len--) ram[a++]=get();
}
/* 1981: each block carries pairs (code -> left, right); a code may only expand
   into pairs that were defined before it */
u16 load_packed(int n,u16 dst){
    static u8 *const left=ram+0x400, *const right=ram+0x500, *const code=ram+0x600, *const head=ram+0x700, *const next=ram+0x800;
    cart_pos=file_pos(n,0,0);
    u8 more;
    do {
        for (int i=0;i<256;i++) head[i]=0;
        u8 pairs=get(); more=get(); u8 lo=get(); u16 count=lo|get()<<8;
        for (int i=1;i<=pairs;i++){
            u8 c=code[i]=get();
            next[i]=head[c]; head[c]=i; left[i]=get(); right[i]=get();
        }
        while (count--){
            u8 pending[256]; int n=0, limit=256; u8 c=get();
            for(;;){
                int p=head[c];
                while (p && p>=limit) p=next[p];
                if (p) { pending[n++]=p; c=left[p]; limit=p; continue; }
                ram[dst++]=c;
                if (!n) break;
                limit=pending[--n]; c=right[limit];
            }
        }
    } while (more);
    return dst;
}
