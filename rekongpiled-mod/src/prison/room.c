#include "bridge.h"
#include "recruitment_room.generated.h"
#include "krusha_prison_scene.h"

extern void krushaPrisonTick(void),krushaPrisonVisitTick(void);
extern s32 stock_collision_address(s32,s32),func_global_asm_8066B06C(s32,s32);
extern void prison_load_exits(int),stock_copy_pad(void*);

// The two empty collision-bank entries borrow stock K. Lumsy collision.
// Streaming reads the ROM address directly, bypassing the asset-load event.
static int collision_source(int table,int map){
    return map==RECRUITMENT_ROOM_MAP && (table==2 || table==3) && adventure()?97:map;
}
RECOMP_PATCH s32 func_global_asm_8066B020(s32 table,s32 map){
    return stock_collision_address(table,collision_source(table,map));
}
RECOMP_PATCH void loadExits(int map){prison_load_exits(map);}
s32 prison_exit_bytes(s32 table,s32 map){
    if(table==23 && adventure()){
        if(map==34)return 140;
        if(map==RECRUITMENT_ROOM_MAP)return 10;
    }
    return func_global_asm_8066B06C(table,map);
}
static void room_metadata(void){
    static int installed;
    if(installed || !adventure())return;
    static const struct {u32 base;int stride;} fields[]={{0x807445E0,1},{0x8074482C,12},{0x80745BDC,4}};
    for(int f=0;f<3;f++){
        u8 *base=(u8*)fields[f].base;
        int n=fields[f].stride;
        for(int i=0;i<n;i++)base[216*n+i]=base[97*n+i];
    }
    installed=1;
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void prison_tick(void){
    room_metadata();
    krushaPrisonVisitTick();
    krushaPrisonTick();
}
extern void prison_update_form(void),krushaPrisonVisitInput(void*);
RECOMP_PATCH void func_global_asm_806CB53C(void){prison_update_form();}
// At this point all backends have supplied an OSContPad and native edge
// detection has not run. The release preserves Start during a staged visit.
RECOMP_PATCH void func_global_asm_8060AB48(void *pads){
    extern void mirror_pad(void*);
    krushaPrisonVisitInput(pads);
    stock_copy_pad(pads);
    mirror_pad(pads);
}
