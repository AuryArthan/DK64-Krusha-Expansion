// The first five portraits, the number font and the slide/fade belong to the
// player. The native transform arrays have five entries; the sixth owns its own.
#include "modding.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef struct { int kind; float slide_x, slide_y; int delay; short angle, pad; int *origin; } Counter;
typedef struct {
    u16 *source;
    u16 count;
    u8 frozen, timer;
    u8 layout[0x20-8];
    int state, freeze;
    Counter *counter;
    int flags;
} HudItem;
_Static_assert(sizeof(HudItem)==0x30, "DK64 HUD slot");
extern HudItem *D_global_asm_80754280;
extern u8 D_global_asm_807FDB1D, current_file;
extern short D_global_asm_807505AE[];
extern int current_map, adventure(void), krusha_recruited(void), isFlagSet(short,int);
extern int func_global_asm_806C8DE0(int), progress_get(int,int);
extern u8 getLevelIndex(u8,u8);
extern float func_global_asm_80612794(short);
extern void *stock_gb_group(int,Counter*,void*), *func_global_asm_806F9D8C(int,Counter*,void*);
extern void func_global_asm_807149FC(int), func_global_asm_80714950(int);
extern void func_global_asm_8071498C(void (*)(u8*,signed char*));
extern void *drawSpriteAtPosition(const void*,float,float,float,float);
extern const void *krusha_hud_face(void);
#include "campaign-worlds.h"

static float face_x = -200, face_y, face_scale;
static void update_face(u8 *sprite, signed char *finished){
    if(face_x == -200){ *finished=1; return; }
    *(float*)(sprite+0x340)=face_x;
    *(float*)(sprite+0x344)=face_y;
    *(float*)(sprite+0x360)=*(float*)(sprite+0x364)=face_scale;
    face_x=-200;
}

// The host can discard sprites on a map or HUD reset. Look for our callback
// in the live list rather than retaining a pointer into the game's heap.
static void ensure_gb_face(void){
    extern u8 *D_global_asm_807FDB04;
    for(u8 *sprite=D_global_asm_807FDB04;sprite;sprite=*(u8**)(sprite+0x39c))
        if(*(void (**)(u8*,signed char*))(sprite+0x328)==update_face)return;
    face_x=-100;
    D_global_asm_807FDB1D=3;  // Rekongpiled's ALIGN_LEFT.
    func_global_asm_807149FC(-1);
    func_global_asm_8071498C(update_face);
    func_global_asm_80714950(5);
    drawSpriteAtPosition(krusha_hud_face(),1,-200,0,-10);
}

RECOMP_PATCH void *func_global_asm_806FA1A4(int item,Counter *child,void *dl){
    if(!adventure() || current_file>=3 || !krusha_recruited())return stock_gb_group(item,child,dl);
    ensure_gb_face();
    int *origin=child->origin;
    int saved_y=origin[1];
    // Same spacing and baseline as the six-Kong panel in the ROM expansion.
    origin[1]-=22;
    dl=stock_gb_group(item,child,dl);
    int rows=1;
    for(int k=1;k<5;k++)rows+=!!isFlagSet(D_global_asm_807505AE[k],0);
    origin[1]+=34*rows;
    float scale=func_global_asm_806C8DE0(0)==5 ? 2 : 1.5f;
    face_x=4*(origin[0]-6+(1-func_global_asm_80612794(child->angle))*child->slide_x)-10*scale;
    face_y=4*origin[1]+92-30*scale;
    face_scale=scale*1.15f;
    HudItem *hud=&D_global_asm_80754280[item];
    u16 saved_count=hud->count;
    int world=getLevelIndex(current_map,1);
    hud->count=world<CAMPAIGN_COUNT ? progress_get(boss_bit(world),1)+progress_get(cage_bit(world),1)+progress_get(snide_bit(world),1) : 0;
    dl=func_global_asm_806F9D8C(item,child,dl);
    hud->count=saved_count;
    origin[1]=saved_y;
    return dl;
}
