// The two new native crate records are present only after the actual final punch.
#include "modding.h"
typedef unsigned char u8;
extern int current_map;
extern void func_global_asm_806ED508(unsigned short);
void crate_tutorial(unsigned short which){if(current_map!=34)func_global_asm_806ED508(which);}
float crate_swim_depth(float depth,u8 *actor){
    if(current_map!=34 || *(int*)(actor+0x58)!=8 || actor[0x154]!=0x4e)return depth;
    float available=*(float*)(actor+0xac)-*(float*)(actor+0xa4);
    if(available<=depth)return depth;
    return available<depth+8.4f?available:depth+8.4f;
}
extern void native_contact_animals(void),native_enter_animal(void);
extern int native_animal_swim(void);
RECOMP_PATCH void func_global_asm_8067E784(void){native_contact_animals();}
RECOMP_PATCH void func_global_asm_806ED6B0(void){native_enter_animal();}
RECOMP_PATCH int func_global_asm_806D850C(void){return native_animal_swim();}
