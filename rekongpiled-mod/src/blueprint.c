// The private ID is an enemy-spawner ID. Its native actor type is also used
// by ordinary Chunky Kasplats, including ones in Battle Arenas.
#include "modding.h"
#include "campaign-worlds.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define AT(t,p,n) (*(t*)((u8*)(p)+(n)))

extern int current_map,adventure(void),progress_get(int,int),D_global_asm_80747D70;
extern u8 current_file,current_character_index[],*gPlayerPointer,*gCurrentActorPointer,*D_global_asm_807F6000,D_global_asm_807FC950[];
extern short D_global_asm_807F614A;
extern u32 object_timer,global_properties_bitfield;
extern void progress_put(int,int,int),stock_kasplat(u8),func_global_asm_806B1D78(u8),func_global_asm_806B13B4(u8);
extern int stock_blueprint_range(int,int,int,int),func_global_asm_806F70A8(short);
extern void func_global_asm_8060DEC8(void),playSong(int,float);
extern short func_global_asm_80632630(int,float,float,float,float,u8),func_global_asm_80659470(short);
extern void func_global_asm_806355DC(int,u8),fly_private_pickup(int);
extern int func_global_asm_80667110(float,float,float*);
static int dropped=-1,searched,pending;
static float drop_x,drop_y,drop_z;

static int gray(u8 *actor){
    if(kasplat_area(current_map)<0 || !adventure() || !actor || AT(int,actor,0x58)!=241)return 0;
    u8 *record=AT(u8*,actor,0x178);
    return record && record[0]==61 && record[19]==campaign_worlds[kasplat_area(current_map)].kasplat_id && AT(u8*,record,0x18)==actor;
}
// Use the original spawning routine for both player and enemy shockwaves. Its
// model selection passes the live parent in a2 at the single spawn call.
extern int spawnActor(int,int);
extern void native_shockwave(float,float,float,float,float,u8*,u8);
int spawn_owner_ring(int type,int model,u8 *parent){
    if(parent && adventure() && ((parent==gPlayerPointer && AT(int,parent,0x58)==7) || gray(parent)))model=0xed;
    return spawnActor(type,model);
}
RECOMP_PATCH void func_global_asm_806846B4(float x,float y,float z,float width,float height,u8 *parent,u8 kind){
    native_shockwave(x,y,z,width,height,parent,kind);
}
RECOMP_PATCH void func_global_asm_806B1DD4(u8 color){
    u8 *actor=gCurrentActorPointer;
    if(!gray(actor)){stock_kasplat(color);return;}
    int unclaimed=!progress_get(blueprint_bit(kasplat_area(current_map)),1);
    if(!(AT(u32,actor,0x60)&0x10) || actor[0x15f]!=unclaimed){
        func_global_asm_806B1D78(unclaimed?6:5);
        actor[0x15f]=unclaimed;
        recomp_printf("BLUEPRINT Kasplat hair=%d\n",unclaimed?6:5);
    }
    func_global_asm_806B13B4(unclaimed);
}
static int live_drop(void){
    if(dropped<0)return -1;
    int index=func_global_asm_80659470(dropped);
    if(index>=0 && index<D_global_asm_80747D70){
        u8 *p=D_global_asm_807F6000+0x90*index;
        if(AT(short,p,0x84)==7 && AT(short,p,0x88)==dropped)return index;
    }
    dropped=-1;
    return -1;
}
static void spawn_pending(void){
    if(!pending || D_global_asm_80747D70>=D_global_asm_807F614A)return;
    dropped=func_global_asm_80632630(7,drop_x,drop_y+7,drop_z,0,0);
    if(dropped>=0){
        pending=0;
        // The private spawn bypasses the native Kasplat's blueprint drop cue.
        // Play it once on success, including after a deferred allocation.
        playSong(76,1);
        recomp_printf("BLUEPRINT drop=%d near=%d,%d,%d\n",dropped,(int)drop_x,(int)drop_y,(int)drop_z);
    }
}
int kasplat_drop(void *actor){
    if(!gray(actor))return 0;
    if(!progress_get(blueprint_bit(kasplat_area(current_map)),1) && !pending && live_drop()<0){
        float x=AT(float,actor,0x7c),z=AT(float,actor,0x84),y=AT(float,actor,0x80);
        float floor=y+35;
        if(func_global_asm_80667110(x,z,&floor) && floor<=y+35 && floor>=y-100)y=floor;
        else {const float *spawn=campaign_worlds[kasplat_area(current_map)].kasplat;x=spawn[0];y=spawn[1]-4;z=spawn[2];}
        drop_x=x;drop_y=y;drop_z=z;pending=1;spawn_pending();
    }
    return 1;
}
RECOMP_CALLBACK("*",recomp_on_map_load) void clear_blueprint(void){dropped=-1;searched=pending=0;}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void collect_blueprint(void){
    if(kasplat_area(current_map)<0 || !adventure() || current_file>=3 || object_timer<12 || !gPlayerPointer)return;
    // Cached parent maps can restore a dynamic Model2 with a new runtime ID.
    int idx=live_drop();
    if(idx<0 && !searched && D_global_asm_807F6000 && object_timer>=20){
        searched=1;
        for(int i=0;i<D_global_asm_80747D70;i++){
            u8 *row=D_global_asm_807F6000+i*0x90;
            if(AT(short,row,0x84)==7){dropped=AT(short,row,0x88);idx=i;break;}
        }
    }
    if(pending){
        if(idx>=0 || progress_get(blueprint_bit(kasplat_area(current_map)),1))pending=0;
        else {spawn_pending();idx=live_drop();}
    }
    if(idx<0)return;
    if(progress_get(blueprint_bit(kasplat_area(current_map)),1)){func_global_asm_806355DC(idx,0);dropped=-1;return;}
    if(current_character_index[0]!=5 || AT(int,gPlayerPointer,0x58)!=7 || (global_properties_bitfield&2) || gPlayerPointer[0x154]==0x42)return;
    u8 *p=D_global_asm_807F6000+0x90*idx;
    float dx=AT(float,gPlayerPointer,0x7c)-AT(float,p,0),dy=AT(float,gPlayerPointer,0x80)-AT(float,p,4),dz=AT(float,gPlayerPointer,0x84)-AT(float,p,8);
    if(dx*dx+dz*dz<=22*22 && dy>=-28 && dy<=32){
        progress_put(blueprint_bit(kasplat_area(current_map)),1,1);
        fly_private_pickup(idx);dropped=-1;searched=1;
        playSong(69,1);func_global_asm_8060DEC8();recomp_printf("BLUEPRINT collected file=%d\n",current_file);
    }
}
static int blueprint_range(int first,int last,int returned){
    int count=0;
    for(int w=0;w<CAMPAIGN_COUNT;w++)if(w>=first && w<=last)
        count+=progress_get(returned?snide_bit(w):blueprint_bit(w),1);
    return count;
}
RECOMP_PATCH int func_global_asm_80731A04(int base,int first,int last,int kong){
    if(kong==5 && adventure() && current_file<3 && (base==0x1d5 || base==0x1fd))
        return blueprint_range(first,last,base==0x1fd);
    return stock_blueprint_range(base,first,last,kong);
}
extern int stock_flag_count(int,int,u8);
RECOMP_PATCH int countSetFlags(int base,int length,u8 type){
    int total=stock_flag_count(base,length,type);
    if(base==0x1fd && length==40 && type==0 && total==40 && current_map==15 &&
       adventure() && current_file<3 && current_character_index[0]==5 &&
       gCurrentActorPointer && AT(int,gCurrentActorPointer,0x58)==184 &&
       !(AT(u32,gCurrentActorPointer,0x60)&0x10) && blueprint_range(0,7,0)>blueprint_range(0,7,1))
        return 39;
    return total;
}

extern short func_global_asm_807319D8(int,int,int);
extern int isFlagSet(short,u8);
extern void stock_snide_board(void),six_row_snide_board(void);
extern u8 *D_menu_800330D4,*D_menu_80033F10,D_menu_80033258;

int snide_board_complete(int base,int length,u8 type){
    return stock_flag_count(base,length,type)==length &&
           blueprint_range(0,CAMPAIGN_COUNT-1,1)==CAMPAIGN_COUNT ? length : 0;
}

int snide_board_tile(int base,int world,int kong){
    if(kong==5)return progress_get(snide_bit(world),1);
    return isFlagSet(func_global_asm_807319D8(base,world,kong),0);
}

typedef struct {short position[3];u16 flag;short uv[2];u8 rgba[4];} BoardVertex;

RECOMP_PATCH void func_menu_80024EF0(void){
    if(current_map!=15 || !adventure() || current_file>=3){stock_snide_board();return;}
    int first=!(AT(u32,gCurrentActorPointer,0x60)&0x10);
    six_row_snide_board();
    if(!first)return;

    // The native panel has eight cells per row, eight vertices per cell.
    // Copy row one, move it under Chunky's row, then recenter the panel.
    enum { ROW_VERTICES=8*8, STOCK_ROWS=5 };
    BoardVertex *tiles=(BoardVertex*)D_menu_80033F10;
    for(int i=0;i<ROW_VERTICES;i++){
        BoardVertex *tile=&tiles[STOCK_ROWS*ROW_VERTICES+i];
        *tile=tiles[i];
        tile->position[1]+=150*4;
        tile->uv[1]+=150*64;
        tile->rgba[0]=D_menu_80033258?0:224;
        tile->rgba[1]=tile->rgba[2]=D_menu_80033258?255:224;
    }
    // Keep native tile size. Shift up half a row in quarter-pixel units
    // and extend the frame equally above and below the original center.
    for(int i=0;i<(STOCK_ROWS+1)*ROW_VERTICES;i++)
        tiles[i].position[1]-=15*4;
    BoardVertex *frame=(BoardVertex*)D_menu_800330D4;
    // The last four vertices are the completion tick, already centered.
    for(int i=0;i<16;i++)
        frame[i].position[1]+=frame[i].position[1]<480 ? -15*4 : 15*4;
}
// Permit the native display pickup only once Snide has actually started
// handing over this visit's reward. The prop exists near the doorway earlier.
extern int stock_prop_allowed(short,u8,u16);
extern short actor_count;
extern u8 *actor_list[];
RECOMP_PATCH int func_global_asm_806F6644(short id,u8 player,u16 kind){
    if(kind==0x74 && current_map==15 && !player && current_character_index[0]==5 && adventure()){
        int idx=func_global_asm_80659470(id);
        if(idx<0 || idx>=D_global_asm_80747D70 || AT(short,D_global_asm_807F6000+0x90*idx,0x8a)!=4)return 0;
        for(int i=0;i<actor_count;i++){
            u8 *actor=actor_list[i];
            if(!actor || AT(int,actor,0x58)!=184)continue;
            u8 *screen=AT(u8*,actor,0x180);
            if(screen && screen[0]==4 && !screen[1] && screen[0x1a])return stock_prop_allowed(id,player,kind);
        }
        return 0;
    }
    extern int shared_pickup_allowed(short,u8,u16);
    return shared_pickup_allowed(id,player,kind);
}

// Snide accepts every carried blueprint on the same display-GB pickup.
extern int stock_pickup_event(short);
extern void show_krusha_gb_total(void);
RECOMP_PATCH int func_global_asm_806F70A8(short event){
    int active=stock_pickup_event(event);
    if(!active || event!=4 || current_map!=15 || !adventure() || current_file>=3 ||
       current_character_index[0]!=5 || !gCurrentActorPointer || AT(int,gCurrentActorPointer,0x58)!=184)return active;
    u8 *screen=AT(u8*,gCurrentActorPointer,0x180);
    if(!screen || screen[0]!=4 || screen[1])return active;
    int changed=0;
    for(int w=0;screen[0x1a] && w<CAMPAIGN_COUNT;w++){
        if(!progress_get(blueprint_bit(w),1) || progress_get(snide_bit(w),1))continue;
        progress_put(snide_bit(w),1,1);
        int total=1+progress_get(boss_bit(w),1)+progress_get(cage_bit(w),1);
        AT(short,D_global_asm_807FC950+5*0x5e,0x42+2*w)=total;
        recomp_printf("BLUEPRINT Snide returned total=%d world=%d\n",total,w);changed=1;
    }
    if(changed){show_krusha_gb_total();func_global_asm_8060DEC8();}
    // The native loop indexes five-Kong flags. We just handled the sixth.
    return 0;
}
