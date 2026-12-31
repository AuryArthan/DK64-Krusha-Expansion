#include "modding.h"
#include "spot.h"
#include "barrel-motion.h"
typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
struct blob { u8 *ptr; int size; };
#include "assets.h"
#include "mirror-variants.h"
#include "mirror-replacements.h"
#include "campaign-worlds.h"
#define BLOB(name) {asset_##name,sizeof(asset_##name)}
static const struct blob campaign_assets[][4]={
    {BLOB(aztec_full),BLOB(aztec_locked),BLOB(aztec_paths),BLOB(aztec_spawners)},
    {BLOB(factory_full),BLOB(factory_locked),BLOB(factory_paths),BLOB(factory_spawners)},
    {BLOB(galleon_full),BLOB(galleon_locked),BLOB(galleon_paths),BLOB(galleon_spawners)},
{BLOB(forest_full),BLOB(forest_locked),BLOB(forest_paths),BLOB(forest_spawners)},
{BLOB(caves_full),BLOB(caves_locked),BLOB(caves_paths),BLOB(caves_spawners)},
{BLOB(castle_full),BLOB(castle_locked),BLOB(castle_paths),BLOB(castle_spawners)},
};
extern int current_map,isFlagSet(short,int);
int progress_get(int bit,int width);
int campaign_area(int map){
    // The pinned live recompiler rejects a sparse switch whose default label
    // lands at a callback boundary. A short registry scan has no jump table.
    #pragma clang loop unroll(disable)
    for(int w=0;w<CAMPAIGN_COUNT;w++)if(campaign_worlds[w].map==map)return w;
    return -1;
}
// v1.2.0 requires all five keys, their five opened locks, and the final rescue.
int krusha_recruited(void){return progress_get(496,11)==0x7ff;}
extern u8 game_mode, cc_number_of_players, current_file, current_character_index[];
extern u8 *gPlayerPointer, *gCurrentActorPointer, *gLastSpawnedActor;
#define FIELD(type,p,off) (*(type*)((u8*)(p)+(off)))
int adventure(void) {
    return game_mode == 6 && cc_number_of_players == 1 && current_map != 80 &&
        current_map != 107 && current_map != 109 && current_map != 190 && current_map != 192;
}
// Optional control mods can query the active file without reading its EEPROM layout.
RECOMP_EXPORT int krusha_tag_slot_available(void){
    return adventure() && current_file<3 && krusha_recruited();
}
// The v1.2.0 enlargement is visual. Restore the actor's real transform
// before movement or doorway code uses it. Funky's sale uses stock scale.
extern int stock_bones(void*);
RECOMP_PATCH int func_global_asm_80614A64(u8 *actor){
    int type=FIELD(int,actor,0x58);
    if(current_map==216 && type==334){
        extern void krushaPrisonKeyBones(void*);
        int result=stock_bones(actor);
        krushaPrisonKeyBones(actor);
        return result;
    }
    extern int rare_klump(void*);
    if(type==187 && rare_klump(actor)){
        float y=FIELD(float,actor,0x40);FIELD(float,actor,0x40)=y-1.04f;
        int result=stock_bones(actor);FIELD(float,actor,0x40)=y;return result;
    }
    extern float krushaPrisonVisualScale(void*),krushaPrisonTinyStaging[];
    float scale=krushaPrisonVisualScale(actor);
    int staged=scale!=1;
    if(!staged && (!adventure() || current_map==1 || !((type==7 && actor==gPlayerPointer) ||
       (type==316 && current_map!=216 && FIELD(u16*,actor,0x174) && *FIELD(u16*,actor,0x174)==7))))
        return stock_bones(actor);
    float *matrix=(float*)(actor+0xc),saved[9],position[3];
    if(staged)for(int i=0;i<3;i++){position[i]=matrix[12+i];matrix[12+i]+=krushaPrisonTinyStaging[i];}
    for(int row=0;row<3;row++)for(int col=0;col<3;col++){
        saved[3*row+col]=matrix[4*row+col];matrix[4*row+col]*=staged?scale:1.1f;
    }
    int result=stock_bones(actor);
    if(staged)for(int i=0;i<3;i++)matrix[12+i]=position[i];
    for(int row=0;row<3;row++)for(int col=0;col<3;col++)matrix[4*row+col]=saved[3*row+col];
    return result;
}
// Keep the shared model loader available to graphics mods. Route only
// the initial model request through our cache variant selection.
extern int native_actor_setup(void *actor, u16 model);
extern void *func_global_asm_80612E90(void *actor, int model, u8 flags);
RECOMP_PATCH int func_global_asm_806134B4(void *actor, u16 model) {
    return native_actor_setup(actor, model);
}

void *krusha_load_actor_model(void *actor, int model, u8 flags) {
    // The spawner reloads tag barrels directly with variant zero. Reserve
    // that variant for Adventure barrels and keep stock barrels separate.
    if (model==193) {
        if (!adventure()) flags|=0x40;
    } else if ((model==219 || model==239 || (current_map==216 && (unsigned)(model-240)<=10)) && adventure()) {
        flags|=0x40;
    }
    return func_global_asm_80612E90(actor, model, flags);
}
extern int mirror_enabled(void),mirror_scene(void);
static int mirror_texture_token(unsigned id) {
    return id-8100<14 || id-8122<57 || id-7900<29 || id-7950<10 || id-8202<2;
}

static struct blob mirror_texture(int table, unsigned id, int reflected) {
    // A mirrored display list can retain a private texture ID during a map
    // transition. Always resolve those IDs. Only replace stock IDs in play.
    if (table == 25) {
        if (id-8100<14) return mirror_print[id-8100];
        if (id-8122<57) return mirror_world[id-8122];
        if (id-7900<29) return mirror_extra[id-7900];
        if (id-7950<10) return mirror_book[id-7950];
        if (id-8202<2) return mirror_lobby_face[id-8202];
    }
    if (table == 14 && id-8179<4) return mirror_race[id-8179];
    if (table == 7 && reflected) {
        if (current_map==42 && (id==0x247 || id==0x24e))
            return mirror_lobby_question[id==0x24e];
        if (current_map==4 && (id==0x151 || id-0x156<5))
            return mirror_mine[id==0x151 ? 0 : id-0x155];
        if (current_map==29 && id-0x23b<3) return mirror_shed[id-0x23b];
        if (current_map==42 || current_map==169 || current_map==173 || current_map==174 ||
            current_map==175 || current_map==178 || current_map==193 || current_map==194) {
            if (id-0x14a<2) return mirror_door[id-0x14a];
            if (id-0x1f8<6) return mirror_door[2+id-0x1f8];
        }
    }
    return (struct blob){0,0};
}

RECOMP_CALLBACK("*",recomp_on_asset_file_load_override)
void prototype_asset(int table,int id,u8 **data,int *size) {
    extern void mirror_note_asset_request(int,int);
    mirror_note_asset_request(table,id);
    struct blob asset = {0,0};
    int area=campaign_area(current_map), file_world=campaign_area(id);
    if(table==9 && id==42 && game_mode==6)asset=(struct blob)BLOB(lobby_setup);
    else if(table==14 && id==7200 && current_map==15 && adventure())asset=(struct blob)BLOB(snide_board);
    else if(table==10 && id==42 && game_mode==6 && krusha_recruited())asset=(struct blob)BLOB(lobby_script);
    else if(current_map==42 && table==4 && id==0xad && adventure())asset=krusha_recruited()?(struct blob)BLOB(lobby_pad):(struct blob)BLOB(lobby_locked);
    else if(table==25 && id==8200)asset=(struct blob)BLOB(lobby_left);
    else if(table==25 && id==8201)asset=(struct blob)BLOB(lobby_right);
    else if(table==12 && id==8 && adventure() && current_map==5 && current_character_index[0]==5)
        asset=(struct blob)BLOB(cranky_text);
    else if (table==12 && id==9 && adventure() && current_map==25 && current_character_index[0]==5)
        asset=(struct blob){asset_candy_text,sizeof(asset_candy_text)};
    else if(table==25 && id==7600)asset=(struct blob){asset_shout0,sizeof(asset_shout0)};
    else if(table==25 && id==7601)asset=(struct blob){asset_shout1,sizeof(asset_shout1)};
    else if (area>=0 && adventure() && table==4 && id==46) asset=(struct blob){asset_cage,sizeof(asset_cage)};
    else if (area>=0 && adventure() && table==4 && id==9) asset=(struct blob){asset_gold,sizeof(asset_gold)};
    else if(table==23 && id==34 && adventure())asset=(struct blob){asset_isles_exits,sizeof(asset_isles_exits)};
    else if(id==216 && adventure() && table==23)asset=(struct blob){asset_room_exits,sizeof(asset_room_exits)};
    else if(id==216 && adventure() && table==1)asset=(struct blob){asset_room_geo,sizeof(asset_room_geo)};
    else if(id==216 && adventure() && table==2)asset=(struct blob){asset_room_walls,sizeof(asset_room_walls)};
    else if(id==216 && adventure() && table==3)asset=(struct blob){asset_room_floors,sizeof(asset_room_floors)};
    else if(id==216 && adventure() && table==18)asset=(struct blob){asset_room_door,sizeof(asset_room_door)};
    else if(current_map==216 && table==5 && (unsigned)(id-239)<5)asset=prisonlock[id-239];
    else if(current_map==216 && table==5 && (unsigned)(id-244)<5)asset=turnkey[id-244];
    else if(current_map==216 && table==14 && (unsigned)(id-10200)<80)asset=hintkey[id-10200];
    else if((table==14 || table==25 || table==7) && (unsigned)(id-8000)<75)asset=iconturn[id-8000];
    else if((table==14 || table==25 || table==7) && (unsigned)(id-7250)<5)asset=iconfront[id-7250];
    else if(current_map==216 && table==14 && (unsigned)(id-7202)<8)asset=banana[id-7202];
    else if(current_map==216 && table==5 && id==249)asset=(struct blob){asset_prison_cage,sizeof(asset_prison_cage)};
    else if(current_map==216 && table==25 && (unsigned)(id-7850)<10)asset=locktex[id-7850];
    else if(table==4 && id==59 && current_map==34 && adventure())asset=(struct blob){asset_prison_shell,sizeof(asset_prison_shell)};
    else if(table==25 && (unsigned)(id-7800)<9)asset=prisontex[id-7800];
    else if(table==25 && (unsigned)(id-7820)<8)asset=roomtex[id-7820];
    else if(table==9 && id==34 && game_mode==6)asset=isFlagSet(0x1b0,0)?(struct blob)BLOB(isles_postgame):(struct blob)BLOB(isles_campaign);
    else if(table==16 && id==34 && game_mode==6)asset=(struct blob)BLOB(isles_spawners);
    else if(table==16 && id==178 && game_mode==6)asset=(struct blob)BLOB(lobby_spawners);
    else if(table==9 && id==64 && game_mode==6 && krusha_recruited())asset=(struct blob)BLOB(mushroom_full);
    else if(current_map==34 && table==4 && id>=60 && id<=65 && id!=61 && adventure())
        asset=keymodel[id==60?0:id-61];
    else if(table==25 && (unsigned)(id-7840)<5)asset=keypalette[id-7840];
    else if(table==9 && id==7 && game_mode==6){
        int cage=!progress_get(434,1),pad=!progress_get(433,1);
        if(!krusha_recruited())asset=(struct blob){asset_japes_locked_setup,sizeof(asset_japes_locked_setup)};
        else if(cage && pad)asset=(struct blob){asset_japes_setup,sizeof(asset_japes_setup)};
        else if(pad)asset=(struct blob){asset_japes_pad_setup,sizeof(asset_japes_pad_setup)};
        else if(cage)asset=(struct blob){asset_japes_cage_setup,sizeof(asset_japes_cage_setup)};
        else asset=(struct blob){asset_japes_silver_setup,sizeof(asset_japes_silver_setup)};
    }
    else if(table==5 && id==54 && adventure())asset=(struct blob){asset_kasplat,sizeof(asset_kasplat)};
    else if(table==25 && id==7400)asset=(struct blob){asset_spent_hair,sizeof(asset_spent_hair)};
    else if(table==25 && id==7401)asset=(struct blob){asset_silver_hair,sizeof(asset_silver_hair)};
    else if(kasplat_area(current_map)>=0 && adventure() && table==4 && id==7)asset=(struct blob){asset_blueprint_model,sizeof(asset_blueprint_model)};
    else if((table==7 || table==25) && (unsigned)(id-7500)<8)asset=blueprint[id-7500];
    else if(file_world>0 && file_world<7 && game_mode==6 && (table==9 || table==15 || table==16)){
        const struct blob *files=campaign_assets[file_world-1];
        if(table==9)asset=files[krusha_recruited()?0:1];
        else if(table==16)asset=files[3];
        else if(krusha_recruited())asset=files[2];
    }
    else if(table==15 && id==7 && game_mode==6)asset=(struct blob){asset_japes_paths,sizeof(asset_japes_paths)};
    else if(area>=0 && adventure() && table==4 && id==4)asset=(struct blob){asset_bunch_model,sizeof(asset_bunch_model)};
    else if((table==7 || table==25) && (unsigned)(id-7201)<12)asset=bunch[id-7201];
    else if(table==25 && (unsigned)(id-7300)<8)asset=balloon[id-7300];
    else if(table==16 && id==7 && game_mode==6)asset=(struct blob){asset_japes_spawners,sizeof(asset_japes_spawners)};
    else if(area>=0 && adventure() && table==4 && id==42)asset=(struct blob){asset_shout_pad,sizeof(asset_shout_pad)};
    else if(area>=0 && adventure() && table==5 && id==0xed)asset=(struct blob){asset_rare_klump,sizeof(asset_rare_klump)};
    else if(table==25 && (unsigned)(id-7420)<16)asset=armor[id-7420];
    else if((table==25 || table==7) && (unsigned)(id-7732)<16)asset=grenade[id-7732];
    else if (table==13 && id==0) asset=(struct blob){asset_demo,sizeof(asset_demo)};
    else if (table==8 && id==1 && adventure() && current_character_index[0]==5 && !progress_get(507,1))
        asset=(struct blob){asset_sale_camera,sizeof(asset_sale_camera)};
    else if (silver_area(current_map)>=0 && adventure() && table==4 && id==6) asset=(struct blob){asset_coin_model,sizeof(asset_coin_model)};
    else if ((table==7 || table==25) && (unsigned)(id-7108)<8) asset=coin[id-7108];
    else if ((table==7 || table==25) && (unsigned)(id-7116)<8) asset=ledger_bp[id-7116];
    else if(table==4 && (id==49 || id==56) && adventure())asset=id==49?(struct blob)BLOB(lime_drop):(struct blob)BLOB(homing_drop);
    // The crate's flying Model2 drops read the same RGBA frames from the
    // uncompressed sprite table that projectiles and the HUD read from 25.
    else if((table==7 || table==25) && (unsigned)(id-7716)<16)asset=homing[id-7716];
    else if((table==7 || table==25) && (unsigned)(id-7700)<16)asset=rounds[id-7700];
    else if (table == 5 && id == 0xda && adventure()) {
        asset = (struct blob){asset_krusha,sizeof(asset_krusha)};
        recomp_printf("PROTO detailed actor map=%d\n",current_map);
    } else if (table==5 && id==0xc0 && adventure()) {
        asset=krusha_recruited()?(struct blob){asset_barrel,sizeof(asset_barrel)}:
                                 (struct blob){asset_locked_exterior,sizeof(asset_locked_exterior)};
    }
    else if(table==5 && id==0xee && adventure())asset=(struct blob){asset_locked_display,sizeof(asset_locked_display)};
    else if(table==25 && id==7830)asset=(struct blob){asset_locked_silver,sizeof(asset_locked_silver)};
    else if(table==5 && id==0xec && adventure())asset=(struct blob)BLOB(ring_model);
    else if(table==25 && (unsigned)(id-7003)<6)asset=ring_tex[id-7003];
    else if (table==25 && id==7001) asset=(struct blob){asset_face0,sizeof(asset_face0)};
    else if (table==25 && id==7002) asset=(struct blob){asset_face1,sizeof(asset_face1)};
    else if (table == 25 && (unsigned)(id-10000)<21) asset=skin[id-10000];
    else if (silver_area(current_map)>=0 && adventure() && table==4 && id==2) asset=(struct blob){asset_silver,sizeof(asset_silver)};
    else if ((table==7 || table==25) && (unsigned)(id-7100)<8) asset=banana[id-7100];
    int reflected=mirror_scene();
    if (!asset.size && mirror_enabled()) asset=mirror_texture(table,id,reflected);
    if (reflected) {
        if (asset.size && (table==1 || table==4 || table==5)) {
            for (unsigned i=0; i<sizeof(mirror_variants)/sizeof(*mirror_variants); i++) {
                if (asset.ptr!=mirror_variants[i].normal) continue;
                asset.ptr=mirror_variants[i].reflected;
                break;
            }
        } else if (!asset.size) {
            if (table==9 && id==16) asset=(struct blob)BLOB(mirror_tiny_cage_setup);
            if (!asset.size && table==4) {
                for (unsigned i=0; i<sizeof(mirror_replacements)/sizeof(*mirror_replacements); i++) {
                    if (mirror_replacements[i].id==id && mirror_replacements[i].table==table) {
                        asset=mirror_replacements[i].asset;
                        break;
                    }
                }
            }
        }
    }
    if (asset.size) { *data=asset.ptr; *size=asset.size; }
}

/* The host allocates a unique copy for each asset-load override and returns
 * before registering the copy in the native pointer-table cache. A release
 * of such a copy must still free it, but it has no cache slot to clear. */
extern int func_global_asm_8066B9F4(void *data);
extern void func_global_asm_8066BC00(void *data,int *table,int *slot);
extern void func_global_asm_8066B4AC(int table,int slot,void *data);
extern void func_global_asm_8061134C(void *data),_free(void *data);
extern u8 D_global_asm_807F967D;
extern void *getPointerTableFile(int,u32,int,int);
extern void func_global_asm_8066B8C8(void*,int,int);
extern int stock_model_textures(void*,void*,void*,u8);
// Model2 stores its texture IDs again when a prop leaves view. Host overrides
// bypass the native identity tree. Register the private pad portraits and key palettes
// there, without indexing outside the original table-25 slot array.
static int private_texture(int table,u32 slot){return table==25 && ((slot>=7003 && slot<=7008) || (slot>=7800 && slot<7809) || (slot>=7820 && slot<7828) || (slot>=7700 && slot<7732) || slot==7434 || slot==7435 || (slot>=7840 && slot<7845) || mirror_texture_token(slot));}
void *streamed_model_texture(int table,u32 slot,int immediate,int unique){
    void *p=getPointerTableFile(table,slot,immediate,unique);
    if(p && private_texture(table,slot))func_global_asm_8066B8C8(p,table,slot);
    return p;
}
typedef struct {u32 opcode, image;} TextureCommand;

// World chunks recover the file ID from the native identity index as they
// stream out. Register private textures at each geometry loader that owns them.
RECOMP_PATCH TextureCommand *func_global_asm_80653DF0(TextureCommand *dl,TextureCommand *end,s16 limit){
    for (int loaded=0; dl!=end && loaded<limit; dl++) {
        if (dl->opcode>>24==0xfd && (dl->image & 0x0f000000)==0) {
            dl->image=(u32)streamed_model_texture(25,dl->image,0,0);
            loaded++;
        }
    }
    return dl;
}

RECOMP_PATCH void func_global_asm_806133C8(TextureCommand *dl,TextureCommand *end){
    for (; dl!=end; dl++) {
        if (dl->opcode>>24==0xfd && (dl->image & 0x0f000000)==0)
            dl->image=(u32)streamed_model_texture(25,dl->image,0,0);
    }
}

RECOMP_PATCH void func_global_asm_8062F3A0(TextureCommand *dl,TextureCommand *end){
    for (; dl!=end; dl++) {
        if (dl->opcode>>24==0xfd && (dl->image & 0x0f000000)==0)
            dl->image=(u32)streamed_model_texture(25,dl->image,1,0);
    }
}

RECOMP_PATCH int func_global_asm_80636EFC(void *start,void *end,void *animated,u8 flags){
    return stock_model_textures(start,end,animated,flags);
}
RECOMP_PATCH void func_global_asm_8066B434(void *data,int site,int kind) {
    if (func_global_asm_8066B9F4(data)==0) {
        int table=-1,slot=-1;
        func_global_asm_8066BC00(data,&table,&slot);
        if (table>=0 && slot>=0 && !private_texture(table,slot)) func_global_asm_8066B4AC(table,slot,0);
        if (D_global_asm_807F967D) _free(data);
        else func_global_asm_8061134C(data);
    }
    D_global_asm_807F967D=0;
}

typedef struct {
    u8 *player; u16 timer; s8 selected,previous;
    u8 *actors[5], *spotlight; s8 direction;
} Barrel;
const struct { s16 model,type; u8 mesh,pad; } roster[6]={
    {4,2,2,0},{1,3,1,0},{6,4,3,0},{9,5,4,0},{12,6,0,0},{219,7,0,0}};
const u32 stems[]={2,0x48,4,0x20,0x10,0};
extern void entry_five(Barrel*),entry_six(Barrel*),control_five(Barrel*),control_six(Barrel*),layout_five(Barrel*);
extern int func_global_asm_805FF018(int,int), spawnActor(int,int);
extern void func_global_asm_806F09F0(void*,u16),playActorAnimation(void*,int),deleteActor(void*);
extern u16 *D_global_asm_807FBB54;
extern float func_global_asm_80612790(s16),func_global_asm_80612794(s16);
extern u8* getTextString(int,int,int);
extern int D_global_asm_8074E85C[];
static Barrel *owner;
static u8 *sixth;
int entry_flag(int type,int index){return index==5?-1:func_global_asm_805FF018(type,index);}
RECOMP_PATCH void func_global_asm_806833DC(Barrel *b){
    if (adventure()) entry_six(b); else entry_five(b);
}
RECOMP_PATCH void func_global_asm_80682DF4(u8 *actor,u16 *data,int action){
    if (adventure() && FIELD(int,actor,0x58)==316 && *data==7) {
        if (action==0x8a) {playActorAnimation(actor,0x1dc);return;}
        if (action==0x8b || action==0x8c) {
            // Same per-actor script override as the private GB victory.
            extern u8 *D_global_asm_807F5AF0;
            const u8 *script=action==0x8b?krushaBarrelSelect:krushaBarrelLeave;
            playActorAnimation(actor,action==0x8b?0x43a:0x434);
            u8 *animation=FIELD(u8*,actor,4);
            FIELD(const u8*,animation,0x68)=FIELD(const u8*,animation,0x6c)=script;
            D_global_asm_807F5AF0=(u8*)script;
            return;
        }
    }
    playActorAnimation(actor,D_global_asm_807FBB54[action*7+*data-2]);
}
RECOMP_PATCH void func_global_asm_80682AB4(Barrel *b){
    if (!sixth || owner!=b || !adventure()){layout_five(b);return;}
    u8 *bar=gCurrentActorPointer;
    float t=b->timer/20.f, step=4096.f/6.f;
    float base=FIELD(s16,bar,0xe6)+(b->selected-t*b->direction)*step;
    for(int i=0;i<6;i++) {
        u8 *m=i==5?sixth:b->actors[i];
        if (!m) continue;
        s16 angle=(int)(base-i*step)&4095;
        FIELD(float,m,0x7c)=FIELD(float,bar,0x7c)+45*func_global_asm_80612794(angle);
        FIELD(float,m,0x80)=FIELD(float,bar,0x80)-10;
        FIELD(float,m,0x84)=FIELD(float,bar,0x84)+45*func_global_asm_80612790(angle);
        float focus=((i==b->selected?1-t:i==b->previous?t:0)-0.6f)*2.5f;
        m[0x15f]=3+12*(focus<0?0:focus>1?1:focus);
    }
}
extern void spawn_five(Barrel*);
RECOMP_PATCH void func_global_asm_80682E38(Barrel *b){
    owner=0;sixth=0;
    spawn_five(b);
    if (!adventure()) return;

    int recruited=krusha_recruited();
    if (!spawnActor(recruited?316:317,recruited?219:239)) return;
    sixth=gLastSpawnedActor;owner=b;
    FIELD(s16,sixth,0xe6)=FIELD(s16,gCurrentActorPointer,0xe6);
    FIELD(u32,sixth,0x60)|=0x40000000;
    u16 *data=FIELD(u16*,sixth,0x174);
    if(recruited){
        *data=7;
        func_global_asm_806F09F0(sixth,7);
        func_global_asm_80682DF4(sixth,data,b->selected==5?0x8b:0x8a);
    }else{
        // The native question mark has only five palette entries.
        *(u8*)data=0;
    }
    func_global_asm_80682AB4(b);
    recomp_printf("PROTO six barrel actors selected=%d display=%d file=%d\n",b->selected,FIELD(int,sixth,0x58),current_file);
}
static int selecting_sixth;
extern int func_global_asm_8062919C(void);
int selection_busy(void){
    return func_global_asm_8062919C() || (selecting_sixth && !krusha_recruited());
}
RECOMP_DECLARE_EVENT(prototype_barrel_input(Barrel *b));
RECOMP_PATCH void func_global_asm_806836D0(Barrel *b) {
    if (!sixth || owner!=b || !adventure()) {
        if(adventure() && b->selected==5){b->previous=b->selected=0;b->timer=0;}
        control_five(b);return;
    }
    prototype_barrel_input(b);
    u8 *spot=b->spotlight;
    selecting_sixth=b->selected==5;
    b->spotlight=sixth; control_six(b);
    selecting_sixth=0;
    if (gCurrentActorPointer[0x154]==1) b->spotlight=spot;
    else {deleteActor(spot);b->spotlight=0;owner=0;sixth=0;
        recomp_printf("PROTO barrel exit actor=%d\n",FIELD(int,gPlayerPointer,0x58));}
}
RECOMP_PATCH u8* func_global_asm_80683A80(Barrel *b,int i){
    if (i==5 && owner==b && sixth && FIELD(int,sixth,0x58)==316 && krusha_recruited()) return (u8*)"KRUSHA";
    if ((unsigned)i>=5 || !b->actors[i] || FIELD(int,b->actors[i],0x58)!=316)return 0;
    return getTextString(2,D_global_asm_8074E85C[i],1);
}
extern u8 *character_change_array, *extra_player_info_pointer;
extern void native_eligible(void);
RECOMP_PATCH void func_global_asm_80680774(void){
    native_eligible();
    if(!adventure() || current_character_index[0]!=5 || !gPlayerPointer)return;
    const int type=FIELD(int,gCurrentActorPointer,0x58);
    if(type!=98 && type!=136 && type!=137)return;
    u8 *p=extra_player_info_pointer;
    if(character_change_array[0x2c0]==1 && !((FIELD(u32,p,0x1f4)|FIELD(u32,p,0x1f0))&0x40)) {
        FIELD(u32,gCurrentActorPointer,0x60)|=0x8000;
        FIELD(u16,gCurrentActorPointer,0x132)=p[0xca]?4:1;
    }
}

RECOMP_IMPORT("*",void recomp_change_save_file(const char *name));
extern u16 D_global_asm_807ECEA0;
extern u8 getEEPROMSaveSlot(int);
extern int func_global_asm_8060BBE0(u16,u8);
extern void func_global_asm_8060BB18(u32,u16,u8), func_global_asm_8060DEC8(void);
extern void native_size(void);
RECOMP_PATCH void func_global_asm_8060B7F0(void){
    native_size();
    // Native size initialization precedes EEPROM probing and creation of its I/O thread.
    recomp_change_save_file("adventure-v2");
    D_global_asm_807ECEA0 += 512;
    recomp_printf("PROTO private EEPROM selected sizebits=%u\n",D_global_asm_807ECEA0);
}
static u16 extension_bit(u8 file,int bit){
    int stride=(((D_global_asm_807ECEA0+0x6b7)&~63)+0x27)&~7;
    return getEEPROMSaveSlot(file)*stride+800+D_global_asm_807ECEA0-512+bit;
}
int progress_get(int bit,int width){
    return current_file<3 ? func_global_asm_8060BBE0(extension_bit(current_file,bit),width):0;
}
void progress_put(int bit,int width,int value){
    if(current_file<3)func_global_asm_8060BB18(value,extension_bit(current_file,bit),width);
}
RECOMP_CALLBACK("*",recomp_on_map_load) void reset_objects(void){
    owner=0;sixth=0;
}
