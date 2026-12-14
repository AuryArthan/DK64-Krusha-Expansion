// Fixed Isles rescue keys. Native boss-key actors and inventory are separate.
#include "modding.h"
typedef unsigned char u8;
typedef unsigned int u32;
typedef struct {u32 op,arg;} Command;
struct blob {u8 *ptr; int size;};
#include "assets.h"
#include "isles-keys.h"
#define AT(t,p,n) (*(t*)((u8*)(p)+(n)))
extern int current_map,adventure(void),progress_get(int,int),D_global_asm_80747D70;
extern u8 current_file,current_character_index[],*gPlayerPointer,*D_global_asm_807F6000;
extern u32 object_timer,global_properties_bitfield;
extern short D_global_asm_807F6240[],func_global_asm_80659470(short);
extern int isFlagSet(short,int);
extern void progress_put(int,int,int),func_global_asm_8060DEC8(void);
extern void playSong(int,float),func_global_asm_80602B60(int,u8);
extern u32 D_global_asm_807452B0[];
extern void addActorToTextOverlayRenderArray(Command* (*)(Command*,void*),void*,int);
static unsigned observed_materials;
static const short freed[5]={385,6,70,66,117};
int krushaOriginalKongUnlocked(unsigned owner){return owner<5 && (!owner || isFlagSet(freed[owner],0));}
static int visible(int owner){
    return krushaOriginalKongUnlocked(owner) && !progress_get(496+owner,1);
}
static u8 *prop(int owner){
    short id=D_global_asm_807F6240[keys[owner].id];
    int i=id<0?-1:func_global_asm_80659470(id);
    if(i<0 || i>=D_global_asm_80747D70)return 0;
    u8 *p=D_global_asm_807F6000+i*0x90;
    return AT(short,p,0x84)==keys[owner].type && AT(short,p,0x8a)==keys[owner].id?p:0;
}
static int flash_owner=-1,sound_pending;
static u32 picked;
extern void *_malloc(int);
extern void func_global_asm_8061134C(void*);
static const u8 colors[5][3]={{255,220,45},{245,45,45},{50,105,255},{205,65,245},{65,220,80}};

RECOMP_CALLBACK("*",recomp_on_music_bin_load) void key_music(int song,int bank,u8 *dst){
    if(!sound_pending || song!=145 || current_map!=34 || object_timer-picked>=60)return;
    sound_pending=0;
    if((unsigned)bank<4 && dst && sizeof(asset_key_sound)<=D_global_asm_807452B0[bank]){
        for(unsigned j=0;j<sizeof(asset_key_sound);j++)dst[j]=asset_key_sound[j];
        recomp_printf("KEY jingle bank=%d\n",bank);
    }
}
static Command *flash(Command *dl,void *actor){
    unsigned age=object_timer-picked;
    if(flash_owner<0 || age>=36 || current_map!=34 || actor!=gPlayerPointer)return dl;
    if(age==8)recomp_printf("KEY flash owner=%d age=%d\n",flash_owner,age);
    // Native graphics storage is addressable by the RSP. Static mod storage
    // can start beyond the RSP segmented-address range on the official player.
    struct blob pose=keyflash[age];
    u8 *frame=_malloc(pose.size);
    if(!frame)return dl;
    for(int j=0;j<pose.size;j++)frame[j]=pose.ptr[j];
    int count=AT(u32,frame,0),vertices=AT(u32,frame,4);
    Command *commands=(Command*)(frame+8);
    u8 *v=(u8*)(commands+count);
    for(int j=0;j<count;j++)if(commands[j].op>>24==1)
        commands[j].arg=(u32)(v+commands[j].arg)&0x1fffffff;
    int alpha=240*(36*36-age*age)/(36*36);
    for(int j=0;j<vertices;j++){
        u8 *rgb=v+j*16+12;
        int diffuse=rgb[0],glint=rgb[1];
        for(int k=0;k<3;k++){
            int base=colors[flash_owner][k]*diffuse/255;
            rgb[k]=base+(255-base)*glint/255;
        }
        rgb[3]=alpha;
    }
    *dl++=(Command){0xde000000,0x01000118};
    *dl++=(Command){0xda380007,0x020000c0};
    *dl++=(Command){0xda380003,0x02000180};
    *dl++=(Command){0xe7000000,0};
    *dl++=(Command){0xe200001c,0x00504240};
    *dl++=(Command){0xd9000000,0x00200004};
    *dl++=(Command){0xfcffffff,0xfffe793c}; // G_CC_SHADE, G_CC_SHADE
    *dl++=(Command){0xde000000,(u32)commands&0x1fffffff};
    *dl++=(Command){0xe7000000,0};
    *dl++=(Command){0xfc119623,0xff2fffff}; // G_CC_MODULATEIA_PRIM
    func_global_asm_8061134C(frame); // Native release after the pending graphics task.
    return dl;
}
RECOMP_CALLBACK("*",recomp_on_map_load) void key_map(void){flash_owner=-1;sound_pending=0;observed_materials=0;}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void key_tick(void){
    if(current_map!=34 || !adventure() || current_file>=3 || object_timer<12 || !gPlayerPointer || !D_global_asm_807F6000)return;
    int active=!(global_properties_bitfield&2) && !(*(volatile u8*)0x807fbb63&3) && gPlayerPointer[0x154]!=0x42;
    for(int k=0;k<5;k++){
        u8 *p=prop(k);
        if(!p)continue;
        int shown=visible(k);
        u8 *model=AT(u8*,p,0x20);
        if(model && AT(short,p,0x86)==1)AT(short,model,0xb4)=shown?0x74:0;
        if(!active || !shown || current_character_index[0]!=k || AT(int,gPlayerPointer,0x58)!=2+k)continue;
        float dx=AT(float,gPlayerPointer,0x7c)-keys[k].x,dy=AT(float,gPlayerPointer,0x80)-keys[k].y,dz=AT(float,gPlayerPointer,0x84)-keys[k].z;
        if(dx*dx+dz*dz>25*25 || dy < -38 || dy>20)continue;
        progress_put(496+k,1,1);
        picked=object_timer;flash_owner=k;sound_pending=1;
        func_global_asm_80602B60(145,1);playSong(145,1.f);
        func_global_asm_8060DEC8();
        recomp_printf("KEY pickup file=%d owner=%d mask=%x\n",current_file,k,progress_get(496,5));
    }
    if(flash_owner>=0){
        if(object_timer-picked>=36)flash_owner=-1;
        else if(active)addActorToTextOverlayRenderArray(flash,gPlayerPointer,3);
    }
}
extern Command *stock_draw_props(Command*,void*,u32,u32,u32,int,int,int);
extern Command *func_global_asm_80636FFC(void*,Command*,u32,u32,u32,int,int,int);
RECOMP_PATCH Command *func_global_asm_80630B70(Command *dl,void *list,u32 x,u32 y,u32 z,int flags,int index,int mode){
    return stock_draw_props(dl,list,x,y,z,flags,index,mode);
}
Command *key_draw_model(void *model,Command *dl,u32 x,u32 y,u32 z,int flags,int index,int mode){
    int owner=-1;
    if(current_map==34 && adventure() && current_file<3 && AT(short,model,0xb6)>=0){
        short runtime=AT(short,model,0xb6);
        for(int k=0;k<5;k++)if(runtime==D_global_asm_807F6240[keys[k].id]){
            u8 *p=prop(k);
            if(p && model==AT(void*,p,0x20))owner=k;
            break;
        }
    }
    if(owner>=0 && !visible(owner))return dl;
    Command *end=func_global_asm_80636FFC(model,dl,x,y,z,flags,index,mode);
    if(owner<0)return end;
    // Preserve the host's high-refresh matrix groups and camera distance fade.
    // In just this key's submitted commands, tint its own primitive-alpha
    // material and insert the corresponding depth/blending mode after the sync.
    int alpha=current_character_index[0]==owner?255:100;
    Command *primitive=0;
    for(Command *c=dl;end-c>=2;c++){
        if(c->op>>24==0xfa)primitive=c;
        if(c->op>>24==0xf8 && (int)(c->arg&255)<alpha)alpha=c->arg&255;
        if(primitive && c->op==0xdb060018 && c[1].op==0xe7000000){
            primitive->arg=(primitive->arg&~255u)|alpha;
            for(Command *q=end;q>c+2;q--)*q=q[-1];
            c[2]=(Command){0xe200001c,alpha==255?0x0c192230:0x00504270};
            unsigned bit=1u<<(2*owner+(current_character_index[0]==owner));
            if(!(observed_materials&bit) && alpha==(current_character_index[0]==owner?255:100)){
                observed_materials|=bit;
                recomp_printf("KEY material owner=%d alpha=%d\n",owner,alpha);
            }
            return end+1;
        }
    }
    return end;
}

unsigned int krushaProgressActiveFile(void){return current_file;}
