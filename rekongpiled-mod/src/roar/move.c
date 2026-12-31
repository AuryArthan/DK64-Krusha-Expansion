#include "game.h"

extern void stock_instrument_input(void);
extern void stock_instrument_control(void);
extern s32 func_global_asm_806E5488(void*);
extern s32 func_global_asm_806E527C(void);
extern void playActorAnimation(void*, s32);
extern void func_global_asm_80613CA8(void*, s16, f32, f32);
extern void func_global_asm_80614D48(void*, f32, f32);
extern void func_global_asm_80614D00(void*, f32, f32);
extern void func_global_asm_806F0C18(void*);
extern void changeCollectableCount(s32, u8, s16);
extern void func_global_asm_806F8BC4(s32, u8, s32);
extern void play_roar_audio(void);
extern void m4EncounterShout(void);
extern void krushaRoarStageBegin(void*);
extern void krushaRoarStageTick(u32);
extern void krushaRoarStageEnd(void);
extern void krushaRoarBuildCameraMatrices(void*);

enum { krushaRoarCost = 1 };

#define ROAR_START_FRAME (110.0f / 5.0f)
#define ROAR_SPEED 1.2f
#define ROAR_ACTOR_SPEED 0.5f
#define ROAR_MAX_DURATION 240 // Failsafe; normal completion follows the clip.
#define INSTRUMENT_SCENE_MASK 0x10030
#define PAUSE_REQUEST 1u
#define INSTRUMENT_PERFORMER 0x40000000

static u8* active_player;
static s32 active_map;
static u32 started;
static u32 cooldown_start;
static u8 cooling_down;
static s32 cooldown_map = -1;
static u32 saved_scene_bits;
static u32 saved_performer_bit;

static void holdBackdrop(void) {
    /* Native instrument animation command 80618E4C: hide scenery, props and
     * ordinary actors while allowing the performing actor to remain visible. */
    /* The native pause manager requires a pending Start request for two
     * frames. Discard it while performing, including on the starting frame. */
    *(u32*)0x807FBB60 &= ~(INSTRUMENT_SCENE_MASK | PAUSE_REQUEST);
    *(u32*)(active_player + 0x60) |= INSTRUMENT_PERFORMER;
}

static void restoreBackdrop(void) {
    /* A map load initializes its own render flags and frees the previous actor.
     * Never restore the old map's state over that new scene or touch its actor. */
    if (current_map == active_map) {
        u32* scene = (u32*)0x807FBB60;
        *scene = (*scene & ~INSTRUMENT_SCENE_MASK) | saved_scene_bits;
        if ((void*)active_player == gPlayerPointer) {
            u32* props = (u32*)(active_player + 0x60);
            *props = (*props & ~INSTRUMENT_PERFORMER) | saved_performer_bit;
        }
    }
}

static u32 frame(void) { return *(u32*)0x8076A064; }

static s32 isKrusha(void) {
    return sixth_player();
}

void roar_pose(void *actor) {
    func_global_asm_806F0C18(actor);
    playActorAnimation(actor, 0); // Stop scripts, including gameplay effects.
    func_global_asm_80613CA8(actor, 0x2AA, ROAR_START_FRAME, 0.0f);
    func_global_asm_80614D48(actor, ROAR_SPEED, 0.0f);
    /* Entering crouch ramps actor speed up to 4 before settling at 0.5. The
     * instrument input can interrupt its script before it settles. Set the
     * accepted settled-crouch time scale and cancel its pending interpolation,
     * independently of the raw channel's 1.2 speed. */
    func_global_asm_80614D00(actor, ROAR_ACTOR_SPEED, 0.0f);
    u8* animation = *(u8**)((u8*)actor + 4);
    u8* channel = *(u8**)animation;
    *(f32*)(channel + 0x14) = ROAR_START_FRAME; // Never wrap into the cut wind-up.
}

u8 krushaRoarStart(void) {
    if (!isKrusha() || active_player || (cooling_down && frame() - cooldown_start < 15) || is_cutscene_active ||
        current_map == 1 || current_map == 5 || current_map == 15 || current_map == 25 ||
        gPlayerPointer->held_actor || gPlayerPointer->control_state == 0x67) return 0;
    int on_pad = on_krusha_pad();
    if (!(D_global_asm_807FC950[5].instrument_bitfield&1) || (!on_pad && D_global_asm_807FC950[5].instrument_energy < krushaRoarCost)) {
        playSound(0x98, 0x7FFF, 63.0f, 1.0f, 0, 0);
        return 0;
    }
    if (!on_pad && krushaRoarCost) {
        changeCollectableCount(7, 0, -(s16)krushaRoarCost);
        func_global_asm_806F8BC4(7, 0, 0);
    }
    active_player = (u8*)gPlayerPointer;
    active_map = current_map;
    started = frame();
    saved_scene_bits = *(u32*)0x807FBB60 & INSTRUMENT_SCENE_MASK;
    saved_performer_bit = *(u32*)(active_player + 0x60) & INSTRUMENT_PERFORMER;
    holdBackdrop();
    roar_pose(gPlayerPointer);
    gPlayerPointer->hSpeed = 0;
    active_player[0x144] = 1;
    gPlayerPointer->control_state = 0x67;
    gPlayerPointer->control_state_progress = 0;
    krushaRoarStageBegin(gPlayerPointer);
    if (on_pad) m4EncounterShout();
    play_roar_audio(); // Only the supplied recording, at original pitch.
    recomp_printf("ROAR performed map=%d energy=%d\n",current_map,D_global_asm_807FC950[5].instrument_energy);
    return 1;
}

RECOMP_PATCH void func_global_asm_806E52D0(void) {
    if (!isKrusha() || *(void**)0x807FBB40 != gPlayerPointer) {
        stock_instrument_input();
        return;
    }
    u8* data = *(u8**)((u8*)gPlayerPointer + 0x174);
    u8* changes = *(u8**)0x807FC924;
    /* Retain the native instrument's cutscene/platform/input restrictions.
     * Its five-Kong instrument energy and prop lookups are not entered. */
    if ((*(u16*)0x807FD63C & 8) && (*(u16*)0x807FD63A & 0x2000) && frame() >= 3 &&
        !(*(u32*)0x807FBB64 & 0x4000) && !(*(u32*)0x807FBB68 & 1) &&
        changes[0x2C0] != 2 && !data[0x245] &&
        !func_global_asm_806E5488(gPlayerPointer) && !func_global_asm_806E527C()) {
        krushaRoarStart();
    }
}

RECOMP_PATCH void func_global_asm_806D9940(void) {
    u8* current = *(u8**)0x807FBB40;
    if (!isKrusha() || current != active_player) {
        stock_instrument_control();
        return;
    }
    /* State 67 is the actual native instrument effect: enemy spawners apply
     * their normal instrument death, including immunity/range rules. Reuse
     * common rendering/input/chunk handling, without its five-Kong song case. */
    current[0x155] = 0;
    holdBackdrop();
    stock_instrument_control();
    u32 elapsed = frame() - started;
    krushaRoarStageTick(elapsed);
    u8* animation = *(u8**)(current + 4);
    u8* channel = *(u8**)animation;
    if (*(f32*)(channel + 4) >= *(f32*)(channel + 0x18) ||
        elapsed >= ROAR_MAX_DURATION) {
        *(s16*)(current + 0xE4) = 0;
        *(s16*)(current + 0xE8) = 0;
        *(u32*)(current + 0x60) &= ~1;
        krushaRoarStageEnd();
        restoreBackdrop();
        func_global_asm_806CFF9C(current); // Native return to appropriate ground/water state.
        active_player = 0;
        recomp_printf("ROAR finished map=%d ticks=%d\n",current_map,elapsed);
        cooldown_start = frame();
        cooling_down = 1;
    }
}

RECOMP_CALLBACK("*",dk64recomp_every_frame) void krushaRoarTick(void) {
    /* Unsigned elapsed time also expires the cooldown after a same-map respawn. */
    if (current_map != cooldown_map || (cooling_down && frame() - cooldown_start >= 15)) {
        cooldown_map = current_map;
        cooling_down = 0;
    }
    if (active_player && (gPlayerPointer != (void*)active_player || current_map != active_map ||
                          current_character_index[0] != 5 || active_player[0x154] != 0x67)) {
        krushaRoarStageEnd();
        restoreBackdrop();
        active_player = 0;
        cooling_down = 0;
    } else if (active_player) {
        holdBackdrop();
        krushaRoarStageTick(frame() - started);
    }
}


// New loads own their actor heap and camera, including same-map respawns.
RECOMP_CALLBACK("*",recomp_on_map_load) void roar_map_loaded(void) {
    extern void forget_roar_stage(void);
    forget_roar_stage();
    active_player=0;
    cooling_down=0;
}
