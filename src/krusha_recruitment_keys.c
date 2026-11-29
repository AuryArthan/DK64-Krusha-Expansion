#include "../include/common.h"
#include "../include/krusha_recruitment.h"
#include "../include/krusha_progress.h"
#include "../include/recruitment_keys.generated.h"

static int keyType(int type) {
    for (int i=0;i<RECRUITMENT_KEY_COUNT;i++)
        if (recruitmentKeys[i].type==type) return i;
    return -1;
}
static u32 key_sound_frame;
static u8 key_sound_pending;
static u8 flash_owner_plus_one;
/* Table 29, see build/key_flash.py. Only one pose is needed for a draw. */
extern void* krushaBarrelFile(s32,s32,u8,u8);

static Gfx* drawKeyFlash(Gfx* dl, void* actor) {
    u32 age=ObjectModel2Timer-key_sound_frame;
    if (!flash_owner_plus_one || age>=KEY_FLASH_FRAMES) return dl;
    static const u8 colors[RECRUITMENT_KEY_COUNT][3] = KEY_FLASH_COLORS;
    const u8* color=colors[flash_owner_plus_one-1];
    u32* frame=krushaBarrelFile(29,KEY_FLASH_BANK+age,1,1);
    if (!frame) return dl;
    Gfx* pose=(Gfx*)(frame+2);
    u8* vertices=(u8*)(pose+frame[0]);
    f32 t=(f32)age/KEY_FLASH_FRAMES;
    u8 alpha=(u8)(240*(1-t*t));
    /* The private copy supplies storage for the RSP until deferred release.
     * Bind vertex loads and tint the baked diffuse/specular light channels. */
    for (u32 i=0;i<frame[0];i++)
        if ((pose[i].words.w0>>24)==1)
            pose[i].words.w1=(u32)(vertices+pose[i].words.w1)&0x1FFFFFFF;
    for (u32 i=0;i<frame[1];i++) {
        u8* rgb=vertices+i*16+12;
        u32 diffuse=rgb[0],glint=rgb[1];
        for (int j=0;j<3;j++) {
            u32 base=color[j]*diffuse/255;
            rgb[j]=base+(255-base)*glint/255;
        }
        rgb[3]=alpha;
    }
    osWritebackDCache(pose,frame[0]*8+frame[1]*16);
    gSPDisplayList(dl++,(void*)0x01000118);
    dl->words.w0=0xDA380007;dl->words.w1=0x020000C0;dl++;
    dl->words.w0=0xDA380003;dl->words.w1=0x02000180;dl++;
    gDPPipeSync(dl++);
    dl->words.w0=0xE200001C;dl->words.w1=0x00504240;dl++;
    /* DK64 uses F3DEX2 geometry bits (the bundled SDK has older values). */
    dl->words.w0=0xD9000000;dl->words.w1=0x00200004;dl++;
    gDPSetCombineMode(dl++,G_CC_SHADE,G_CC_SHADE);
    gSPDisplayList(dl++,(u32)pose&0x1FFFFFFF);
    gDPPipeSync(dl++);
    gDPSetCombineMode(dl++,G_CC_MODULATEIA_PRIM,G_CC_MODULATEIA_PRIM);
    ((void(*)(void*,s32,s32))0x8066B434)(frame,0,0);
    return dl;
}

void krushaKeyFlashTick(void) {
    if (!flash_owner_plus_one) return;
    if (CurrentMap!=34 || !Player || (TBVoidByte&3) ||
        ObjectModel2Timer-key_sound_frame>=KEY_FLASH_FRAMES) {
        flash_owner_plus_one=0;
        return;
    }
    ((void(*)(void*,void*,u8))0x8068C350)(drawKeyFlash,Player,3);
}

void krushaRecruitmentMusicLoad(u32 source,void* dest,u32* size,u32 mode,u32 a,u32 b,void* scratch) {
    if (CurrentMap!=34 || ObjectModel2Timer-key_sound_frame>=60) key_sound_pending=0;
    if (key_sound_pending) {
        for (int i=0;i<4;i++) if (((void**)0x8076BF38)[i]==dest && ((u8*)0x80770560)[i]==145) {
            key_sound_pending=0;
            void* data=krushaBarrelFile(27,RECRUITMENT_KEY_SOUND_ASSET,1,0);
            if (data && RECRUITMENT_KEY_SOUND_BYTES<=((u32*)0x807452B0)[i]) {
                dk_memcpy(dest,data,RECRUITMENT_KEY_SOUND_BYTES);
                ((void(*)(void*,s32,s32))0x8066B434)(data,0,0);
                *size=RECRUITMENT_KEY_SOUND_BYTES;
                return;
            }
            if (data) ((void(*)(void*,s32,s32))0x8066B434)(data,0,0);
        }
    }
    ((void(*)(u32,void*,u32*,u32,u32,u32,void*))0x8060B140)(source,dest,size,mode,a,b,scratch);
}
int krushaRecruitmentKeyModel(int type,int mirror) {
    int i=keyType(type);
    return i<0 ? -1 : mirror ? recruitmentKeys[i].mirror : recruitmentKeys[i].model;
}
/* Reuse the existing model2 presentation traversal; native subtype74 supplies
 * the same spin as GBs. Pickup identity and saved ownership remain private.
 * No new actor, sprite, per-frame allocation, or setup reconstruction. */
int krushaRecruitmentKeyPresent(void* prop) {
    u8* object=prop;
    int i=keyType(*(s16*)(object+0x84));
    if (i<0 || CurrentMap!=recruitmentKeys[i].map ||
        *(s16*)(object+0x8A)!=recruitmentKeys[i].object_id) return 0;
    if (*(s16*)(object+0x86)!=1) return 1;
    u8* model=*(u8**)(object+0x20);
    if (model) *(s16*)(model+0xB4)=krushaRecruitmentKeyVisible(
        krushaProgressActiveFile(),recruitmentKeys[i].owner) ? 0x74 : 0;
    return 1;
}

static int keyIndex(int map,int object_id) {
    for (int i=0;i<sizeof(recruitmentKeys)/sizeof(recruitmentKeys[0]);i++)
        if (recruitmentKeys[i].map==map && recruitmentKeys[i].object_id==object_id) return i;
    return -1;
}
int krushaRecruitmentKeyHidden(int map,int object_id) {
    int i=keyIndex(map,object_id);
    return i<0 ? -1 : !krushaRecruitmentKeyVisible(krushaProgressActiveFile(),recruitmentKeys[i].owner);
}
/* The native range/action/suction path owns physical contact and despawn.
 * Runtime IDs are resolved before matching our exact map+setup ID. This path
 * cannot call native boss-key flags, inventory awards, or victory actions. */
int krushaRecruitmentKeyContact(short runtime_id,unsigned char player,unsigned short type) {
    if (keyType(type)<0) return -1;
    short (*setupId)(short)=(void*)0x8063D990;
    int i=keyIndex(CurrentMap,setupId(runtime_id));
    unsigned int file=krushaProgressActiveFile();
    if (i<0 || recruitmentKeys[i].type!=type || !krushaRecruitmentKeyCollectible(file,recruitmentKeys[i].owner,Character,player)) return 0;
    if (!krushaRecruitmentCollectKey(file,recruitmentKeys[i].owner)) return 0;
    /* Native rainbow-coin one-shot, with a private transposed sequence.
     * Stop only this short jingle so consecutive key pickups retrigger it.
     * Its ordinary ROM sequence and other pickups remain unchanged. */
    ((void(*)(s32,u8))0x80602B60)(145,1);
    key_sound_frame=ObjectModel2Timer;key_sound_pending=1;
    flash_owner_plus_one=recruitmentKeys[i].owner+1;
    playSong(145,1.0f);
    return 1;
}
/* Native3D props already have five ownership bits, including DK bit8.
 * Assign only our manifest identity at the existing constructor callsite.
 * The generic contact path respects these bits. The material adapter below
 * also enforces visible100-alpha ghosting; the native fog-alpha shortcut
 * alone was insufficient on the tested renderer. No identity spoofing. */
void krushaRecruitmentKeyOwner(short map,short object_id,unsigned char* flags) {
    void (*nativeOwner)(short,short,unsigned char*)=(void*)0x80632E74;
    nativeOwner(map,object_id,flags);
    int i=keyIndex(map,object_id);
    static const u8 owner_bits[5]={8,2,0x10,4,1};
    if (i>=0) *flags|=owner_bits[recruitmentKeys[i].owner];
}
int krushaRecruitmentKeyEffect(short type) {
    /* The cue/save already occurred at the once-only physical acceptance.
     * Explicitly bypass the native key's action0x41 boss-reward controller. */
    return keyType(type)>=0;
}

/* Only the world model2 renderer's material call is redirected. Every other
 * prop takes the original function unchanged. Keys use primitive alpha rather
 * than fog alpha; this is visible even on renderers that optimize disabled fog.
 * Geometry remains immutable and native buffers own these three draw commands. */
Gfx* krushaRecruitmentKeyAlpha(Gfx* dl,s16 alpha,u8 extra,void* model_ptr) {
    Gfx* (*native)(Gfx*,s16,u8)=(void*)0x8065D008;
    u8* model=model_ptr;
    if (CurrentMap!=34 || !model || *(s16*)(model+0xB6)<0)
        return native(dl,alpha,extra);
    s16 (*indexOf)(s16)=(void*)0x80659470;
    int index=indexOf(*(s16*)(model+0xB6));
    ModelTwoData* props=ObjectModel2Pointer;
    if (index<0 || index>=ObjectModel2Count_Dupe ||
        *(void**)((u8*)&props[index]+0x20)!=model_ptr)
        return native(dl,alpha,extra);
    int i=keyIndex(CurrentMap,props[index].object_id);
    if (i<0 || props[index].object_type!=recruitmentKeys[i].type)
        return native(dl,alpha,extra);
    void (*distanceAlpha)(float,float,float,float,s16,s16*)=(void*)0x8065CE4C;
    s16 distance=255;
    distanceAlpha(*(f32*)model,*(f32*)(model+4),*(f32*)(model+8),
                  (f32)*(s16*)(model+0xC0),props[index].object_type,&distance);
    u8* changes=*(u8**)0x807FC924;
    u8 viewport=*(u8*)0x807FC929;
    u8* actor=changes && viewport<4 ? *(u8**)(changes+viewport*0x2F0+4) : 0;
    int own=actor && *(u32*)(actor+0x58)==recruitmentKeys[i].owner+2;
    alpha=own ? 255 : 100;
    if (alpha>distance) alpha=distance;
    if (alpha<0 || !krushaRecruitmentKeyVisible(krushaProgressActiveFile(),recruitmentKeys[i].owner)) alpha=0;
    dl=native(dl,alpha,extra);
    gDPPipeSync(dl++);
    gDPSetPrimColor(dl++,0,255,255,255,255,alpha);
    dl->words.w0=0xE200001C;
    /* Keep the native fade depth/coverage flags: these props are submitted
     * before some opaque geometry. Dropping Z_UPD lets later terrain punch
     * through the key. Both blender cycles use incoming primitive alpha. */
    dl->words.w1=alpha==255 ? 0x0C192230 : 0x00504270;
    return dl+1;
}
