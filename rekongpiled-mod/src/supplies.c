// Krusha's shared supplies follow the USA expansion's native purchase and
// pickup prerequisites. Private reward and Snide contacts have separate code.
#include "modding.h"
typedef unsigned char u8;
typedef unsigned short u16;
extern int adventure(void),progress_get(int,int),func_global_asm_806F6EDC(void);
extern void progress_put(int,int,int);
extern u8 current_character_index[],cc_number_of_players,current_file,D_global_asm_807FC950[];
extern int stock_prop_allowed(short,u8,u16),native_ammo_count(int,int,u8);
extern u8 native_crystal_move(short);
static u8 *const sixth=D_global_asm_807FC950+5*0x5e;
static int sixth_player(void){return current_character_index[0]==5 && adventure();}

int shared_pickup_allowed(short id,u8 player,u16 kind){
    if(player || !sixth_player())return stock_prop_allowed(id,player,kind);
    switch(kind){
        case 0x11: // Red crate: standard ammunition until the team buys homing.
            if(!(sixth[2]&2))kind=0x8f;
            break;
        case 0x8e:
            if(!func_global_asm_806F6EDC())return 0;
            break;
        case 0x48: case 0x56: case 0x57: case 0x8f: case 0x91: case 0x98:
        case 0xb7: case 0xec: case 0x13c: case 0x15d: case 0x15e: case 0x15f:
        case 0x160: case 0x18d: case 0x198: case 0x1b4: case 0x28f:
            break;
        default:return 0;
    }
    return stock_prop_allowed(id,player,kind);
}
RECOMP_PATCH u8 func_global_asm_806F6E58(short kong){
    return kong==5 && adventure()?func_global_asm_806F6EDC():native_crystal_move(kong);
}
RECOMP_PATCH int func_global_asm_806F544C(int item,int type,u8 homing){
    if(sixth_player() && !(sixth[2]&2) && (type==0x91 || (unsigned)(type-0x15d)<4))homing=0;
    return native_ammo_count(item,type,homing);
}
extern void native_rainbow_ftt(void);
RECOMP_PATCH void func_global_asm_806F5498(void){
    // Only the native rainbow-coin award calls this, after its five wallets.
    if(adventure() && current_file<3){
        int coins=progress_get(488,8)+5;
        if(coins>255)coins=255;
        progress_put(488,8,coins);
        *(u16*)(sixth+6)=coins;
    }
    native_rainbow_ftt();
}

extern short func_global_asm_80632630(int,float,float,float,float,u8);
extern void native_ammo_crate(u8,short,void*,u16);
static int crate_model;
RECOMP_PATCH void func_global_asm_806F5A48(u8 player,short id,void *actor,u16 crate){
    int before=crate_model;
    crate_model=!player && sixth_player()?(crate==0x11?56:49):0;
    native_ammo_crate(player,id,actor,crate);
    crate_model=before;
}
short ammo_drop_model(int type,float x,float y,float z,float angle,u8 mode){
    return func_global_asm_80632630(type==0x15f && crate_model?crate_model:type,x,y,z,angle,mode);
}

// The player-owned drop table stays intact. Only the Adventure actor scan
// chooses the physical green bunch when the boulder's reward settles.
extern void adventure_drop_scan(int),func_global_asm_806F73A0(int);
void convert_adventure_drops(int player){
    if(!player && adventure())adventure_drop_scan(player);
    else func_global_asm_806F73A0(player);
}

extern void func_global_asm_806A6574(void),func_global_asm_806A6004(void*,int);
extern void (*D_global_asm_8074C0A0[])(void);
extern u8 D_global_asm_80720EBC[];
static void green_bunch(void){
    // Adventure cannot use the five-sprite selector when the current player is Krusha.
    if(adventure())func_global_asm_806A6004(D_global_asm_80720EBC,6);
    else func_global_asm_806A6574();
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void select_bunch_update(void){
    // The vanilla table assigns this routine only to actor 110. Preserve another
    // actor registration and allow the external Tag Anywhere mod to own its patch.
    void (**update)(void)=&D_global_asm_8074C0A0[110];
    if(adventure()){
        if(*update==func_global_asm_806A6574)*update=green_bunch;
    }else if(*update==green_bunch){
        *update=func_global_asm_806A6574;
    }
}
