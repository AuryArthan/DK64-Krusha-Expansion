#include "modding.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

extern unsigned recomp_get_config_u32(const char *id);
extern int adventure(void);
extern int current_map;
extern u8 is_cutscene_active, is_autowalking, *gPlayerPointer, *character_change_array;
extern int *D_global_asm_807FB1A0[];
extern int func_global_asm_8066C2B4(const void *asset);
extern void stock_camera_matrices(void *display);
extern u16 *D_global_asm_80744470[];
extern short D_global_asm_80744490;
extern u8 D_global_asm_807444FC;
extern short func_global_asm_806FFC04(u16 pixel);

static int configured = -1;

int mirror_enabled(void) {
    if (configured < 0) configured = recomp_get_config_u32("mirror_mode") != 0;
    return configured;
}

int mirror_scene(void) {
    return mirror_enabled() && adventure() && current_map != 40;
}

void mirror_camera_matrices(void *display) {
    if (!mirror_scene() || !character_change_array) {
        stock_camera_matrices(display);
        return;
    }

    // Keep the native aspect positive for camera motion, HUD and viewport code.
    float *aspect = (float *)(character_change_array + 0x280);
    float saved = *aspect;
    *aspect = -saved;
    stock_camera_matrices(display);
    *aspect = saved;
}

extern void func_global_asm_806F8170(int item,float *x,float *y,float *z);

void mirror_pickup_destination(int item,float *x,float *y,float *z) {
    func_global_asm_806F8170(item,x,y,z);
    // The flight uses camera-space coordinates before the reflected world
    // projection. Reverse its HUD destination once to land at the real HUD.
    if (mirror_scene()) *x = -*x;
}

void mirror_pad(void *raw) {
    // The engine has already generated stick commands for native autowalks.
    // Those commands steer along world-space paths, including door entrances.
    if (!mirror_scene() || !gPlayerPointer || is_cutscene_active || is_autowalking ||
        (*(u8 *)0x807FBB63 & 3) || gPlayerPointer[0x154] == 0x42) return;
    signed char *x = (signed char *)raw + 2;
    *x = *x == -128 ? 127 : -*x;
    u16 *buttons = raw;
    if (!(*buttons & 0x2000)) {
        // Plain C-Left and C-Right orbit the camera. Z chords use their
        // original buttons for equipment, instruments and form changes.
        *buttons = (*buttons & ~3) | ((*buttons & 2) >> 1) | ((*buttons & 1) << 1);
    }
}

typedef struct {
    int table, id;
} GeometryFile;

// Only inspect the three geometry banks. Never infer geometry from a payload's
// first bytes: other files share the same decompressor.
static int geometry_file(GeometryFile file) {
    unsigned id = file.id;
    return (file.table == 1 && id < 221) ||
           (file.table == 4 && id < 695) ||
           (file.table == 5 && id < 236);
}

typedef struct AssetEntry {
    const void *address;
    int table;
    int id;
    int references;
    u32 flags;
    struct AssetEntry *lower;
    struct AssetEntry *upper;
} AssetEntry;

extern const AssetEntry *D_global_asm_807F9628[];

static GeometryFile registered_geometry(const void *address) {
    const AssetEntry *node = D_global_asm_807F9628[func_global_asm_8066C2B4(address)];
    while (node && node->address != address) {
        node = (u32)node->address < (u32)address ? node->upper : node->lower;
    }
    return node ? (GeometryFile){node->table, node->id} : (GeometryFile){0, 0};
}

// Synchronous assets are registered after inflation. The host's asset event
// identifies those requests before DMA begins. The deferred queue registers
// the destination first, so that path can use the native identity index.
static GeometryFile latest_request;

void mirror_note_asset_request(int table, int id) {
    latest_request = (GeometryFile){table, id};
}

static void mirror_triangles(u8 *data, unsigned size, int table) {
    if (size < 0x4c) return;
    const u32 *words = (const u32 *)data;
    unsigned start, end;
    if (table == 1) {
        start = words[0x34 / 4];
        end = words[0x38 / 4];
    } else if (table == 4) {
        start = words[0x40 / 4];
        end = words[0x48 / 4];
    } else {
        unsigned base = words[0];
        end = 0x28 + words[1] - base;
        if (end > size - 4 || (end & 3)) return;
        start = 0x28 + words[end / 4] - base;
    }
    if (start > end || end > size || (start & 3) || ((end - start) & 7)) return;

    for (unsigned offset = start; offset < end; offset += 8) {
        u8 *command = data + offset;
        if (command[0] < 5 || command[0] > 7) continue;
        u8 saved = command[2];
        command[2] = command[3];
        command[3] = saved;
        saved = command[6];
        command[6] = command[7];
        command[7] = saved;
    }
}

typedef struct {
    u32 key, size, offset, count;
} LabelFile;

typedef struct {
    u32 offset, original, reflected;
} LabelEdit;

extern const u32 asset_mirror_labels[];

static void mirror_labels(u8 *geometry, unsigned size, GeometryFile file) {
    unsigned key = (file.table << 16) | file.id;
    unsigned count = asset_mirror_labels[0];
    const LabelFile *files = (const LabelFile *)(asset_mirror_labels + 1);
    unsigned low = 0, high = count;
    while (low < high) {
        unsigned mid = (low + high) / 2;
        if (files[mid].key < key) low = mid + 1;
        else high = mid;
    }
    if (low >= count || files[low].key != key || files[low].size > size) return;

    const LabelFile *entry = files + low;
    const LabelEdit *edits = (const LabelEdit *)((const u32 *)(files + count) + entry->offset);
    for (unsigned i = 0; i < entry->count; i++) {
        if (edits[i].offset >= entry->size ||
            geometry[edits[i].offset] != edits[i].original) return;
    }
    for (unsigned i = 0; i < entry->count; i++) {
        geometry[edits[i].offset] = edits[i].reflected;
    }
}

extern void stock_inflate_asset(void *compressed, void *destination);

RECOMP_PATCH void func_global_asm_8066AEE4(void *compressed, u8 *destination) {
    stock_inflate_asset(compressed, destination);
    if (!mirror_scene()) return;

    GeometryFile file = registered_geometry(destination);
    if (!file.table && !file.id) file = latest_request;
    if (!geometry_file(file) || !D_global_asm_807FB1A0[file.table]) return;

    int size = D_global_asm_807FB1A0[file.table][file.id];
    if (size > 0) {
        mirror_triangles(destination, size, file.table);
        mirror_labels(destination, size, file);
    }
}

RECOMP_PATCH u16 *func_global_asm_806FFEAC(u16 *output, const u16 *pixels) {
    unsigned stride = D_global_asm_80744490;
    int step = 1;
    // The preview is itself a 3D card. Read the captured 160-pixel strip
    // backwards so its reflected model presents the view the player saw.
    if (mirror_scene() && stride == 320) {
        const u16 *frame = D_global_asm_80744470[D_global_asm_807444FC];
        unsigned offset = (u32)pixels - (u32)frame;
        if (offset < stride * 240 * 2) {
            int column = (offset / 2) % stride;
            if (column >= 80 && column <= 208 && !((column - 80) & 31)) {
                pixels += 319 - 2*column;
                step = -1;
            }
        }
    }
    for (unsigned y=0; y<64; y++, pixels+=stride) {
        for (int x=0; x<32; x++) *output++ = func_global_asm_806FFC04(pixels[x*step]);
    }
    return output;
}

extern void *stock_decals(void *dl, short chunk), *mirrored_decals(void *dl, short chunk);
RECOMP_PATCH void *func_global_asm_8065D994(void *dl, short chunk) {
    if (mirror_scene()) return mirrored_decals(dl,chunk);
    return stock_decals(dl,chunk);
}

extern void stock_sky_yaw(void),mirrored_sky_yaw(void);
RECOMP_PATCH void func_global_asm_8068BBF8(void) {
    if (mirror_scene()) mirrored_sky_yaw();
    else stock_sky_yaw();
}

extern u8 *D_global_asm_80754280;
extern void stock_shop_hud(int item);
RECOMP_PATCH void func_global_asm_806F9848(int item) {
    if (!mirror_scene() || (item!=1 && item!=14) ||
        (current_map!=1 && current_map!=5 && current_map!=25) || !D_global_asm_80754280) {
        stock_shop_hud(item);
        return;
    }

    u8 *entry = D_global_asm_80754280 + item * 0x30;
    *(int *)(entry + 8) = item == 1 ? 290 : 30;
    stock_shop_hud(item);
    u8 *currency = *(u8 **)(entry + 0x28);
    if (!currency) return;
    u8 *face = *(u8 **)(currency + 0x18);
    u8 *face_content = face ? *(u8 **)(face + 0x14) : 0;
    u8 *sprite = face_content ? *(u8 **)(face_content + 8) : 0;
    if (sprite) *(float *)(sprite + 0x360) = -*(float *)(sprite + 0x360);
    for (u8 *node = currency; node; node = *(u8 **)(node + 0x18)) {
        *(float *)(node + 4) = -*(float *)(node + 4);
    }
}
