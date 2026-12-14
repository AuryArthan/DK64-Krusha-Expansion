#include "modding.h"
#include "ultra64.h"
#include "rt64_extended_gbi.h"

enum { TITLE_TEXTURE = 10300, TITLE_WIDTH = 224, TITLE_HEIGHT = 144 };
enum { CREDITS_TEXTURE = 10301, CREDITS_WIDTH = 100, CREDITS_HEIGHT = 80 };
extern u8 asset_title[TITLE_WIDTH * TITLE_HEIGHT * 2];
extern u8 asset_arthan_credits[CREDITS_WIDTH * CREDITS_HEIGHT * 2];
extern s16 D_global_asm_80744490, D_global_asm_80744494;
extern u8 D_global_asm_8074450C, D_menu_800339D0_02175720;
extern Gfx *displayImage(Gfx *, u16, s32, s32, s32, s32, s16, s16, f32, f32, s32, f32);
extern void *func_global_asm_8068C12C(u16 texture);
extern Gfx *printText(Gfx *, s16, s16, f32, char *);
extern s32 getCenterOfString(s16 style, char *text);

RECOMP_CALLBACK("*", recomp_on_asset_file_load_override)
void load_expansion_boot_art(int table, int id, u8 **data, int *size) {
    if (table != 14) return;
    if (id == TITLE_TEXTURE) {
        *data = asset_title;
        *size = sizeof(asset_title);
    } else if (id == CREDITS_TEXTURE) {
        *data = asset_arthan_credits;
        *size = sizeof(asset_arthan_credits);
    }
}

RECOMP_PATCH Gfx *func_global_asm_80713764(Gfx *dl, u8 alpha, f32 offset) {
    // The released title adds 16 texels below the original DK64 logo.
    // Lower the center by eight so that the original logo stays in place.
    gDPSetRenderMode(dl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetPrimColor(dl++, 0, 0, 255, 255, 255, alpha);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0,
                             0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    gDPSetTextureFilter(dl++, G_TF_POINT);
    return displayImage(dl, TITLE_TEXTURE, G_IM_FMT_RGBA, G_IM_SIZ_16b, TITLE_WIDTH, TITLE_HEIGHT,
                        D_global_asm_80744490 / 2, D_global_asm_80744494 / 2 - 12 + offset,
                        1.0f, 1.0f, 0, 0.0f);
}

static Gfx *credit_text(Gfx *dl, s16 center, s32 scale) {
    char first[] = "WITH HELP FROM: TAG-ANYWHERE, DONKVIEWER,";
#define SECOND_LINE_PREFIX "DK64 DECOMP, RECOMP, RANDOMIZER"
    char second[] = SECOND_LINE_PREFIX ", AND CODEX";
    char prefix[] = SECOND_LINE_PREFIX;
#undef SECOND_LINE_PREFIX
    f32 font_scale = .38f * scale;
    dl = printText(dl, center, 174 * 4 * scale, font_scale, first);
    dl = printText(dl, center, 187 * 4 * scale, font_scale, second);

    // The native font lacks a semicolon. Add its upper dot as in the ROM hack.
    s32 dot_offset = 2 * getCenterOfString(1, prefix) +
                     getCenterOfString(1, ",") - getCenterOfString(1, second);
    return printText(dl, center + dot_offset * 2 * font_scale,
                     (187 * 4 - 12) * scale, font_scale, ".");
}

// Replace only the host's Dolby credit draw. The stock actor owns its timing.
RECOMP_FORCE_PATCH Gfx *func_menu_8003292C(Gfx *dl) {
    s32 scale = D_global_asm_8074450C == 2 ? 2 : 1;
    s32 left = (D_global_asm_80744490 - CREDITS_WIDTH * scale) / 2;
    s32 top = 62 * scale;
    s32 fade = D_menu_800339D0_02175720 * 15;
    if (fade > 255) fade = 255;
    void *texture = func_global_asm_8068C12C(CREDITS_TEXTURE);

    gEXEnable(dl++);
    gEXSetRDRAMExtended(dl++, 1);
    gDPPipeSync(dl++);
    gSPDisplayList(dl++, (void *)0x01000118);
    // Native F3DEX2 projection and opaque render mode.
    *dl++ = (Gfx){{0xDA380007, 0x020000C0}};
    *dl++ = (Gfx){{0xE200001C, 0x00504240}};
    gDPSetCombineMode(dl++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor(dl++, 0, 0, fade, fade, fade, 255);
    *dl++ = (Gfx){{0xE3001201, 0}}; // Point sampling.
    *dl++ = (Gfx){{0xE3000C00, 0}}; // Non-perspective rectangles.
    gEXSetRectAspect(dl++, G_EX_ASPECT_ADJUST);
    for (s32 y = 0; y < CREDITS_HEIGHT; y += 16) {
        for (s32 x = 0; x < CREDITS_WIDTH; x += 32) {
            s32 end = x + 32 < CREDITS_WIDTH ? x + 32 : CREDITS_WIDTH;
            gDPLoadTextureTile(dl++, texture, G_IM_FMT_RGBA, G_IM_SIZ_16b,
                CREDITS_WIDTH, CREDITS_HEIGHT, x, y, end - 1, y + 15, 0,
                G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gSPTextureRectangle(dl++, (left + x * scale) * 4, (top + y * scale) * 4,
                (left + end * scale) * 4, (top + (y + 16) * scale) * 4, G_TX_RENDERTILE,
                x * 32, y * 32, 1024 / scale, 1024 / scale);
        }
    }
    gDPPipeSync(dl++);
    gEXSetRectAspect(dl++, G_EX_ASPECT_AUTO);
    *dl++ = (Gfx){{0xE3001201, 0x2000}};
    *dl++ = (Gfx){{0xE3000C00, 0x80000}};
    gDPSetPrimColor(dl++, 0, 0, 255, 255, 255, fade);
    gDPSetCombineLERP(dl++, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0,
                             0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    return credit_text(dl, D_global_asm_80744490 * 2, scale);
}
