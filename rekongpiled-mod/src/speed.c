#include "modding.h"

typedef unsigned char u8;
typedef unsigned short u16;

RECOMP_IMPORT("*", unsigned recomp_get_config_u32(const char *id));
RECOMP_IMPORT("*", unsigned recomp_is_dependency_met(const char *id));
extern u8 current_file, D_global_asm_807FC950[];
extern unsigned object_timer;
extern int current_map, D_global_asm_80755338, adventure(void);
extern void setFlag(short flag, u8 value, u8 bank), progress_put(int bit, int width, int value);
extern void stock_first_map(int map, int exit), stock_gb_victory(void), fast_gb_victory(void), func_global_asm_8060DEC8(void);
extern void stock_lumsy_key(void), fast_lumsy_key(void), stock_snide_sequence(void *);
extern u8 getLevelIndex(u8 map,u8 shared);
extern u8 *gPlayerPointer;

static int active, file_start, save_pending;

int built_in_tag_enabled(void) {
    if (!adventure() || current_file >= 3) return 0;
    static int tag_anywhere = -1;
    if (tag_anywhere < 0) tag_anywhere = recomp_get_config_u32("tag_anywhere") != 0;
    if (!tag_anywhere) return 0;
    // Let an enabled standalone Tag Anywhere mod own the D-pad. The host
    // returns 2 when the optional dependency is absent or disabled.
    static int external_tag_absent = -1;
    if (external_tag_absent < 0)
        external_tag_absent = recomp_is_dependency_met("dk64_tag_anywhere") == 2;
    return external_tag_absent;
}

int speed_mode_active(void) {
    return active && adventure() && current_file < 3;
}

RECOMP_CALLBACK("*",recomp_on_file_start) void choose_speed_mode(void) {
    file_start = current_file < 3 && recomp_get_config_u32("speed_mode");
    active = file_start;
    save_pending = 0;
    if (!active) return;

    static const short short_intros[] = {101,102,103,104,105,106,107,108,109};
    for (unsigned i=0; i<sizeof(short_intros)/sizeof(*short_intros); i++) {
        setFlag(short_intros[i],1,2);
    }

    static const short story_flags[] = {
        385,6,70,66,117,                        // The original roster.
        367,368,369,370,42,93,94,140,            // Rescue introductions.
        27,95,92,194,257,282,299,349,           // World introductions.
        355,356,358,359,360,361,362,363,364,365,366,372,376,382,
        377,378,383,384,386,387,388,389,390,391  // Tutorial and Training Grounds.
    };
    for (unsigned i=0; i<sizeof(story_flags)/sizeof(*story_flags); i++) {
        setFlag(story_flags[i],1,0);
    }
    progress_put(496,11,0x7ff); // All key and lock bits, including the rescue.
    progress_put(507,1,1);
    progress_put(508,1,1);

    // Keep progress such as coins and world totals in the existing records.
    for (int k=0; k<6; k++) {
        u8 *moves = D_global_asm_807FC950 + 0x5e*k;
        moves[0]=3; moves[1]=3; moves[2]=7; moves[3]=2; moves[4]=15;
        *(u16 *)(moves+8)=20;
    }
    u8 *shared = D_global_asm_807FC950;
    *(u16 *)(shared+0x2f0)=200;
    *(u16 *)(shared+0x2f4)=20;
    *(u16 *)(shared+0x2f6)=20*150;
    *(u16 *)(shared+0x2f8)=10;
    shared[0x2fb]=12;
    shared[0x2fc]=3;
    save_pending=1;
}

RECOMP_PATCH void func_global_asm_805FF4D8(int map, int exit) {
    if (file_start) {
        file_start = 0;
        // The host chooses the ordinary start before its file-start callback.
        // Consume this request at the next transition from the main menu.
        if (current_map==80) {
            map=34;
            exit=0;
            D_global_asm_80755338=0;
        }
    }
    stock_first_map(map,exit);
}

RECOMP_CALLBACK("*",dk64recomp_every_frame) void save_speed_grants(void) {
    if (!save_pending || !speed_mode_active() || !gPlayerPointer || object_timer<60) return;
    save_pending=0;
    func_global_asm_8060DEC8();
    recomp_printf("SPEED started file=%d map=%d ammo=%d crystals=%d roar=%d\n",current_file,current_map,
        *(u16 *)(D_global_asm_807FC950+0x2f0),*(u16 *)(D_global_asm_807FC950+0x2f6),
        *(u16 *)(D_global_asm_807FC950 + 5*0x5e + 8));
}

int speed_skip_gb_victory(void) {
    if (!speed_mode_active()) return 0;
    // Races and Snide use the victory sequence to finish the activity.
    switch(current_map){
        case 14: case 15: case 27: case 39: case 82: case 185: return 0;
        default: return 1;
    }
}

/* Action 0x29 is the only caller of the Golden Banana celebration.
 * Leave ordinary pickups to the game (including GB Dance Skips). Snide
 * needs the full sequence to return control after a blueprint hand-in.
 * Never overwrite another mod's custom action table entry. */
extern void (*action_initiation_function_list[])(void);
extern void func_global_asm_806EFB4C(void);
void select_gb_victory(void) {
    void (**slot)(void) = &action_initiation_function_list[0x29];
    if (*slot != func_global_asm_806EFB4C && *slot != fast_gb_victory && *slot != stock_gb_victory) return;
    if (speed_skip_gb_victory()) *slot = fast_gb_victory;
    else if (current_map == 15 || speed_mode_active()) *slot = stock_gb_victory;
    else *slot = func_global_asm_806EFB4C;
}

RECOMP_PATCH void func_global_asm_806BD7B0(void) {
    if (speed_mode_active() && current_map==97) fast_lumsy_key();
    else stock_lumsy_key();
}

// Snide's table includes a short, single contraption sequence in its Japes
// row. Only the table lookup changes; the parent map and reward flags stay
// available to the rest of the script, including the shop's loading zone.
u8 snide_sequence_world(u8 map,u8 shared) {
    return speed_mode_active() && current_map==15 ? 0 : getLevelIndex(map,shared);
}

RECOMP_PATCH void func_menu_80024000(void *snide) {
    stock_snide_sequence(snide);
}
