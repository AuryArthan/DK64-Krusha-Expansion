#include "modding.h"
#include "campaign-worlds.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define FIELD(t,p,n) (*(t*)((u8*)(p)+(n)))
#define CAGE campaign_worlds[AREA]
#define GATE CAGE.gate_id
#define REWARD CAGE.reward_id
#define REWARD_BIT cage_bit(AREA)
#define BOSS_BIT boss_bit(AREA)
#define SNIDE_BIT snide_bit(AREA)
#define CAGE_X CAGE.cage[0]
#define CAGE_Y CAGE.cage[1]
#define CAGE_Z CAGE.cage[2]
extern int adventure(void),krusha_recruited(void),current_map,progress_get(int,int),D_global_asm_80747D70;
extern u8 *gPlayerPointer,*gCurrentActorPointer,*D_global_asm_807F6000;
extern u8 current_character_index[],current_file,D_global_asm_807FC950[],D_global_asm_807444FC;
extern u32 object_timer,global_properties_bitfield;
extern void progress_put(int,int,int),func_global_asm_8060DEC8(void);
extern void func_global_asm_806355DC(int,u8),func_global_asm_806F79E0(short,u8);
extern int func_global_asm_806418E8(short,short,short);
extern void func_global_asm_8064199C(void*,signed char,short);
extern void stock_animation(void*,int);
extern u8 asset_victory[],*D_global_asm_807F5AF0;
extern void stock_gb_count(u8);
extern u8 *D_global_asm_80754280;
RECOMP_PATCH void func_global_asm_806F8278(u8 player){
    stock_gb_count(player);
    if(!player && adventure() && krusha_recruited() && D_global_asm_80754280)
        for(int w=0;w<CAMPAIGN_COUNT;w++) FIELD(u16,D_global_asm_80754280,9*0x30+4)+=progress_get(cage_bit(w),1)+progress_get(boss_bit(w),1)+progress_get(snide_bit(w),1);
}
// Private GBs update their own save bits instead of using the stock pickup
// transaction. Item 8 opens the per-world roster and schedules the team total.
// The native HUD automatically suppresses the roster inside Snide’s HQ.
extern void func_global_asm_806F8BC4(int,u8,int);
void show_krusha_gb_total(void){
    if(!D_global_asm_80754280)return;
    func_global_asm_806F8278(0);
    func_global_asm_806F8BC4(8,0,0);
}

static u8 *victor;
static u32 victory_time;
static int keep_spent_pad;
static int contact,opened,open_file=-1,open_world=-1;
void reset_cage_session(void){open_file=-1;}

RECOMP_CALLBACK("*",recomp_on_map_load) void clear_cage(void){
    contact=opened=keep_spent_pad=0;victor=0;
}
// Called during the actual projectile behavior. A near miss bounding the cage
// cannot open it; the round must have exploded on solid geometry.
void cage_contact(u8 *actor){
    const int AREA=campaign_area(current_map);
    if(opened || AREA<0 || !adventure() || current_character_index[0]!=5 ||
       actor[0x154]!=1 || (!actor[0xfd] && !(FIELD(u16,actor,0x6a)&1)))return;
    float x=FIELD(float,actor,0x7c)-CAGE_X,y=FIELD(float,actor,0x80)-CAGE_Y,z=FIELD(float,actor,0x84)-CAGE_Z;
    if(x>=-21 && x<=21 && z>=-21 && z<=21 && y>=-2 && y<=28 && progress_get(507,1))contact=1;
}
RECOMP_PATCH void playActorAnimation(u8 *actor,int script){
    int dance=actor==gPlayerPointer && current_character_index[0]==5 && FIELD(int,actor,0x58)==7 &&
              ((current_map==15 && adventure()) || (victor==actor && object_timer-victory_time<=300));
    if(dance && (script==0x1d2 || script==0x1d0)){
        FIELD(float,actor,0xb8)=0;script=script==0x1d2?0x174:0x173;
        recomp_printf("CAGE victory role=%x\n",script);
    }
    stock_animation(actor,script);
    extern void krushaPrisonTinyAnimation(void*,int);
    if(current_map==216 && actor==gPlayerPointer)krushaPrisonTinyAnimation(actor,script);
    if(dance && script==0x173){
        u8 *animation=FIELD(u8*,actor,4);
        FIELD(u8*,animation,0x68)=FIELD(u8*,animation,0x6c)=D_global_asm_807F5AF0=asset_victory;
        victor=0; // One award owns one script, even if a later tag reuses the same player actor.
        recomp_printf("CAGE native victory began\n");
    }
}
extern void fly_private_pickup(int);
extern int golden_banana_flying(short);
static void award_world(int index,int bit,int AREA){
    fly_private_pickup(index);progress_put(bit,1,1);
    FIELD(u16,D_global_asm_807FC950+5*0x5e,0x42+2*AREA)=progress_get(REWARD_BIT,1)+progress_get(BOSS_BIT,1)+progress_get(SNIDE_BIT,1);
    extern int speed_skip_gb_victory(void);
    if(!speed_skip_gb_victory()){
        victory_time=object_timer;victor=gPlayerPointer;
        func_global_asm_806F79E0(0x74,0);
    }
    show_krusha_gb_total();func_global_asm_8060DEC8();
}
int encounter_drop_index(void){
    const int AREA=campaign_area(current_map);
    if(AREA<0)return -1;
    // Japes has one static type-9 reward. Its setup ID survives cached shop returns.
    for(int i=0;i<D_global_asm_80747D70;i++){
        u8 *entry=D_global_asm_807F6000+i*0x90;
        if(FIELD(short,entry,0x84)==9 && FIELD(short,entry,0x86)==1 && FIELD(short,entry,0x8a)!=REWARD)return i;
    }
    return -1;
}
static const struct {u32 id;u8 across,down,flags,codec;u32 rgba;u8 animated,table;u16 width,height,count,image;}
    decal={0x4b520141,1,1,0,2,~0u,0,1,32,32,1,7710};
extern void guMtxF2L(float*,void*);
static void roof_matrix(u8 *sprite,void *unused){
    float s=FIELD(float,sprite,0x360);
    float m[16]={s,0,0,0,0,0,-s,0,0,1,0,0,FIELD(float,sprite,0x340),FIELD(float,sprite,0x344),FIELD(float,sprite,0x348),1};
    guMtxF2L(m,sprite+0x128+64*D_global_asm_807444FC);sprite[0x32c]=3;
}
extern void func_global_asm_807149B8(int),func_global_asm_80714998(int),func_global_asm_80714A28(int),func_global_asm_8071498C(void*);
extern void drawSpriteAtPosition(const void*,float,float,float,float);
// Match the native GB's visible, nearby sparkle. The caller excludes paused frames.
extern int rand(void),func_global_asm_8063C2A8(short);
extern u8 *character_change_array,D_global_asm_80720A7C[];
static void glitter(u8 *model,short runtime){
    if(!character_change_array || !func_global_asm_8063C2A8(runtime))return;
    float x=FIELD(float,model,0),y=FIELD(float,model,4),z=FIELD(float,model,8);
    float dx=FIELD(float,character_change_array,0x21c)-x,dy=FIELD(float,character_change_array,0x220)-y,dz=FIELD(float,character_change_array,0x224)-z;
    if(dx*dx+dy*dy+dz*dz>=90000 || (rand()%10000)%10)return;
    float scale=FIELD(float,model,0xc)*4;
    x+=((rand()%10000%300)/20.0f-7.5f)*scale;
    y+=(rand()%10000%600)/20.0f*scale;
    z+=((rand()%10000%300)/20.0f-7.5f)*scale;
    func_global_asm_807149B8(1);func_global_asm_80714998(2);func_global_asm_80714A28(4);
    drawSpriteAtPosition(D_global_asm_80720A7C,.4f,x,y,z);
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void japes_cage(void){
    const int AREA=campaign_area(current_map);
    if(AREA<0 || !adventure() || object_timer<12 || current_file>=3 || !gPlayerPointer || !D_global_asm_807F6000)return;
    const int owned=progress_get(REWARD_BIT,1);
    int boss_owned=progress_get(BOSS_BIT,1);
    FIELD(u16,D_global_asm_807FC950+5*0x5e,0x42+2*AREA)=owned+boss_owned+progress_get(SNIDE_BIT,1);
    if(global_properties_bitfield&2)return;
    // Resolve through native setup IDs; cached interiors can reorder Model2 slots.
    extern short D_global_asm_807F6240[];
    extern short func_global_asm_80659470(short);
    int pad=D_global_asm_807F6240[CAGE.pad_id];
    if(boss_owned && !keep_spent_pad && pad>=0){
        int p=func_global_asm_80659470(pad);
        if(p>=0 && p<D_global_asm_80747D70 && FIELD(short,D_global_asm_807F6000+p*0x90,0x84)==42 && FIELD(short,D_global_asm_807F6000+p*0x90,0x8a)==CAGE.pad_id)
            func_global_asm_806355DC(p,0);
    }
    int loot=encounter_drop_index();
    if(loot>=0){
        u8 *entry=D_global_asm_807F6000+loot*0x90,*model=FIELD(u8*,entry,0x20);
        if(boss_owned){
            if(!golden_banana_flying(FIELD(short,entry,0x88)))func_global_asm_806355DC(loot,0);
        }
        else if(model){
            FIELD(short,model,0xb4)=0x74;FIELD(float,model,0xc)=.25f;
            glitter(model,FIELD(short,entry,0x88));
            float x=FIELD(float,gPlayerPointer,0x7c)-FIELD(float,entry,0);
            float y=FIELD(float,gPlayerPointer,0x80)-FIELD(float,entry,4);
            float z=FIELD(float,gPlayerPointer,0x84)-FIELD(float,entry,8);
            if(current_character_index[0]==5 && FIELD(int,gPlayerPointer,0x58)==7 && x*x+z*z<=324 && y>=-21 && y<=26){
                keep_spent_pad=1;
                award_world(loot,BOSS_BIT,AREA);recomp_printf("KLUMP award total=%d\n",owned+1);
            }
        }
    }
    int id=D_global_asm_807F6240[GATE];
    int i=id<0?-1:func_global_asm_80659470(id);
    if(i>=0 && i<D_global_asm_80747D70){
        u8 *gate=D_global_asm_807F6000+i*0x90;
        if(FIELD(short,gate,0x84)==46 && FIELD(short,gate,0x8a)==GATE){
            opened=0;
            if(contact || owned){
                if(contact)recomp_printf("CAGE projectile impact opened gate\n");
                if(contact){open_file=current_file;open_world=AREA;}
                func_global_asm_806355DC(i,0);contact=0;opened=1;
            }else open_file=-1;
        }
    }else opened=open_file==current_file && open_world==AREA; // An open gate may already be absent in a cached map.
    float dx=FIELD(float,gPlayerPointer,0x7c)-CAGE_X,dy=FIELD(float,gPlayerPointer,0x80)-CAGE_Y,dz=FIELD(float,gPlayerPointer,0x84)-CAGE_Z;
    if(!opened && !owned && dx*dx+dz*dz<360000){
        func_global_asm_807149B8(1);func_global_asm_80714998(1);func_global_asm_80714A28(4);func_global_asm_8071498C(roof_matrix);
        drawSpriteAtPosition(&decal,.45f,CAGE_X,CAGE_Y+27.2f,CAGE_Z);
    }
    id=D_global_asm_807F6240[REWARD];i=id<0?-1:func_global_asm_80659470(id);
    if(i<0 || i>=D_global_asm_80747D70)return;
    u8 *gb=D_global_asm_807F6000+i*0x90;
    if(FIELD(short,gb,0x84)!=9 || FIELD(short,gb,0x8a)!=REWARD)return;
    u8 *model=FIELD(u8*,gb,0x20);
    if(!owned && model && FIELD(short,gb,0x86)==1){
        FIELD(short,model,0xb4)=0x74;
        glitter(model,FIELD(short,gb,0x88));
    }
    if(owned){
        if(!golden_banana_flying(id))func_global_asm_806355DC(i,0);
        return;
    }
    if(!opened || current_character_index[0]!=5 || FIELD(int,gPlayerPointer,0x58)!=7 || dx*dx+dz*dz>18*18 || dy<-21 || dy>26)return;
    award_world(i,REWARD_BIT,AREA);
    recomp_printf("CAGE awarded %s GB file=%d total=%d\n",AREA==0?"Japes":"world",current_file,1+boss_owned);
}
