#pragma once
#include "modding.h"
#include <ultra64.h>
#include "common_structs.h"

extern int adventure(void), current_map, spawnActor(int,int);
extern int progress_get(int,int);
extern u8 current_character_index[], is_cutscene_active, current_file;
extern playerData *gPlayerPointer;
extern KongBase D_global_asm_807FC950[];
extern u32 object_timer;
extern void playSound(s16,s32,f32,f32,s32,s32);
extern void func_global_asm_806CFF9C(void*);
extern void stock_instrument_input(void), stock_instrument_control(void);
extern void stock_camera_matrices(void*);
extern void play_roar_audio(void);
extern void roar_pose(void*);
extern int on_krusha_pad(void);
static inline int sixth_player(void) {
    return adventure() && current_character_index[0]==5 && gPlayerPointer;
}
