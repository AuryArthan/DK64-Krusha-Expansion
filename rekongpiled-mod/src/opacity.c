#include "modding.h"
#include "campaign-worlds.h"

typedef unsigned char u8;
typedef unsigned int u32;
extern u8 *character_change_array, cc_player_index, current_character_index[];
extern u8 D_global_asm_807FC950[];
extern int current_map, adventure(void);
#define FIELD(t,p,n) (*(t*)((u8*)(p)+(n)))

// The stock single-prop opacity function has no side effects beyond its two
// output arguments. Keep DK64's distance fade and original non-owner cap.
RECOMP_PATCH void func_global_asm_806392BC(short type,u8 *opaque,short *alpha){
    int owner=0, ghost=0;
    u8 *player;
    switch(type){
        case 2: case 4: case 6: case 7:
            if((type==7?kasplat_area(current_map):silver_area(current_map))<0 || !adventure())return;
            owner=7;break;
        case 0x0d: case 0x1d: case 0x2b:owner=2;break;
        case 0x0a: case 0x24: case 0x208:owner=3;break;
        case 0x1e: case 0x23: case 0x205:owner=4;break;
        case 0x16: case 0x1c: case 0x207:owner=5;break;
        case 0x1f: case 0x27: case 0x206:owner=6;break;
        case 0x11: case 0x8f:{
            int private_ammo=cc_player_index==0 && current_character_index[0]==5 && adventure();
            int required=type==0x11 && !private_ammo?3:1;
            u8 weapon=D_global_asm_807FC950[0x306*cc_player_index+0x5e*current_character_index[cc_player_index]+2];
            ghost=(weapon&required)!=required;break;
        }
        case 0x8e: case 0x98:
            player=FIELD(u8*,character_change_array+cc_player_index*0x2f0,4);
            ghost=!(FIELD(u32,FIELD(u8*,player,0x174),0x1f4)&(type==0x8e?2:1));break;
        default:return;
    }
    if(owner){
        player=FIELD(u8*,character_change_array+cc_player_index*0x2f0,4);
        ghost=!player || FIELD(int,player,0x58)!=owner;
    }
    if(ghost){
        *opaque=0;
        if(*alpha>100)*alpha=100;
    }
}
