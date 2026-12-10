#include "../include/common.h"
#include "../include/krusha_prison_scene.h"
#include "../include/recruitment_assets.generated.h"
#include "../include/recruitment_room.generated.h"

/* Transient R03 scene ownership. No quest/save bits and no allocated actors.
 * Never carry player/camera pointers across a map load. Native exits own the
 * return; native transformation owns Mini's flags, matrix and interpolation. */
enum { OUTSIDE, ENTERING, STAGED, RETURNING };
static u32 phase, ticks, travel_ticks, cooldown, file, previous_buttons;
static u8 skip,restore_mini,door_return,entry_cue_wait;
static s8 entry_stick_x,entry_stick_y;
static Controller* const adventure_pad = (Controller*)0x807ECD10;
enum { RETURN_HUD = 1, RETURN_THEME = 2, TRANSFORMATION_SONG = 15, MINI_MONKEY_SONG = 16, IRIS_CLOSING_SONG = 44 };
static u8 exterior_effects;
static u32 exterior_started;
/* phase, entries, returns, aborts, drain calls suppressed, entry crystals,
 * staged crystals, return crystals, staged frames, last native frame. */
volatile u32 krushaPrisonVisitTrace[10];
/* Early form restores, first frame, last frame. */
volatile u32 krushaPrisonReturnTrace[3];
static int valid(void* p,u32 size) {return (u32)p>=0x80000000 && (u32)p<=0x80800000-size;}
static int tiny(void) {return valid(Player,0x178) && Character==3 && *(u32*)((u8*)Player+0x58)==5;}
static int liveTiny(void) {
    if (!tiny()) return 0;
    for (int n=0;n<ActorCount && n<256;n++) if ((void*)ActorArray[n]==Player) return 1;
    return 0;
}
static int ready(void) {return ObjectModel2Timer>5 && valid(Player,0x178) && LZFadeoutProgress<=0 && !IsAutowalking;}
/* Halfway from the earlier neutral0.65 light to native warm(102,64,30)/255.
 * Write a fixed blend, not a repeated average that would drift every frame. */
static void roomLighting(void) {
    s32 count=*(s32*)0x807F6C28;
    if (count<=0 || count>255) return;
    for (s32 i=0;i<3;i++)
        if (!valid(*(void**)(0x8076A0B4+i*4),count*sizeof(f32))) return;
    extern void krushaSetChunkLighting(f32,f32,f32,s16);
    krushaSetChunkLighting(.525f,.4504902f,.3838235f,-1);
}
/* A manually restored persistent counter has no native barrel actor to end
 * its hold. Release ONLY our hold when Mini ends, through the native HUD
 * cleanup (including saved pause-group masks). Never retain a HUD pointer or
 * clear a counter belonging to a newly loaded map/file. */
static void exteriorEffectsTick(void) {
    u8* cc=*(u8**)0x807FC924;
    if (!exterior_effects) return;
    if (!DetectAdventure() || CurrentMap!=34 || file!=*(u8*)0x807467C8 ||
        ObjectModel2Timer<exterior_started) {exterior_effects=0;return;}
    if (tiny() && valid(cc,0x2C4)) {
        u8* data=*(u8**)((u8*)Player+0x174);
        if (cc[0x2C0]==0 && CollectableBase.Crystals>0) return;
        /* In vanilla the barrel that granted Mini stops song 16 and plays
         * song 15 as soon as Tiny starts growing (8067F7AC). It did not
         * survive the prison round trip. Consume our theme hold just once. */
        if ((exterior_effects & RETURN_THEME) && cc[0x2C0]==1 &&
            valid(data,0x1D0) && *(f32*)(data+0x1CC)<.149f && LZFadeoutProgress<=0) {
            ((void (*)(s32,u8))0x80602B60)(MINI_MONKEY_SONG,0);
            playSong(TRANSFORMATION_SONG,1.0f);
            exterior_effects &= ~RETURN_THEME;
        }
        /* Keep native tag restrictions through the growth interpolation. */
        if (valid(data,0x1D0) && *(f32*)(data+0x1CC)<.149f) return;
    }
    if ((exterior_effects & RETURN_HUD) && valid(HUD,6*sizeof(HUDDisplay)))
        ((void (*)(s32,s32))0x806F8D58)(5,0);
    if (exterior_effects & RETURN_THEME)
        ((void (*)(s32,u8))0x80602B60)(MINI_MONKEY_SONG,1);
    exterior_effects=0;
}
static void transform(void) {
    u8* cc=*(u8**)0x807FC924;
    if (!restore_mini || !tiny() || !valid(cc,0x2C4)) return;
    u8* data=*(u8**)((u8*)Player+0x174);
    u8* anim=*(u8**)((u8*)Player+4);
    if (valid(data,0x1E8) &&
        valid(anim,0x40) && valid(*(void**)(data+0x104),0x180) && CollectableBase.Crystals>0 &&
        (cc[0x2C0]!=0 || *(f32*)(data+0x1CC)>.051f ||
         *(f32*)(data+0x1C0)>.051f || *(f32*)(anim+0x34)>.051f)) {
        ((void (*)(void*,u8))0x806D0468)(Player,0);
        if (CurrentMap==34 && phase==RETURNING) {
            /* The map constructor initialized a normal-size camera before
             * Mini existed. Rebuild it once for the restored native form,
             * during black loading, using the native player-load helper. */
            ((void (*)(void*,u8))0x8061EB04)(Player,0);
            if (!krushaPrisonReturnTrace[0]) krushaPrisonReturnTrace[1]=ObjectModel2Timer;
            krushaPrisonReturnTrace[0]++;krushaPrisonReturnTrace[2]=ObjectModel2Timer;
        }
    }
    if (restore_mini && tiny() && valid(cc,0x2C4) && cc[0x2C0]==0 &&
        CurrentMap==34 && CollectableBase.Crystals>0 &&
        valid(HUD,6*sizeof(HUDDisplay)) && !HUD[5].freeze_timer) {
        ((void (*)(s32,u8,s32))0x806F8BC4)(5,1,0);
        exterior_effects |= RETURN_HUD;exterior_started=ObjectModel2Timer;
    }
}
static void end(int returned) {
    if (returned) {krushaPrisonVisitTrace[2]++;krushaPrisonVisitTrace[7]=CollectableBase.Crystals;}
    else krushaPrisonVisitTrace[3]++;
    krushaPrisonSceneReset();
    if (entry_cue_wait) {
        ((void (*)(s32,u8))0x80602B60)(IRIS_CLOSING_SONG,0);
        entry_cue_wait=0;
    }
    phase=OUTSIDE;restore_mini=door_return=0;cooldown=45;ticks=travel_ticks=skip=previous_buttons=0;
    krushaPrisonVisitTrace[0]=OUTSIDE;
}
s32 krushaPrisonVisitBusy(void) {return phase!=OUTSIDE;}
s32 krushaPrisonVisitBegin(void) {
    if (phase || cooldown || !DetectAdventure() || CurrentMap!=34 || !tiny() || *(u8*)0x807467C8>2) return 0;
    krushaPrisonSceneReset();
    for (int i=0;i<3;i++) krushaPrisonReturnTrace[i]=0;
    phase=ENTERING;restore_mini=1;door_return=0;file=*(u8*)0x807467C8;ticks=travel_ticks=skip=previous_buttons=0;
    entry_stick_x=adventure_pad->stickX;
    entry_stick_y=adventure_pad->stickY;
    krushaPrisonVisitTrace[0]=phase;krushaPrisonVisitTrace[1]++;
    krushaPrisonVisitTrace[5]=CollectableBase.Crystals;
    /* Prime the native closing jingle before the iris starts. Queuing both
     * together can leave the restored audio player stopped during the fade.
     * The native transition sees the same pending song and lets it continue. */
    if (*(u8*)0x80744824==1 && *(u8*)0x807444F8!=1 && !(*(u8*)0x807FBB68&2)) {
        playSong(IRIS_CLOSING_SONG,1.0f);
        entry_cue_wait=6;
    } else initiateTransition(RECRUITMENT_ROOM_MAP,0);
    return 1;
}
void krushaPrisonVisitTick(void) {
    u32 frame=*(u32*)0x8076A064;
    exteriorEffectsTick();
    krushaPrisonVisitTrace[9]=frame;
    if (!DetectAdventure() || (phase && file!=*(u8*)0x807467C8)) {
        if (phase) end(0);
        return;
    }
    if (!krushaEnabled() && phase && phase!=RETURNING) end(0);
    if (!phase) {
        if (cooldown && !(TBVoidByte&3)) cooldown--;
        /* An orphaned map load (e.g. interrupted state) has no story or
         * freeroam contract. Eject through the same authored safe exit. */
        if (CurrentMap==RECRUITMENT_ROOM_MAP && ObjectModel2Timer>5 && LZFadeoutProgress<=0) {
            file=*(u8*)0x807467C8;phase=RETURNING;restore_mini=door_return=0;travel_ticks=0;
            initiateTransition(34,RECRUITMENT_RETURN_EXIT);
        }
        return;
    }
    /* A rejected native transfer must never leave world input captured. */
    if (phase!=STAGED && !(TBVoidByte&3) && LZFadeoutProgress<=0 && ++travel_ticks>300) {end(0);return;}
    if (CurrentMap!=34 && CurrentMap!=RECRUITMENT_ROOM_MAP) {end(0);return;}
    if (CurrentMap==RECRUITMENT_ROOM_MAP) {
        if (phase==ENTERING && ObjectModel2Timer>0 && tiny()) krushaPrisonScenePrepare(file);
        if (!tiny() && ObjectModel2Timer>10 && phase!=RETURNING) {phase=RETURNING;travel_ticks=0;initiateTransition(34,RECRUITMENT_RETURN_EXIT);}
        if (phase==ENTERING && ready() && tiny()) {
            transform();phase=STAGED;ticks=travel_ticks=0;
            krushaPrisonVisitTrace[6]=CollectableBase.Crystals;
            krushaPrisonSceneBegin(file);
        }
        if (phase==STAGED && !(TBVoidByte&3)) roomLighting();
        /* Native pause Exit Level also uses our landing, not Isles exit0. */
        if (LZFadeoutProgress>0 && phase!=ENTERING && DestMap==34) DestExit=RECRUITMENT_RETURN_EXIT;
        if (phase==STAGED && !(TBVoidByte&3) && !CutsceneActive && LZFadeoutProgress<=0) {
            ticks++;krushaPrisonVisitTrace[8]=ticks;
            if (krushaPrisonSceneTick()) {
                phase=RETURNING;travel_ticks=0;initiateTransition(34,RECRUITMENT_RETURN_EXIT);
            }
        }
    } else {
        if (phase==ENTERING && entry_cue_wait && !(TBVoidByte&3)) {
            if (((f32 (*)(s32))0x80602D4C)(IRIS_CLOSING_SONG)>0 || !--entry_cue_wait) {
                entry_cue_wait=0;
                initiateTransition(RECRUITMENT_ROOM_MAP,0);
            }
        }
        /* Restore native Mini/camera during the loading fade, rather than
         * waiting until the exterior walk-in finishes in visible gameplay. */
        if (phase==RETURNING && ObjectModel2Timer>0 && liveTiny()) {
            transform();
        }
        /* A native door can interrupt the stage without using our timer's
         * transition helper. It still owns the same return/cleanup contract. */
        if (phase==STAGED) {phase=RETURNING;door_return=1;travel_ticks=0;}
        if (phase==RETURNING && ready()) {
            /* Native door handling can carry its exit walking/momentum through
             * the load. Reinitialize ONLY this interrupted return using the
             * authored native exit: detach, reset motion/collision and camera.
             * Never move a saved actor pointer or force an action/scale. */
            if (door_return) ((void (*)(s32))0x806C92C4)(RECRUITMENT_RETURN_EXIT);
            transform();
            /* Loading Isles restores its ambient music. The usual Mini barrel
             * also starts a form theme, independently of setting the scale. */
            if (restore_mini && tiny() && CollectableBase.Crystals > 0) {
                u8* cc = *(u8**)0x807FC924;
                if (valid(cc, 0x2C4) && cc[0x2C0] == 0) {
                    playSong(MINI_MONKEY_SONG, 1.0f);
                    exterior_effects |= RETURN_THEME;
                    exterior_started = ObjectModel2Timer;
                }
            }
            end(1);
        }
    }
    krushaPrisonVisitTrace[0]=phase;
}

/* Hook only the native Mini/Hunky per-frame crystal debit call. No generic
 * refill, and no effect on shockwave, shout or the exterior/fade budget. */
void krushaPrisonCrystalDrain(s32 item,s32 player,s32 amount) {
    u8* cc=*(u8**)0x807FC924;
    if (phase && CurrentMap==RECRUITMENT_ROOM_MAP && DetectAdventure() &&
        file==*(u8*)0x807467C8 && tiny() && valid(cc,0x2C4) && cc[0x2C0]==0 &&
        item==5 && player==0 && amount==-1) {krushaPrisonVisitTrace[4]++;return;}
    ((void (*)(s32,s32,s32))0x806F91B4)(item,player,amount);
}

void krushaPrisonVisitInput(void* raw) {
    if (!phase || !DetectAdventure() || (CurrentMap!=34 && CurrentMap!=RECRUITMENT_ROOM_MAP)) return;
    u16 buttons=*(u16*)raw;
    if (!(TBVoidByte&3)) {
        if (phase==STAGED) krushaPrisonSceneInput(buttons);
        /* Start remains native, including its pause screens and Quit Game. */
        for (s32 i=0;i<4;i++) {
            u8* pad=(u8*)raw+i*6;*(u16*)pad &= 0x1000;pad[2]=pad[3]=0;
        }
    }
    previous_buttons=buttons;
}

void krushaPrisonReadAdventurePad(void) {
    ((void (*)(void))0x8060AC7C)();
    if (phase!=ENTERING || CurrentMap!=34 || !DetectAdventure() ||
        file!=*(u8*)0x807467C8 || (TBVoidByte&3) || CutsceneActive ||
        IsAutowalking || !tiny() || LZFadeoutProgress>=28 ||
        (!entry_cue_wait && DestMap!=RECRUITMENT_ROOM_MAP)) return;
    /* Native map fades zero the filtered stick. Continue the latched
     * approach on the existing movement/collision path until the iris closes. */
    adventure_pad->stickX=entry_stick_x;
    adventure_pad->stickY=entry_stick_y;
}

extern void vanillaBuildCameraMatrices(void*);
/* Interior view: eye XYZ, target XYZ, vertical FOV, up XYZ, far plane. */
/* Lower the view with the shorter cage's front rail, retaining its angle
 * and magnification while keeping all five lock bodies inside the frame. */
f32 krushaPrisonCameraFraming[]={700,580,-650,1450,680,1700,58,0,1,0,5000};
f32 krushaPrisonTinyStaging[3]={1136.73785f,0,-464.06527f};
s32 krushaPrisonVisitCamera(void* display) {
    u8* cc=*(u8**)0x807FC924;
    /* The restored Mini HUD/theme belongs to this visit and is cleared on
     * map change. Move only the render eye toward its existing target.
     * Fade the offset to zero over the first 32 exterior ticks. */
    int exterior=CurrentMap==34 && exterior_effects && ObjectModel2Timer<32;
    if (!exterior && (!phase || !restore_mini || CurrentMap!=RECRUITMENT_ROOM_MAP)) return 0;
    if (!DetectAdventure() || file!=*(u8*)0x807467C8 || !tiny() || !valid(cc,0x28C)) return 0;
    if (!exterior && phase==ENTERING && !(TBVoidByte&3)) roomLighting();
    /* Offsets from the native render eye, in the same order as the scene framing. */
    static const u8 offsets[]={0,4,8,24,28,32,108,48,52,56,120};
    f32 saved[11];
    int count=exterior?3:11;
    u8* view=cc+0x210;
    f32 fraction=(32-ObjectModel2Timer)*(.10f/32);
    for (int i=0;i<count;i++) {
        f32* field=(f32*)(view+offsets[i]);
        saved[i]=*field;
        if (exterior) *field+=(((f32*)(cc+0x228))[i]-*field)*fraction;
        else *field=krushaPrisonCameraFraming[i];
    }
    vanillaBuildCameraMatrices(display);
    for (int i=0;i<count;i++) *(f32*)(view+offsets[i])=saved[i];
    return 1;
}

/* Render-only43.2-fold Mini appearance; native form/movement/upkeep and
 * collision remain untouched. Normalize the zero-budget normal form to the
 * same visible size during the owned scene. Never carry a model pointer. */
f32 krushaPrisonVisualScale(void* actor) {
    if (!phase || !restore_mini || CurrentMap!=RECRUITMENT_ROOM_MAP ||
        actor!=Player || !tiny()) return 1;
    u8* data=*(u8**)((u8*)actor+0x174);
    if (!valid(data,0x1D0)) return 1;
    f32 scale=*(f32*)(data+0x1CC);
    return scale>.045f && scale<.16f ? 2.16f/scale : 1;
}
