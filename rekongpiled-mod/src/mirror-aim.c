#include "modding.h"

typedef unsigned char u8;
typedef signed char s8;
typedef short s16;

RECOMP_IMPORT("*",void recomp_get_first_person_inverted_axes(int *x,int *y));
RECOMP_IMPORT("*",void recomp_get_gyro_inverted_axes(int *x,int *y));
RECOMP_IMPORT("*",void recomp_get_mouse_inverted_axes(int *x,int *y));
RECOMP_IMPORT("*",void recomp_get_gyro_deltas(float *x,float *y));
RECOMP_IMPORT("*",void recomp_get_mouse_deltas(float *x,float *y));

extern int mirror_scene(void);
extern float func_global_asm_806EA2D8(void);
extern u8 *extra_player_info_pointer,*gCurrentActorPointer;
extern u8 cc_player_index,D_global_asm_807FD610[];

static int aim_axis(int stick,float gyro,float mouse,int inv_stick,int inv_gyro,int inv_mouse) {
    if (!stick && gyro != 0.0f) return inv_gyro ? -gyro : gyro;
    if (!stick && mouse != 0.0f) return inv_mouse ? -mouse : mouse;
    return inv_stick ? -stick : stick;
}

#define AT(type,ptr,offset) (*(type *)((ptr)+(offset)))

// Rekongpiled 1.0.3 first-person camera routine. The host samples mouse and
// gyro separately from OSContPad, so apply reflection here just for those two
// inputs. Stick input has already passed through mirror_pad.
RECOMP_FORCE_PATCH void func_global_asm_806EA628(void) {
    if (AT(unsigned,extra_player_info_pointer,0x1f0) & 0x8000) return;

    u8 *pad = D_global_asm_807FD610 + cc_player_index * 0x34;
    int inv_x,inv_y,inv_gyro_x,inv_gyro_y,inv_mouse_x,inv_mouse_y;
    float gyro_x,gyro_y,mouse_x,mouse_y;
    recomp_get_first_person_inverted_axes(&inv_x,&inv_y);
    recomp_get_gyro_inverted_axes(&inv_gyro_x,&inv_gyro_y);
    recomp_get_mouse_inverted_axes(&inv_mouse_x,&inv_mouse_y);
    recomp_get_mouse_deltas(&mouse_x,&mouse_y);
    recomp_get_gyro_deltas(&gyro_y,&gyro_x);

    int mirror = mirror_scene();
    int x = aim_axis(AT(s8,pad,0x2e),gyro_x,mouse_x,inv_x,!!inv_gyro_x^mirror,!!inv_mouse_x^mirror);
    int y = aim_axis(AT(s8,pad,0x2f),gyro_y,mouse_y,!inv_y,!inv_gyro_y,!inv_mouse_y);
    u8 *camera = AT(u8 *,extra_player_info_pointer,0x104);
    u8 *work = AT(u8 *,camera,0x174);
    s16 *yaw = (s16 *)(work+0xb2);
    float *height = (float *)(work+0xb8);
    int base_height = AT(s16,work,0xbc);

    *yaw -= (x * 0.08 * func_global_asm_806EA2D8() * 4096.0) / 360.0;
    *height += y * 0.04 * func_global_asm_806EA2D8();
    *yaw &= 0xfff;
    if (*height > base_height + 0x32) *height = base_height + 0x32;
    else if (*height < base_height - 0x50) *height = base_height - 0x50;
    AT(float,camera,0xb4) = *height;
    AT(s16,gCurrentActorPointer,0xe6) = (*yaw + 0x800) & 0xfff;
}
