// Japes-specific port of the v1.2.0 rare Klump. The native spawner owns the
// enemy, attack AI, fence, and retirement after the death animation.
#include "roar/game.h"
#include "campaign-worlds.h"
#define AREA campaign_area(current_map)
#define PAD_X campaign_worlds[AREA].pad[0]
#define PAD_Y campaign_worlds[AREA].pad[1]
#define PAD_Z campaign_worlds[AREA].pad[2]
extern void stock_damage(void*,void*),stock_grenade(void),stock_snack(void*);
extern s32 stock_player_damage(u8,s8);
extern void stock_walk(actorData*),stock_drop(void*),stock_collide(void*,void*);
extern void *func_global_asm_80675E3C(void*,s16,s16);
extern u8 func_global_asm_80676730(void*,void*,void*);
extern void func_global_asm_8072D9D4(void),playSoundAtActorPosition(void*,s16,u8,s16,u8);
extern void stock_throw(s16,s16,f32,s16,f32,f32,void*),func_global_asm_806907F0(f32,f32,f32);
extern s16 func_global_asm_80665DE0(f32,f32,f32,f32);
extern void func_global_asm_80726744(void*,void*),playSong(int,f32);
extern s32 func_global_asm_80667110(f32,f32,f32*);
extern s16 func_global_asm_80632630(s32,f32,f32,f32,f32,u8);
extern int D_global_asm_80747D70,encounter_drop_index(void);
extern short D_global_asm_807F614A;
extern unsigned global_properties_bitfield;
static u8 m4GrenadeVisualScope;
extern void changeActorColor(u8,u8,u8,u8);
extern void *func_global_asm_80714C08(const void*,f32,void*,s32,u8);
#define ENCOUNTER_TRIGGER 250
#define ENCOUNTER_HITS 8

static s32 previous_map=-1;
static u32 previous_frame,pending_at;
static u8 pending,dropped;
static u32 hit_ids[ENCOUNTER_HITS];
static u8 hits;
static struct {u8* pointer;u16 id;} grenades[24];
static void* hurt_source;
static u32 hurt_frame;
static u32 hurt_uid;
static s16 hurt_action;

static int valid(void* p,u32 size) {return (u32)p>=0x80000000 && (u32)p<=0x80800000-size;}
static u32 frame(void) {return object_timer;}
static int won(void) {return current_file>=3 || progress_get(boss_bit(AREA),1);}

int rare_klump(void* pointer) {
    u8* actor=pointer;
    if (AREA<0 || !valid(actor,0x180) || *(u32*)(actor+0x58)!=187) return 0;
    /* Klump has an extra module at+178. The common enemy AI at+174 owns
     * the reliable spawner link; do not copy Kasplat's module offsets. */
    u8* ai=*(u8**)(actor+0x174);
    if (!valid(ai,0x38)) return 0;
    u8* spawner=*(u8**)ai;
    return valid(spawner,0x48) && spawner[0]==9 && spawner[19]==ENCOUNTER_TRIGGER &&
        *(void**)(spawner+0x18)==actor;
}

typedef struct {
    u16 target_mask,source_mask;
    u8 (*accept)(void*,void*,void*);
    u8 result,contact,stop,padding;
} KlumpContactRule;

#define KLUMP_MELEE_MASK 0xBEC
static void* melee_target;
static u8 impact_played;

static u8 observeMelee(void* target,void* source,void* collision) {
    const KlumpContactRule* rules=(const void*)0x8074B568;
    u16 attack=*(u16*)((u8*)source+0x132);
    if (source==(void*)gPlayerPointer) {
        for (int i=0;i<6;i++) {
            const KlumpContactRule* rule=&rules[i];
            if (rule->result==9 || !(rule->source_mask & attack)) continue;
            if (!rule->accept || rule->accept(target,source,collision)) {
                melee_target=target;
                break;
            }
        }
    }
    /* Observe the strike without consuming the collision. The belly can
     * still connect with a player who lands a punch on this same update. */
    return 0;
}

static const KlumpContactRule big_klump_contacts[]={
    {0xFFFF,KLUMP_MELEE_MASK,observeMelee,0,0,1,0},
    {2,0xFFFF,func_global_asm_80676730,1,12,2,0},
    {0xFFFF,0xFFFF,0,2,2,0,0}
};

void* m4EncounterContactRules(void* table,s16 source_type,s16 source_class,void* target) {
    void* (*native_lookup)(void*,s16,s16)=(void*)func_global_asm_80675E3C;
    if (table==(void*)0x8074B5C8 && source_class==1 && rare_klump(target))
        return (void*)big_klump_contacts;
    return native_lookup(table,source_type,source_class);
}

static void playMeleeImpact(u8* actor) {
    int landed=melee_target==actor;
    melee_target=0;
    if (!gPlayerPointer || hits>=ENCOUNTER_HITS || *(s16*)(actor+0x134)<=0) return;
    /* The attack bit can survive the first frame of Krusha's hurt animation.
     * Rearm on the end of his attack window, not on an animation change. */
    if (!(*(u16*)((u8*)gPlayerPointer+0x132) & KLUMP_MELEE_MASK)) {
        impact_played=0;
        return;
    }
    if (landed && !impact_played) {
        /* The two feedback calls at the start of the native Klump flinch.
         * The star helper uses the current actor, which is this Klump here. */
        void (*star)(void)=(void*)func_global_asm_8072D9D4;
        void (*sound)(void*,s16,u8,s16,u8)=(void*)playSoundAtActorPosition;
        star();
        sound(actor,0x1CA,0xFF,0x7F,0x14);
        impact_played=1;
    }
}

/* Check ownership while the source is live. The hurt initializer can run
 * after the grenade despawns, so retain its identity with the accepted action. */
static int encounterAttack(void* source) {
    if (!valid(source,0x180)) return 0;
    u32 type=*(u32*)((u8*)source+0x58);
    if (type==187) return rare_klump(source);
    if (type!=50) return 0;

    u8* node=*(u8**)0x807FC400;
    for (int n=0;node && n<512;n++,node=*(u8**)(node+0x68)) {
        if (*(void**)(node+0x44)!=source) continue;
        for (int i=0;i<24;i++) if (grenades[i].pointer==node && grenades[i].id==*(u16*)(node+0x5A)) return 1;
        return 0;
    }
    return 0;
}

void m4EncounterActionResult(s16 action,void* source,u8 player,u8 accepted) {
    if (!accepted || player) return;
    hurt_source=0;
    if (AREA<0 || !adventure() || !encounterAttack(source)) return;
    hurt_source=source;hurt_frame=frame();
    hurt_uid=*(u32*)((u8*)source+0x54);hurt_action=action;

}

RECOMP_PATCH s32 func_global_asm_806C9974(u8 player,s8 amount) {
    if (!player && amount<0) {
        u8* cc=*(u8**)0x807FC924;
        u32 gap=frame()-hurt_frame;

        if (amount==-1 && hurt_source && gap<=4 && AREA>=0 &&
            adventure() && valid(cc,0x2B4) &&
            *(s16*)(cc+0x29C)==hurt_action && *(u32*)(cc+0x2A4)==hurt_uid &&
            (!*(void**)(cc+0x2A0) || *(void**)(cc+0x2A0)==hurt_source)) {
            amount=-2;
        }

        hurt_source=0;
    }
    return stock_player_damage(player,amount);
}

/* Match vanilla instrument contact independently of Klump's wider summon
 * radius and whether an encounter is already active. */
int on_krusha_pad(void) {
    extern s16 D_global_asm_807F6240[];
    if (gPlayerPointer->touching_object != 1) return 0;
    int area = AREA;
    if (area < 0) return 0;
    s16 pad = D_global_asm_807F6240[campaign_worlds[area].pad_id];
    return pad >= 0 && *(s16*)((u8*)gPlayerPointer + 0x10C) == pad;
}

void m4EncounterShout(void) {
    if (AREA<0 || !adventure() || current_character_index[0]!=5 ||
        !(D_global_asm_807FC950[5].instrument_bitfield&1) || !gPlayerPointer || won() || pending || dropped) return;

    f32 dx=gPlayerPointer->xPos-PAD_X,dz=gPlayerPointer->zPos-PAD_Z,dy=gPlayerPointer->yPos-PAD_Y;
    if (dx*dx+dz*dz>70*70 || dy < -20 || dy>35) return;
    s32 existing=encounter_drop_index();
    if (existing>=0) {dropped=1;return;}

    u8* spawners=*(u8**)0x807FDC8C;
    int count=*(u16*)0x807FDC88;
    if (count>256 || !valid(spawners,count*0x48)) return;
    for (int i=0;i<count;i++) if (spawners[i*0x48+19]==ENCOUNTER_TRIGGER) {
        if (spawners[i*0x48+0x42]==5 || spawners[i*0x48+0x42]==6) return;
        pending=1;pending_at=frame();recomp_printf("KLUMP summon queued\n");
        return;
    }
}

RECOMP_PATCH void func_global_asm_80675DD0(void* target,void* source) {
    if (!rare_klump(target)) {stock_damage(target,source);return;}
    u8* actor=target;
    u8* context=(void*)0x807FBB70;
    u32 type=valid(source,0x180) ? *(u32*)((u8*)source+0x58) : 0;
    u32 uid=valid(source,0x180) ? *(u32*)((u8*)source+0x54) : 0;

    int seen=0;
    for (int i=0;i<hits;i++) if (hit_ids[i]==uid) seen=1;

    if (!adventure() || type!=171 || seen || hits>=ENCOUNTER_HITS || *(s16*)(actor+0x134)<=0) {
        /* One native explosion can test several collision shapes. Preserve
         * the accepted hurt/death result on its second contact; clearing it
         * here would leave a zero-health Klump alive after the eighth hit. */
        context[0x200]=hits>=ENCOUNTER_HITS ? 9 : (type==171 && seen ? 4 : 0);
        return;
    }
    hit_ids[hits++]=uid;recomp_printf("KLUMP hit=%d uid=%x\n",hits,uid);
    *(s16*)(actor+0x134)=ENCOUNTER_HITS-hits;
    context[0x200]=hits==ENCOUNTER_HITS ? 9 : 4;

}

static void steer(actorData* actor, int bearing, int turn, int routeBearing) {
    int reverse=actor->hSpeed<0 ? 2048 : 0;
    int heading=actor->next_facing_angle+reverse;
    int delta=((heading-bearing+2048)&4095)-2048;
    if (delta<=-turn || delta>=turn) return;
    int left=((heading-routeBearing)&4095)>=2048;
    actor->next_facing_angle=(bearing+(left ? -turn : turn)+reverse)&4095;
    if (actor->control_state==1 || actor->control_state==35)
        actor->facing_angle=actor->next_facing_angle;
}

static s16 obstacleBearing(f32 x,f32 z) {
    s16 (*angle)(f32,f32,f32,f32)=func_global_asm_80665DE0;
    return angle(x,z,0,0);
}

static const struct {s16 map,x,y,z;} m5Trunks[]={
    {7,1895,280,3945},
    {7,1409,280,3999},
    {7,1800,280,4218},
    {38,2358,116,1004},
    {38,2494,116,1037},
    {38,2462,116,878},
    {38,2775,120,1167},{34,3155,500,931},
};
typedef struct {
    s16 x,z,minY,maxY;
    u8 edges[8];
} BuildingFootprint;

/* The first four normals follow the world axes and the last four are diagonals.
 * Each heading points inward; the steering step turns away from it. */
static const struct {s8 x,z; s16 bearing;} normals[] = {
    {1,0,3072},{-1,0,1024},{0,1,2048},{0,-1,0},
    {1,-1,3584},{-1,1,1536},{-1,-1,512},{1,1,2560}
};
/* Factory block tower has seven outside faces. Caves setup object 60 includes
 * Candy's porch and walls at Big Klump's torso height. Distances are X/Z
 * projections from the building center; zero means the face is unused. */
static const BuildingFootprint tower={2416,1297,1000,1065,{100,100,100,100,160,160,120,0}};

static const BuildingFootprint shop={3282,2177,80,160,{63,61,70,69,77,93,114,99}};

static void steerPastBuilding(actorData* actor, const BuildingFootprint* building) {
    if (actor->yPos<building->minY || actor->yPos>building->maxY) return;
    f32 x=actor->xPos-building->x, z=actor->zPos-building->z;
    f32 clearance=-1000;
    int bearing=0;
    for (int i=0;i<8;i++) {
        if (!building->edges[i]) continue;
        f32 gap=normals[i].x*x+normals[i].z*z-building->edges[i];
        if (i>=4)
            gap*=0.70710678f;
        if (gap>46) return;
        if (gap>clearance) {clearance=gap;bearing=normals[i].bearing;}
    }
    /* Use the center to pick a consistent route along successive faces,
     * including when Krusha waits directly opposite a long flat wall. */
    int turn=1024+(int)((26-clearance)*28);
    if (turn>1600) turn=1600;
    steer(actor,bearing,turn,obstacleBearing(-x,-z));
}

static void m5SteerPastScenery(actorData* actor) {
    if (actor->hSpeed==0) return;
    if (current_map==26 || current_map==72) {
        steerPastBuilding(actor,current_map==26?&tower:&shop);
        return;
    }
    for (int i=0;i<sizeof(m5Trunks)/sizeof(m5Trunks[0]);i++) {
        if (m5Trunks[i].map!=current_map) continue;
        f32 height=actor->yPos-m5Trunks[i].y;
        if (height < -25 || height > 105) continue;
        f32 x=m5Trunks[i].x-actor->xPos, z=m5Trunks[i].z-actor->zPos;
        f32 distance2=x*x+z*z;
        if (distance2>46*46) continue;
        int bearing=obstacleBearing(x,z);
        steer(actor,bearing,1328-(int)(distance2*0.45f),bearing);
        return;
    }
}
static actorData* walkingKlump;

RECOMP_PATCH void func_global_asm_806651FC(actorData* actor) {
    void (*walk)(actorData*)=(void*)stock_walk;
    if (actor==walkingKlump) m5SteerPastScenery(actor);
    walk(actor);
}

extern void (*D_global_asm_8074C0A0[])(void);
static void (*original_klump_update)(void);
static void rare_klump_update(void) {
    u8* actor=*(u8**)0x807FBB40;
    void (*native)(void)=original_klump_update;
    if (!rare_klump(actor)) {native();return;}
    if (!adventure() || won()) {
        /* This is a character-spawner actor, not a free-standing effect.
         * Deleting it here leaves spawner state5/6 pointing at freed memory
         * if its GB is collected before the death animation finishes. The
         * native manager80727958 owns state40 retirement: unlink movement
         * box, finish model cleanup, delete actor and advance spawner state. */
        actor[0x154]=0x40;
        actor[0x155]=0;
        return;
    }
    u8* context=(void*)0x807FBB70;
    /* Shouts use the spawner's native instrument-immunity bit. Other instant
     * kill flags (shockwave/slam) must not bypass the eight-projectile fight. */
    context[0x15]=0;
    if (hits<ENCOUNTER_HITS && context[0x200]==9) context[0x200]=0;
    playMeleeImpact(actor);
    walkingKlump=(actorData*)actor;
    native();
    walkingKlump=0;

}

RECOMP_PATCH void func_global_asm_8069084C(s16 type,s16 model,f32 scale,s16 angle,f32 forward,f32 vertical,void* parent) {
    void (*native)(s16,s16,f32,s16,f32,f32,void*)=(void*)stock_throw;
    if (type!=50 || !rare_klump(parent)) {native(type,model,scale,angle,forward,vertical,parent);return;}
    /* Native Klump aims along its body yaw but releases at its right hand.
     * At this scale that lateral offset is conspicuous. Aim the middle round
     * from the actual release point to the player. */
    f32 x=*(f32*)0x807FC7B0,y=*(f32*)0x807FC7B4,z=*(f32*)0x807FC7B8;
    /* Clear the enlarged body even on a low throw. */
    f32 release_y=y+32.0f;
    s16 (*toward)(f32,f32,f32,f32)=(void*)func_global_asm_80665DE0;
    void (*origin)(f32,f32,f32)=(void*)func_global_asm_806907F0;
    if (gPlayerPointer) {
        f32 dx=gPlayerPointer->xPos-x, dz=gPlayerPointer->zPos-z;
        angle=toward(gPlayerPointer->xPos,gPlayerPointer->zPos,x,z);
        /* Cross the target at torso height in about 20 game updates. The
         * native grenade moves 0.65 * forward / 40 per update and loses
         * 20 vertical speed each update. Aim once, so a sidestep still works. */
        forward=sqrtf(dx*dx+dz*dz)/(0.65f*0.5f);
        vertical=190.0f+2.0f*(gPlayerPointer->yPos+18.0f-release_y);
        if (forward>960.0f) forward=960.0f;
        if (vertical>220.0f) vertical=220.0f;
        if (vertical<0.0f) vertical=0.0f;
    }
    int launched=0;
    for (int n=-1;n<=1;n++) {
        u8 *previous=*(u8**)0x807FC400;
        origin(x,release_y,z);
        native(type,model,scale,(angle+n*170)&4095,forward,vertical,parent);
        u8* node=*(u8**)0x807FC400;
        if (node && node!=previous) {
            launched++;
            for (int i=0;i<24;i++) if (!grenades[i].pointer) {
                grenades[i].pointer=node;grenades[i].id=*(u16*)(node+0x5A);break;
            }
        }
    }
    /* The native origin is shared scratch state, not owned by this enemy. */
    origin(x,y,z);
    recomp_printf("KLUMP volley=%d\n",launched);
}

int m4EncounterDrop(void* enemy) {
    if (!rare_klump(enemy)) return 0;
    if (dropped || won() || hits!=ENCOUNTER_HITS) return 1;
    u8* actor=enemy;
    f32 x=*(f32*)(actor+0x7C),y=*(f32*)(actor+0x80)+30,z=*(f32*)(actor+0x84);
    int (*floor)(f32,f32,f32*)=(void*)func_global_asm_80667110;
    if (floor(x,z,&y)) y+=4;
    if (D_global_asm_80747D70 >= D_global_asm_807F614A) return 1;
    int pickup=func_global_asm_80632630(9,x,y,z,0,0);
    if (pickup>=0) {
        recomp_printf("KLUMP dropped GB runtime=%d\n",pickup);
        playSong(20,1.0f); /* Native short GB-appearance cue, once per drop. */
        dropped=1;
    }
    return 1;
}

RECOMP_PATCH void func_global_asm_80693EC0(void) {
    u8* actor=*(u8**)0x807FBB40;
    void (*native)(void)=(void*)stock_grenade;
    m4GrenadeVisualScope=0;
    if (AREA>=0 && adventure()) {
        u8* node=*(u8**)0x807FC400;
        for (int n=0;node && n<512;n++,node=*(u8**)(node+0x68)) {
            if (*(void**)(node+0x44)!=actor) continue;
            for (int i=0;i<24;i++) if (grenades[i].pointer==node && grenades[i].id==*(u16*)(node+0x5A)) {
                *(s16*)(actor+0x136)=2 * *(s16*)(0x8074D0C4+50*4+2);
                m4GrenadeVisualScope=1;
            }
            break;
        }
    }
    native();
    m4GrenadeVisualScope=0;
}

RECOMP_CALLBACK("*",dk64recomp_every_frame) void encounter_tick(void) {
    if (current_map!=previous_map || frame()<previous_frame) {
        pending=dropped=hits=0;
        hurt_source=0;
        melee_target=0;impact_played=0;
        for (int i=0;i<24;i++) grenades[i].pointer=0;
    }
    previous_map=current_map;previous_frame=frame();
    if (hurt_source && frame()-hurt_frame>4) hurt_source=0;
    if (AREA<0 || !adventure() || (global_properties_bitfield&2)) return;
    /* Resolve queued native grenade nodes by pointer AND native spawner ID;
     * never follow a freed parent or retain an unvalidated actor address. */
    for (int i=0;i<24;i++) if (grenades[i].pointer) {
        u8* node=*(u8**)0x807FC400;int found=0;
        for (int j=0;node && j<512;j++,node=*(u8**)(node+0x68)) {
            if (node!=grenades[i].pointer || *(u16*)(node+0x5A)!=grenades[i].id) continue;
            found=1;u8* a=*(u8**)(node+0x44);
            if (a && *(u32*)(a+0x58)==50) {
                s16 native_damage=*(s16*)(0x8074D0C4+50*4+2);
                *(s16*)(a+0x136)=native_damage*2;
            }
            break;
        }
        if (!found) grenades[i].pointer=0;
    }
    if (!pending || won() || !gPlayerPointer || gPlayerPointer->control_state==0x67 || frame()-pending_at<3) return;
    u8* spawners=*(u8**)0x807FDC8C;int count=*(u16*)0x807FDC88;
    if (count>256 || !valid(spawners,count*0x48)) return;
    for (int i=0;i<count;i++) {
        u8* record=spawners+i*0x48;
        if (record[19]!=ENCOUNTER_TRIGGER) continue;
        if (record[0x42]==5 || record[0x42]==6) {pending=0;return;}
        if (!spawnActor(187,0xEE)) return;
        if(D_global_asm_8074C0A0[187]!=rare_klump_update){
            original_klump_update=D_global_asm_8074C0A0[187];
            D_global_asm_8074C0A0[187]=rare_klump_update;
        }
        u8* actor=*(u8**)0x807FBB44;
        void (*init)(void*,void*)=(void*)func_global_asm_80726744;
        if(current_map==34){
            extern int isFlagSet(short,int);
            if(isFlagSet(0x1be,0) && isFlagSet(0x1c3,0)){*(s16*)(record+4)=3075;*(s16*)(record+8)=895;}
        }
        init(actor,record);
        /* All rare spawners use size 80. Keep the fractional adjustment on
         * all three model axes, shared by native collision and shadow helpers. */
        u8* animation=*(u8**)(actor+4);
        for (int axis=0;axis<3;axis++) *(f32*)(animation+0x34+axis*4)*=0.92f * 0.95f;
        *(u16*)(record+0x46)|=0x44; /* native: force loaded, instrument immune */
        *(s16*)(actor+0x134)=ENCOUNTER_HITS;
        *(s16*)(actor+0x136)=2 * *(s16*)(0x8074D0C4+187*4+2);
        pending=0;hits=0;
        melee_target=0;impact_played=0;

        recomp_printf("KLUMP spawned hp=8 fence=%d home=%d,%d\n",record[14],*(s16*)(record+4),*(s16*)(record+8));return;
    }
}

/* Redirect just the actor contact call in DK64's collision scan. Asset
 * Expansion can then own 80675810 and dispatch its extended actor types.
 * Hooking 80675810 directly can crash Rekongpiled 1.0.3 during hook
 * regeneration when Asset Expansion is absent. */
extern void native_contact_scan(void*),func_global_asm_80675810(void*,void*);
RECOMP_PATCH void func_global_asm_806794EC(void *actor){
    native_contact_scan(actor);
}

static void *collision_target;
void krusha_actor_contact(void *target,void *collision){
    extern int silver_balloon_slot(u8*);
    static const u32 silver_rules[]={0x00ab0000,0x8074bf24,0,0};
    if(silver_balloon_slot(target)>=0){
        if(!sixth_player())return;
        const u32 **rules=(void*)0x8074ca9c;
        const u32 *previous=*rules;
        *rules=silver_rules;stock_collide(target,collision);*rules=previous;
        return;
    }
    if(sixth_player()){
        u32 type=*(u32*)((u8*)target+0x58);
        if(type==61){
            // The rock has one native carry/throw branch for Chunky. Add
            // actor 7 only for this collision, leaving the actor table intact.
            static const u32 boulder_rules[]={0x00060000,0x8074afdc,0x00070000,0x8074afdc,
                0xffff0000,0x8074b000,0xfffd0000,0x8074ac28,0,0};
            const u32 **rules=(void*)0x8074c7ec;
            const u32 *previous=*rules;
            *rules=boulder_rules;stock_collide(target,collision);*rules=previous;
            return;
        }
        if(type==91 || (type>=111 && type<=114))return;
    }
    /* Only Big Klump needs the custom melee lookup below. All other
     * contacts, including extended actors, use the active handler. */
    if (*(u32*)((u8*)target+0x58)!=187 || !rare_klump(target)) {
        func_global_asm_80675810(target,collision);
        return;
    }
    void *saved=collision_target;
    collision_target=target;stock_collide(target,collision);collision_target=saved;
}
void *klump_contact_lookup(void *table,s16 type,s16 group){
    return m4EncounterContactRules(table,type,group,collision_target);
}
RECOMP_PATCH void func_global_asm_806A5C60(void *enemy){
    extern int kasplat_drop(void*);
    if (!kasplat_drop(enemy) && !m4EncounterDrop(enemy))stock_drop(enemy);
}
RECOMP_CALLBACK("*",recomp_on_map_load) void encounter_map_changed(void){
    if(D_global_asm_8074C0A0[187]==rare_klump_update)
        D_global_asm_8074C0A0[187]=original_klump_update;
    previous_map=-1;walkingKlump=0;collision_target=0;m4GrenadeVisualScope=0;
}
typedef struct {
    u32 id; u8 across,down,flags,codec; u32 rgba;
    u8 animated,table; u16 width,height,frames; u16 images[16];
} KlumpGrenadeSprite;
static const KlumpGrenadeSprite grenade={
    0x4B520142,1,1,0,2,0xFFFFFFFF,0,1,32,32,16,
    {7732,7733,7734,7735,7736,7737,7738,7739,
     7740,7741,7742,7743,7744,7745,7746,7747}
};
void klump_grenade_color(u8 r,u8 g,u8 b,u8 a) {
    void (*native)(u8,u8,u8,u8)=changeActorColor;
    if (m4GrenadeVisualScope) r=g=b=255;
    native(r,g,b,a);
}
void* klump_grenade_sprite(const void* sprite,f32 scale,void* actor,s32 bone,u8 mode) {
    void* (*native)(const void*,f32,void*,s32,u8)=func_global_asm_80714C08;
    if (m4GrenadeVisualScope) sprite=&grenade;
    return native(sprite,scale,actor,bone,mode);
}

/* The snack is a native idle-particle actor, not a thrown actor50 or a belt
 * texture. Retain its native attachment, parent UID and deletion lifecycle;
 * scope only the constructor's color/sprite calls to the rare parent. */
RECOMP_PATCH void func_global_asm_806192A4(void* parent) {
    void (*native)(void*)=stock_snack;
    u8 previous=m4GrenadeVisualScope;
    m4GrenadeVisualScope=rare_klump(parent);
    native(parent);
    m4GrenadeVisualScope=previous;
}
/* Keep the native grenade's80690C60 call and NULL argument untouched. A
 * non-NULL sprite there enters player-only homing/camera logic; enemy actors
 * do not have that player data. Recoloring needs no trail/homing change. */
