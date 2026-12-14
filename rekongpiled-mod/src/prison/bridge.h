// Adapt the release's two visit modules to the recomp host's symbol names.
#pragma once
#define _COMMON_H_
#include "../roar/game.h"
#define Player gPlayerPointer
#define CurrentMap current_map
#define Character current_character_index[0]
#define DetectAdventure adventure
#define krushaEnabled() (1)
#define ObjectModel2Timer object_timer
#define CutsceneActive is_cutscene_active
#define ObjectModel2Pointer (*(ModelTwoData**)0x807F6000)
#define ObjectModel2Count_Dupe (*(s32*)0x80747D70)
#define CollectableBase (*(InventoryBase*)0x807FCC40)
#define TBVoidByte (*(u8*)0x807FBB63)
#define IsAutowalking (*(u8*)0x807463B8)
#define LZFadeoutProgress (*(f32*)0x807FD888)
#define ActorArray ((void**)0x807FBFF0)
#define ActorCount (*(s16*)0x807FC3F0)
#define HUD (*(HUDDisplay**)0x80754280)
#define DestMap (*(s32*)0x807444E4)
#define DestExit (*(s32*)0x807444E8)
#define vanillaBuildCameraMatrices mirror_camera_matrices
#define initiateTransition func_global_asm_805FF378
#define krushaSetChunkLighting func_global_asm_80659670
extern void initiateTransition(s32,s32),playSong(s32,f32);
