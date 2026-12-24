/* Reconstructed game rules of Chip's Challenge (Lynx).
   Comments give the address of the original routine. */
#include "state.h"
#include "game.h"

#define DIR(o)   (obj_state[o]&3)
#define KIND(o)  (obj_state[o]&OBJ_TYPE)
#define ALIGNED(o) (!((obj_x[o]|obj_y[o])&7))
static u16 cur(void){ return cur_lo|cur_hi<<8; }
static u16 dst(void){ return dst_lo|dst_hi<<8; }
static void set_cur(u16 a){ cur_lo=(u8)a; cur_hi=a>>8; }
static void set_dst(u16 a){ dst_lo=(u8)a; dst_hi=a>>8; }
static u8 with_dir(u8 state,u8 dir){ return (state&~3)|(dir&3); }

/* 3BDC */
u8 rng(void){
    u8 s=rng_lo, t=(s>>2)-s-!(s>>1&1), top=rng_hi>>7;
    rng_hi=rng_hi<<1|(t&1);
    rng_lo=s>>1|top<<7;
    return rng_lo^rng_hi;
}

/* 1D3C, 1D08: every level gets four letters from the generator */
static u8 random_letter(void){
    u8 v; do v=rng()&0x1F; while (v>=26);
    return v+0x0C;
}
void make_passwords(void){
    rng_lo=rng_hi=0;
    u8 n=0;
    do { for (int k=0;k<4;k++) password[k<<8|n]=random_letter(); } while (--n);
    password[0x61]=random_letter();           /* three words replaced by hand */
    password[0x6A]=random_letter();
    password[0x71]=random_letter();
}

/* 3DDB */
void cell_of(u8 o){ set_cur(MAP + (obj_y[o]>>3)*32 + (obj_x[o]>>3)); }

/* 41B4 */
void follow_link(u8 o){
    cell_of(o);
    u16 i=cur()&0x3FF;
    cur_lo=ram[LINK_LO+i]; cur_hi=ram[LINK_HI+i];
}

/* 1D5A */
int is_dead(u8 o){ return !obj_state[o] || (obj_state[o]&OBJ_DYING); }

/* 41EA */
static void note_death(u8 o){ if (o==0) death_cause=2; }
/* 417E */
static void chip_sfx(u8 o,u8 id){ if (o==0) sfx(id); }

/* 402F: "oof" once per run-up, never while held in a trap */
static void bump_sound(u8 o,int blocked){
    if (o || obj_under[0]==T_TRAP) return;
    if (!blocked) VAR(0x37)=0;
    else if (!VAR(0x37)) { VAR(0x37)=8; sfx(SFX_BUMP); }
}

/* 3EA8, 3EBE: Chip and a creature met */
static void kill_chip(u8 creature){
    obj_state[0]=obj_state[creature]=DEAD_CHIP;
    death_cause=2; sfx(SFX_DEATH);
}

/* 3F22 */
static int push_block(u8 b){
    u16 target=dst(); int ok=0;
    pushed=1;
    if (ALIGNED(b) && obj_under[b]!=T_CLONER){
        obj_state[b]=with_dir(obj_state[b],DIR(0))|OBJ_MOVING;
        if (!try_move(b)){
            sfx(SFX_PUSH);
            if (probing==0 || (probing&0x80)) { update_object(b); ok=1; }
        }
    }
    cell_of(0); set_dst(target);
    return !ok;
}

/* 3EE9: doors and walls that react to being touched */
static int touch_special(u8 o,u8 tile){
    if (o) return 1;
    int real = !probing || (probing&0x80);
    if (!real) return 1;
    u8 door=tile-T_DOOR0;
    if (door<4){
        if (!keys[door]) return 1;
        if (!(probing&0x80) && door!=3) keys[door]--;   /* the last kind is never used up */
        return 0;
    }
    if (tile==T_HIDDEN_WALL3 || tile==T_HIDDEN_WALL1) ram[dst()]=T_WALL;
    return 1;
}

/* 3E32 */
int try_move(u8 o){
    static const s8 step[4]={-32,1,32,-1};
    for(;;){
        cell_of(o);
        if (obj_state[o]&OBJ_DYING) return 1;
        u8 who=block_mask[obj_state[o]&0x7F];
        if (tile_flags[obj_under[o]]&who&0x0F) return 1;
        set_dst(cur()+step[DIR(o)]);
        u8 c=ram[dst()];
        if (!(c&0x80)){
            if (tile_flags[c]&0x80) return touch_special(o,c);
            return (tile_block[c]&who)!=0;
        }
        u8 b=c&0x7F;                          /* occupied */
        if (tile_block[obj_under[b]]&who) return 1;
        if (o==0){
            if (obj_state[b]&OBJ_DYING) return 1;
            if (KIND(b)==TYPE(BLOCK)) return push_block(b);
            if (KIND(b)==TYPE(CHIP)) return 0;
            kill_chip(b); return 1;
        }
        if (!(obj_state[b]&OBJ_DYING)){
            if (b==0) kill_chip(o);
            return 1;
        }
        ram[dst()]=obj_under[b]; obj_state[b]=0;   /* clear away a corpse and look again */
    }
}

/* 4052 */
static void advance(u8 o){
    if (obj_state[o]&OBJ_DYING) return;
    u8 i=DIR(o)+type_speed[(obj_state[o]&0x7F)>>2];
    obj_y[o]+=step_delta[i]; obj_x[o]+=step_delta[i+1];
}

/* 3F9A */
void update_object(u8 o){
    u8 s=obj_state[o];
    if (!s) return;
    if (!(s&OBJ_MOVING)) { enter_tile(o,0); return; }
    if (s&OBJ_DYING) return;
    if (ALIGNED(o)){
        int blocked=try_move(o);
        bump_sound(o,blocked);
        if (blocked){
            if (is_dead(o)) return;
            if ((o==0 && has_skates) || !(tile_flags[obj_under[o]]&0x20)) { enter_tile(o,0); return; }
            obj_state[o]^=2;                   /* bounce back on ice */
            enter_tile(o,1); return;
        }
        ram[cur()]=obj_under[o];
        obj_under[o]=ram[dst()];
        ram[dst()]=o|0x80;
    }
    if (obj_state[o]){
        advance(o);
        u8 f=tile_flags[obj_under[o]];
        if (f&0x40){                           /* sliding is twice as fast */
            int immune = o==0 && ((f&0x20) ? has_skates : has_suction);
            if (!immune) advance(o);
        }
    }
    if (ALIGNED(o)) { cell_of(o); enter_tile(o,1); }
}

/* ---------- what a tile does to the object on it ---------- */
/* 44EE */ static void stop(u8 o){ obj_state[o]&=~OBJ_MOVING; }
/* 44E9 */ static void take(u8 o){ obj_under[o]=T_FLOOR; stop(o); }

/* 44FB, 451C: returns 0 if Chip's boots cancel the slide */
static int slides(u8 o,int arrived,u8 boots){
    if (arrived && boots) chip_sfx(o,SFX_BOOTSTEP);
    if (o==0 && boots) { stop(0); return 0; }
    return 1;
}
/* 4409, 4447, 4428, 4466 */
static void ice_corner(u8 o,int arrived,u16 table){
    if (!slides(o,arrived,has_skates)) return;
    obj_state[o]=with_dir(obj_state[o],ram[table+DIR(o)]);
    chip_sfx(o,SFX_SPLASH);
}
/* 4485 ... 44CF */
static void force_floor(u8 o,int arrived,int dir){
    if (!slides(o,arrived,has_suction)) return;
    if (dir<0) dir=random_floor=(random_floor+1)&3;
    obj_state[o]=KIND(o)|OBJ_MOVING|dir;
}
/* 42A8 */
static void fire(u8 o,int arrived){
    if (!arrived) { stop(o); return; }
    if (o ? KIND(o)==TYPE(FIREBALL)||KIND(o)==TYPE(BLOCK) : has_fireboots){
        chip_sfx(o,SFX_FIREWALK); stop(o); return;
    }
    obj_state[o]=OBJ_DYING; note_death(o); chip_sfx(o,SFX_DEATH);
}
/* 42D7 */
static void water(u8 o,int arrived){
    VAR(0x4329)=!arrived;
    if (o ? KIND(o)==TYPE(GLIDER) : has_flippers){
        if (arrived) chip_sfx(o,SFX_SWIM);
        stop(o); return;
    }
    int block = o && KIND(o)==TYPE(BLOCK);
    if (block) { cell_of(o); obj_under[o]=T_DIRT; }    /* a sunk block becomes dirt */
    obj_state[o]=DEAD_SPLASH; note_death(o); sfx(SFX_SPLASH);
}
/* 43B0: try exits one after the other until one is free */
static void teleport(u8 o,int arrived){
    if (arrived) chip_sfx(o,SFX_EXIT);
    u8 x0=obj_x[o], y0=obj_y[o];
    do {
        do {
            cell_of(o); ram[cur()]=obj_under[o];
            follow_link(o); obj_x[o]=cur_lo; obj_y[o]=cur_hi;
            cell_of(o);
        } while (ram[cur()]!=T_TELEPORT);
        obj_under[o]=T_TELEPORT; ram[cur()]=o|0x80;
        probing=0x80; int blocked=try_move(o); probing=0;
        if (!blocked || is_dead(o)) return;
    } while (obj_x[o]!=x0 || obj_y[o]!=y0);
    stop(o);
}
/* 4191 */
static void brown_button(u8 o,int arrived){
    if (arrived) sfx(SFX_CLICK);
    follow_link(o);
    u8 c=ram[cur()];
    if (c&0x80) { tile_flags[T_TRAP]=0; update_object(c&0x7F); tile_flags[T_TRAP]=0x0F; }
    stop(o);
}
/* 410B */
static void red_button(u8 o,int arrived){
    if (arrived){
        follow_link(o);
        u16 cell=cur(); u8 c=ram[cell];
        if (c&0x80){
            u8 b=c&0x7F, st=obj_state[b], x=obj_x[b], y=obj_y[b], un=obj_under[b];
            tile_flags[T_CLONER]=0; update_object(b); tile_flags[T_CLONER]=0x0F;
            set_cur(cell); stop(o);
            if (ram[cell]&0x80) return;        /* it could not leave */
            for (int i=1;i<MAX_OBJ;i++) if (!obj_state[i]){
                obj_state[i]=st; obj_x[i]=x; obj_y[i]=y; obj_under[i]=un;
                ram[cell]=i|0x80; sfx(SFX_DOOR); break;
            }
            return;
        }
    }
    stop(o);
}
/* 4363 ... 4396 */
static void boots(u8 o,u8 *flag){
    if (o) { stop(o); return; }
    *flag=1; sfx(SFX_CLICK); take(o);
}

/* 4081 */
void enter_tile(u8 o,int arrived){
    if (obj_state[o]&OBJ_DYING || obj_under[o]&0x80) return;
    switch (obj_under[o]){
    case T_ICE:            slides(o,arrived,has_skates); break;
    case T_DOOR0: case T_DOOR1: case T_DOOR2: case T_DOOR3:
    case T_SOCKET:         chip_sfx(o,SFX_DOOR); /* fall through */
    case T_DIRT: case T_FAKE_WALL: chip_sfx(o,SFX_CLEAR); take(o); break;
    case T_FORCE_N:        force_floor(o,arrived,DIR_N); break;
    case T_FORCE_E:        force_floor(o,arrived,DIR_E); break;
    case T_FORCE_S:        force_floor(o,arrived,DIR_S); break;
    case T_FORCE_W:        force_floor(o,arrived,DIR_W); break;
    case T_FORCE_RANDOM:   force_floor(o,arrived,-1); break;
    case T_ICE_CORNER1:    ice_corner(o,arrived,0x4424); break;
    case T_ICE_CORNER2:    ice_corner(o,arrived,0x4462); break;
    case T_ICE_CORNER3:    ice_corner(o,arrived,0x4443); break;
    case T_ICE_CORNER4:    ice_corner(o,arrived,0x4481); break;
    case T_TELEPORT:       teleport(o,arrived); break;
    case T_ICE_SKATES:     boots(o,&has_skates); break;
    case T_FIRE_BOOTS:     boots(o,&has_fireboots); break;
    case T_FLIPPERS:       boots(o,&has_flippers); break;
    case T_SUCTION_BOOTS:                      /* force floors may now be left in any direction */
        if (!o) for (int i=0;i<4;i++) tile_flags[T_FORCE_N+i]=0x40;
        boots(o,&has_suction); break;
    case T_FIRE:           fire(o,arrived); break;
    case T_WATER:          water(o,arrived); break;
    case T_THIEF:          if (arrived) { reset_boots(); chip_sfx(o,SFX_THIEF); } stop(o); break;
    case T_POPUP_WALL:     obj_under[0]=T_WALL; chip_sfx(o,SFX_POPUP); stop(o); break;
    case T_GREEN_BUTTON:   if (arrived) { swap_toggle_walls(); sfx(SFX_CLICK); } stop(o); break;
    case T_BLUE_BUTTON:    if (arrived) { sfx(SFX_CLICK); tank_phase^=1; } stop(o); break;
    case T_KEY1:           if (!o) { sfx(SFX_CLICK); keys[1]++; } take(o); break; /* creatures destroy it */
    case T_KEY0: case T_KEY2: case T_KEY3:
        if (o) { stop(o); break; }
        sfx(SFX_CLICK); keys[obj_under[0]-T_KEY0]++; take(o); break;
    case T_COMPUTER_CHIP: case T_EXTRA_CHIP:
        if (!arrived) { stop(o); break; }
        chip_sfx(o,SFX_CLICK);
        if (chips_lo|chips_hi) { if (!chips_lo) chips_hi--; chips_lo--; draw_chip_count(); }
        take(o); break;
    case T_EXIT:
        if (!o && !level_done) { level_done=1; sfx(SFX_EXIT); }
        stop(o); break;
    case T_BOMB:
        if (!arrived) { stop(o); break; }
        sfx(SFX_DEATH); obj_state[o]=OBJ_DYING; note_death(o); obj_under[o]=T_FLOOR; break;
    case T_TRAP: case T_CLONER: if (arrived) sfx(SFX_BUMP); break;
    case T_BROWN_BUTTON:   brown_button(o,arrived); break;
    case T_RED_BUTTON:     red_button(o,arrived); break;
    default:               stop(o); break;
    }
}

/* 432A */
void remove_object(u8 o){
    u16 saved=cur();
    cell_of(o);
    if (!(obj_under[o]&0x80)){
        /* Look in this cell, the one to the right and the one below. The original
           searched forever (game freeze) if the object was in none of them. */
        static const u8 near[3]={0,1,32};
        for (int i=0;i<3;i++){
            u16 a=cur()+near[i];
            if (ram[a]==(o|0x80)) { ram[a]=obj_under[o]; break; }
        }
        obj_state[o]=0; obj_under[o]=0;
    }
    set_cur(saved);
}

/* 3D5B */
void reset_boots(void){
    has_skates=has_suction=has_fireboots=has_flippers=0;
    for (int i=0;i<4;i++) tile_flags[T_FORCE_N+i]=ram[0x3D6F+i];
}
/* 4281 */
void swap_toggle_walls(void){
    u8 t=tile_block[T_TOGGLE_OPEN]; tile_block[T_TOGGLE_OPEN]=tile_block[T_TOGGLE_CLOSED]; tile_block[T_TOGGLE_CLOSED]=t;
}

/* ---------- creatures choose a direction ---------- */
/* 3D0B: try turns relative to the current heading; 4 = random, bit 7 = give up */
static void follow_order(u8 o,u8 i){
    for (; !(turn_order[i]&0x80); i++){
        u8 t=turn_order[i]; if (t==4) t=rng()&3;
        obj_state[o]=with_dir(obj_state[o],obj_state[o]+t)|OBJ_MOVING;
        if (!try_move(o) || is_dead(o)) return;
    }
}
/* 3C89: chase Chip, larger distance first */
static void teeth_ai(u8 o){
    if (!(turn&4)) return;
    u8 west=obj_x[o]>=obj_x[0], north=obj_y[o]>=obj_y[0];
    u8 dx=west?obj_x[o]-obj_x[0]:obj_x[0]-obj_x[o], dy=north?obj_y[o]-obj_y[0]:obj_y[0]-obj_y[o];
    u8 h=OBJ_MOVING|TYPE(TEETH)|(west?DIR_W:DIR_E), v=OBJ_MOVING|TYPE(TEETH)|(north?DIR_N:DIR_S);
    u8 first=dy>=dx?v:h, second=dy>=dx?h:v, rest=dy>=dx?dx:dy;
    obj_state[o]=first;
    if (!try_move(o) || is_dead(o) || !rest) return;
    obj_state[o]=second;
}
/* 1D6D */
static void chip_control(void){
    if (!obj_state[0] || obj_under[0]==T_TELEPORT) return;
    probing=1;
    if (!has_skates && (tile_flags[obj_under[0]]&0x20)) return;
    if (!ALIGNED(0)) return;
    if (last_move&obj_state[0]&OBJ_MOVING) { last_move=0; return; }
    u8 held=pad();
    pushed=0; pad_left=held&0xF0;
    if (!pad_left) { bump_sound(0,0); return; }
    u8 fresh=(held^pad_prev)&pad_left; pad_prev=held;
    if (fresh) pad_newest=fresh;
    if (!(obj_state[0]=pad_to_state[pad_newest>>4])) return;
    while (pad_left){                          /* newest direction first, then any other held one */
        u8 d=DIR(0);
        if (pad_left&pad_bit[d]){
            pad_left^=pad_bit[d];
            obj_state[0]=d|OBJ_MOVING|TYPE(CHIP);
            if (!try_move(0)) { if (obj_state[0]) last_move=obj_state[0]; return; }
            if (is_dead(0)) return;
            pushed=1;
        }
        if (pad_left) obj_state[0]++;
    }
    last_move=obj_state[0]=DIR(0)|OBJ_MOVING|TYPE(CHIP);
}
/* 3BEC */
void choose_moves(void){
    turn++; probing=1;
    for (int o=MAX_OBJ-1;o>=0;o--){
        u8 s=obj_state[o];
        if (o && (!s || (s&OBJ_MOVING))) continue;
        if (s&OBJ_DYING){
            if ((turn&1) && !(obj_state[o]=death_next[s&0x3F])) remove_object(o);
            continue;
        }
        if (!ALIGNED(o)) continue;
        switch ((s&OBJ_TYPE)>>2){
        case CHIP:       chip_control(); break;
        case BUG:        follow_order(o,0x00); break;
        case PARAMECIUM: follow_order(o,0x05); break;
        case GLIDER:     follow_order(o,0x0A); break;
        case FIREBALL:   follow_order(o,0x0F); break;
        case BALL:       follow_order(o,0x14); break;
        case TANK:       follow_order(o,tank_phase==2?0x15:0x17); break;
        case WALKER:     follow_order(o,0x19); break;
        case BLOB:       obj_state[o]=with_dir(s,rng()^turn)|OBJ_MOVING; break;
        case TEETH:      teeth_ai(o); break;
        }
    }
}
/* 3F8F */
void move_objects(void){ probing=0; for (int o=MAX_OBJ-1;o>=0;o--) update_object(o); }

/* 3B9E */
void run_clock(void){
    if (try_timer && !--try_timer && skip_counter) skip_counter--;
    if (!(time_lo|time_hi) || --time_div) return;
    time_div=20;
    if (!time_lo) time_hi--;
    time_lo--;
    if (!(time_lo|time_hi)) { obj_state[0]=DEAD_CHIP; death_cause=1; }
}

/* 3B39: looping sounds while sliding */
static void loop_sound(int on,int idle,u8 id,u8 *active,u8 *channel){
    if (on){ if (!*active){ int c=sfx_channel(id); if (c>=0) { *channel=c; *active=1; } } }
    else if (idle && *active) { stop_channel(*channel); *active=0; }
}
void slide_sounds(void){
    int quiet=VAR(0x51)!=0; u8 f=tile_flags[obj_under[0]];
    int ice=!quiet&&!has_skates&&(f&0x20), force=!quiet&&!has_suction&&(f&0x60)==0x40;
    loop_sound(ice,   quiet||!has_skates, SFX_ICE,  &VAR(0x33),&VAR(0x34));
    loop_sound(force, quiet||!has_suction,SFX_FORCE,&VAR(0x35),&VAR(0x36));
}

/* ---------- level start ---------- */
/* 45A5: connect buttons with the next trap / cloner, teleports with the previous one */
static void link_cell(u16 c){
    static const u8 from[3]={T_BROWN_BUTTON,T_RED_BUTTON,T_TELEPORT}, to[3]={T_TRAP,T_CLONER,T_TELEPORT};
    int k=2; while (k>=0 && ram[MAP+c]!=from[k]) k--;
    if (k<0) return;
    u16 p=c;
    do p=(p+(k==2?-1:1))&0x3FF; while (ram[MAP+p]!=to[k]);
    if (k==2) { ram[LINK_LO+c]=(u8)(p<<3); ram[LINK_HI+c]=p>>5<<3; }      /* pixel position */
    else      { ram[LINK_LO+c]=(u8)p; ram[LINK_HI+c]=(MAP+p)>>8; }        /* map address */
}
/* 2E23 */
void place_objects(void){
    for (int o=MAX_OBJ-1;o>=0;o--) if (obj_state[o]){
        cell_of(o);
        u8 t=ram[cur()];
        if (t==T_TRAP) obj_state[o]|=OBJ_MOVING;
        obj_under[o]=t; ram[cur()]=o|0x80;
    }
    obj_state[0]=with_dir(obj_state[0],DIR_S);
}
/* 4548 */
void start_level(void){
    for (u16 c=0;c<0x400;c++) link_cell(c);
    keys[0]=keys[1]=keys[2]=keys[3]=0;
    chip_gone=death_cause=tank_phase=chips_lo=chips_hi=level_done=0;
    if (tile_block[T_TOGGLE_OPEN]) swap_toggle_walls();
    tile_block[T_SOCKET]=0x1F;
    for (u16 c=0;c<0x400;c++) if (ram[MAP+c]==T_COMPUTER_CHIP) if (!++chips_lo) chips_hi++;
    scroll_x=scroll_y=0;
    place_objects();
}
