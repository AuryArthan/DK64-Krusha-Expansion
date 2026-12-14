#include "game.h"
#define KRUSHA_SCREAM_TIMING_ONLY
#include "scream.h"

extern void moveAndScaleActorToAnother(void*, void*, f32);
extern void deleteActor(void*);
extern void func_global_asm_80659620(f32*, f32*, f32*, s16);
extern void func_global_asm_80659670(f32, f32, f32, s16);
extern void mirror_camera_matrices(void*);
extern void krushaRoarFrame(u8*, u8*, f32, f32, f32);

static u8* owner;
static u8* camera_owner;
static u8* spotlight;
static s32 stage_map;
static u32 stage_frame;
static f32 saved_fov;
static f32 orbit_angle;
static f32 camera_drop;
static f32 frame_blend;
static f32 saved_light[3];
static s16 light_chunk = -1;

static u32 frame(void) { return *(u32*)0x8076A064; }

static s32 sameScene(void) {
    return owner && current_map == stage_map && frame() >= stage_frame;
}

static s32 spotlightAlive(void) {
    if (!spotlight) return 0;
    u8** actors = (u8**)0x807FBFF0;
    u16 count = *(u16*)0x807FC3F0;
    for (u16 i = 0; i < count && i < 256; i++) {
        if (actors[i] == spotlight) return *(u32*)(spotlight + 0x58) == 310;
    }
    return 0;
}

static f32 smooth(f32 t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return t * t * (3.0f - 2.0f * t);
}

static void lightPerformer(void) {
    s16 chunk = *(s16*)(owner + 0x12C);
    s32 count = *(s32*)0x807F6C28;
    if (count < 1) count = 1;
    if (chunk < 0 || chunk >= count) chunk = -1;
    if (chunk != light_chunk) {
        if (light_chunk != -1) {
            func_global_asm_80659670(saved_light[0], saved_light[1], saved_light[2], light_chunk);
        }
        light_chunk = chunk;
        if (chunk != -1) {
            func_global_asm_80659620(&saved_light[0], &saved_light[1], &saved_light[2], chunk);
        }
    }
    if (light_chunk != -1) func_global_asm_80659670(1.0f, 1.0f, 1.0f, light_chunk);
}

void krushaRoarStageBegin(void* actor) {
    owner = actor;
    stage_map = current_map;
    stage_frame = frame();
    camera_owner = *(u8**)0x807FC924;
    saved_fov = *(f32*)(camera_owner + 0x27C);
    orbit_angle = 0;
    camera_drop = 0;
    frame_blend = 0;
    light_chunk = -1;
    spotlight = 0;
    /* Same actor/model and scale as native instrument animation command
     * 80618F74. Keep ownership here instead of occupying the player's vehicle. */
    if (spawnActor(310, 0xA8)) {
        spotlight = *(u8**)0x807FBB44;
        u8* animation = *(u8**)(owner + 4);
        moveAndScaleActorToAnother(spotlight, owner, *(f32*)(animation + 0x34));
        *(u32*)(spotlight + 0x60) |= 0x40000000;
    }
    // Native instrument command 80619018 temporarily raises the chunk light.
    lightPerformer();
}

void krushaRoarStageTick(u32 elapsed) {
    if (!sameScene() || (void*)owner != gPlayerPointer) return;
    if (spotlightAlive()) {
        u8* animation = *(u8**)(owner + 4);
        moveAndScaleActorToAnother(spotlight, owner, *(f32*)(animation + 0x34));
    }
    lightPerformer();
    if (camera_owner == *(u8**)0x807FC924) {
        u8* animation = *(u8**)(owner + 4);
        u8* channel = *(u8**)animation;
        f32 position = *(f32*)(channel + 4);
        f32 last = *(f32*)(channel + 0x18);
        // Reach the close view over the supplied recording, then gently
        // pull back over the final fourteen skeletal frames of the recovery.
        f32 sound_ticks = (KRUSHA_SCREAM_MICROSECONDS - 20000) * (30.0f / 1000000.0f);
        f32 zoom = smooth(elapsed / sound_ticks);
        f32 release = smooth((position - (last - 14.0f)) / 14.0f);
        f32 amount = zoom * (1.0f - release);
        // Reduce apparent size by 20% from the preceding close-up.
        *(f32*)(camera_owner + 0x27C) = saved_fov * (1.0f - (1.0f - 0.35f / 1.2f / 0.8f) * amount);
        // One full turn ends at the original angle. Hold there during the
        // zoom's recovery instead of retracing an entire second revolution.
        orbit_angle = 6.283185307f * zoom;
        // Raise the previous view about 12% of the model's standing height.
        // Ease the height in/out; keep the body centered through recovery.
        frame_blend = smooth(elapsed / 8.0f);
        camera_drop = 21.0f * frame_blend * (1.0f - release);
    }
}

/* Apply the orbit only while the native renderer builds the view matrices.
 * Camera collision, following, input yaw and future frames retain their own
 * coordinates; never feed the rotated eye back into the camera controller. */
RECOMP_PATCH void func_global_asm_805FCA94(void* display) {
    extern int krushaPrisonVisitCamera(void*);
    if(krushaPrisonVisitCamera(display))return;
    if (!sameScene() || (void*)owner != gPlayerPointer || owner[0x154] != 0x67 ||
        camera_owner != *(u8**)0x807FC924 || is_cutscene_active ||
        (orbit_angle == 0 && camera_drop == 0 && frame_blend == 0)) {
        mirror_camera_matrices(display);
        return;
    }
    f32* eye = (f32*)(camera_owner + 0x210);
    f32* target = (f32*)(camera_owner + 0x228);
    f32 saved_eye[3], saved_target[3];
    f32 saved_render_fov = *(f32*)(camera_owner + 0x27C);
    for (s32 i = 0; i < 3; i++) {
        saved_eye[i] = eye[i];
        saved_target[i] = target[i];
    }
    krushaRoarFrame(owner, camera_owner, orbit_angle, camera_drop / 21.0f, frame_blend);
    mirror_camera_matrices(display);
    *(f32*)(camera_owner + 0x27C) = saved_render_fov;
    for (s32 i = 0; i < 3; i++) {
        eye[i] = saved_eye[i];
        target[i] = saved_target[i];
    }
}

void krushaRoarStageEnd(void) {
    if (sameScene()) {
        if (spotlightAlive()) deleteActor(spotlight);
        if (light_chunk != -1) {
            func_global_asm_80659670(saved_light[0], saved_light[1], saved_light[2], light_chunk);
        }
        if (camera_owner == *(u8**)0x807FC924 && ((void*)owner == gPlayerPointer || !is_cutscene_active)) {
            *(f32*)(camera_owner + 0x27C) = saved_fov;
        }
    }
    extern void forget_roar_stage(void);
    forget_roar_stage();
}

void forget_roar_stage(void) {
    // Map loading owns the old actor heap, camera and lighting arrays.
    spotlight = 0;
    owner = 0;
    camera_owner = 0;
    orbit_angle = 0;
    camera_drop = 0;
    frame_blend = 0;
    light_chunk = -1;
}
