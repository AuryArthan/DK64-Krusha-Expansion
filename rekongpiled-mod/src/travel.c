// Adapt only two conditions on the existing Bananaport and Crown pad scripts.
// Every contact, destination, input gate and cutscene is still the game's.
#include "modding.h"
typedef unsigned char u8;
typedef unsigned short u16;
extern int adventure(void),D_global_asm_80747D70;
extern u8 current_character_index[],*D_global_asm_807F6000;
extern short func_global_asm_80659470(short);
extern u8 func_global_asm_8063EA14(u16*,void*,short);
extern void native_prop_script(void*,short);
RECOMP_PATCH void func_global_asm_8063E0D4(void *script,short id){native_prop_script(script,id);}
u8 adventure_pad_condition(u16 *ins,void *script,short id){
    u16 op=ins[0]&0x7fff;
    if(current_character_index[0]==5 && (op==0x38 || (op==0x12 && ins[1]==6)) && adventure()){
        int i=func_global_asm_80659470(id);
        if(i>=0 && i<D_global_asm_80747D70){
            u16 type=*(u16*)(D_global_asm_807F6000+0x90*i+0x84);
            if(op==0x38 && type>=0x210 && type<=0x214)return !(ins[0]&0x8000);
            if(op==0x12 && type==0x1c6){
                u16 actor_condition[]={ins[0],7,ins[2],ins[3]};
                return func_global_asm_8063EA14(actor_condition,script,id);
            }
        }
    }
    return func_global_asm_8063EA14(ins,script,id);
}

// The released ROM changes the fairy-camera character limit from five to six.
// Keep the original restriction for the sixth slot in every other game mode.
extern u8 cc_player_index;
extern void native_camera_six(void);
RECOMP_PATCH void func_global_asm_806E9874(void){
    if(current_character_index[cc_player_index]!=5 || adventure())native_camera_six();
}

// Called only by the successful Banana Fairy photo sequence. Use the same
// six-actor point selection as the ROM, keeping the native particle loop.
extern void native_fairy_stars(void);
RECOMP_PATCH void func_global_asm_806874EC(void){
    native_fairy_stars();
}
