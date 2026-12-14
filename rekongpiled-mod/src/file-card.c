#include "modding.h"
#include "campaign-worlds.h"

typedef unsigned char u8;
typedef unsigned int u32;

extern void stock_file_card_init(void *actor, int input);
extern void *stock_file_card_draw(void *actor, void *dl);
extern int func_menu_800317E8(void *menu, float x, float y, float *screen_x, float *screen_y, int, int, float);
extern void *func_menu_8002FB88(void *dl, int slot, float x, float y, float scale);
extern void func_global_asm_80714998(int), func_global_asm_807149FC(int), func_global_asm_80714A28(int);
extern void func_global_asm_8071498C(void (*update)(u8*, signed char*));
extern void *drawSpriteAtPosition(const void*, float, float, float, float);
extern int krusha_recruited(void), progress_get(int, int);
extern const void *krusha_hud_face(void);
extern u8 D_global_asm_807211D0[], D_global_asm_807FDB1D;
extern u8 D_menu_80033804[], current_file;
extern int D_menu_8003380C;
extern u32 object_timer;

static struct {
    u32 generation, last_draw;
    float x, y, scale;
    u8 shade;
} face;

static void file_face_update(u8 *sprite, signed char *done) {
    if (*(u32 *)(sprite+0x35c) != face.generation || object_timer - face.last_draw > 2) {
        *done = 1;
        return;
    }
    *(float *)(sprite+0x340) = face.x;
    *(float *)(sprite+0x344) = face.y;
    *(float *)(sprite+0x360) = *(float *)(sprite+0x364) = face.scale;
    sprite[0x36a] = sprite[0x36b] = sprite[0x36c] = face.shade;
}

RECOMP_PATCH void func_menu_800297B8(void *actor, int input) {
    stock_file_card_init(actor, input);
    if (current_file >= 3) return;
    int unlocked = krusha_recruited();
    for (int w=0; w<CAMPAIGN_COUNT; w++) {
        D_menu_8003380C += progress_get(boss_bit(w),1) + progress_get(cage_bit(w),1) + progress_get(snide_bit(w),1);
    }
    face.generation++;
    face.last_draw = object_timer;
    face.scale = 0;
    face.shade = unlocked ? 255 : 192;
    func_global_asm_80714998(2);
    D_global_asm_807FDB1D = 1; // Centered in the host's UI viewport.
    func_global_asm_807149FC(-1);
    func_global_asm_8071498C(file_face_update);
    func_global_asm_80714A28(1);
    u8 *sprite = drawSpriteAtPosition(unlocked ? krusha_hud_face() : D_global_asm_807211D0, .8f, -200, 0, -10);
    if (sprite) *(u32 *)(sprite+0x35c) = face.generation;
    recomp_printf("FILE card slot=%d krusha=%d bananas=%d\n", current_file, unlocked, D_menu_8003380C);
}

RECOMP_PATCH void *func_menu_800291CC(void *actor, void *dl) {
    dl = stock_file_card_draw(actor, dl);
    if (current_file >= 3) return dl;
    void *menu = *(void **)((u8 *)actor+0x174);
    face.last_draw = object_timer;
    for (int i=0; i<6; i++) {
        float x, y;
        func_menu_800317E8(menu, 48 + 45*i, 85, &x, &y, 4, 0, 1.5f);
        if (i<5) {
            dl = func_menu_8002FB88(dl, i, x, y, D_menu_80033804[i] ? 2.125f : 2.5f);
        } else {
            face.x = 4*x - 32;
            face.y = 4*y - 100;
            face.scale = (face.shade == 255 ? 2.125f : 2.5f) * 1.333f;
        }
    }
    return dl;
}
