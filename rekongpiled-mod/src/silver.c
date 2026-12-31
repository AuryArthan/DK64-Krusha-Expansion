// Each released world setup owns its pickups. Save bits, prices and geometry all
// use the same identities as the ROM expansion. Stock props never enter this registry.
#include "modding.h"
#include "japes-pickups.h"
#include "campaign-worlds.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define FIELD(t,p,n) (*(t*)((u8*)(p)+(n)))
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
extern int current_map,adventure(void),progress_get(int,int),D_global_asm_80747D70;
extern u8 current_file,current_character_index[],*gPlayerPointer,*gCurrentActorPointer;
extern u8 D_global_asm_807FC950[],*D_global_asm_807F6000;
extern u32 object_timer,global_properties_bitfield;
extern short D_global_asm_807F6240[],D_global_asm_807F614A;
extern short func_global_asm_80659470(short);
extern void progress_put(int,int,int),func_global_asm_8060DEC8(void);
extern void func_global_asm_806355DC(int,u8),func_global_asm_806F8BC4(int,u8,int);
extern void func_global_asm_806F79E0(short,u8),playSong(int,float);
extern void playSound(short,int,float,float,int,int);
static u8 *const moves=D_global_asm_807FC950+5*0x5e;
static int total,waiting,file=-1,world;
static u32 owned_spots;
static int krusha(void){
    return current_character_index[0]==5 && gPlayerPointer && FIELD(int,gPlayerPointer,0x58)==7;
}
static int count_bits(int start,int length){
    unsigned int bits=progress_get(start,length);
    int count=0;
    while(bits){bits&=bits-1;count++;}
    return count;
}
int silver_banana_count(int area){
    if((unsigned)area>=7)return 0;
    return 5*count_bits(campaign_worlds[area].bunch,3)+10*count_bits(campaign_worlds[area].balloon,2)+(area==6?count_bits(226,5)+count_bits(330,10):count_bits(campaign_worlds[area].single,15));
}
int silver_coin_count(int area){return (unsigned)area<7?count_bits(campaign_worlds[area].coin,9):0;}
extern int silver_fed(int);
static void refresh_count(void){FIELD(short,moves,0xa+2*world)=total-waiting-silver_fed(world);}

// Fly the actual silver prop, using a stock type only for motion and HUD
// destination. Private pickups already credited at contact must never feed
// the five-Kong inventory on arrival or an early flush (e.g. tagging).
enum { CREDITED=0xc0, BANANA=0x0d, COIN=0x1d, BLUEPRINT=0xde, GOLDEN_BANANA=0x74 };
typedef struct Flight {
    short id,type;u8 motion[20],delay,sound,receipt,pad;struct Flight *next;
} Flight;
typedef struct {short id,type;u8 contact[12];short delay;u8 sound,receipt;} Contact;
extern Flight *func_global_asm_806F53EC(Contact*),*D_global_asm_807FD730,*D_global_asm_807FD734;
extern short func_global_asm_80632630(int,float,float,float,float,u8);
extern void func_global_asm_806F54E0(u8,int,u8),stock_flight_update(u8),stock_flush_flights(void);
void silver_flight_arrival(u8 player,int type,u8 receipt){
    if(receipt==CREDITED && (type==BANANA || type==COIN || type==BLUEPRINT || type==GOLDEN_BANANA))return;
    if(type==BANANA && (receipt&0xe0)==0xa0){
        if(file==current_file && (receipt&31)==(4*world+file) && waiting>0){waiting--;refresh_count();}
        return;
    }
    func_global_asm_806F54E0(player,type,receipt);
}
RECOMP_PATCH void func_global_asm_806F69A8(u8 player){stock_flight_update(player);}
RECOMP_PATCH void func_global_asm_806F5378(void){stock_flush_flights();}
static void enqueue(Contact *contact){
    Flight *flight=func_global_asm_806F53EC(contact);
    flight->next=0;
    if(D_global_asm_807FD730){
        Flight *tail=D_global_asm_807FD734;
        if(!tail){tail=D_global_asm_807FD730;while(tail->next)tail=tail->next;}
        tail->next=flight;
    }else D_global_asm_807FD730=flight;
    D_global_asm_807FD734=flight;
}
// Native flight cleanup owns this runtime ID until the prop is deleted.
// Keep the existing sounds, victory sequence and saves at contact.
void fly_private_pickup(int index){
    u8 *prop=D_global_asm_807F6000+index*0x90;
    Contact contact={.id=FIELD(short,prop,0x88),.receipt=CREDITED};
    switch(FIELD(short,prop,0x84)){
        case 2:contact.type=BANANA;break;
        case 6:contact.type=COIN;break;
        case 7:contact.type=BLUEPRINT;break;
        case 9:contact.type=GOLDEN_BANANA;break;
        default:return;
    }
    enqueue(&contact);
}
int golden_banana_flying(short id){
    for(Flight *p=D_global_asm_807FD730;p;p=p->next)
        if(p->id==id && p->type==GOLDEN_BANANA && p->receipt==CREDITED)return 1;
    return 0;
}
static void bunch_flights(const SilverSpot *spot){
    int made=0;
    for(int i=0;i<5 && D_global_asm_80747D70<D_global_asm_807F614A;i++){
        short id=func_global_asm_80632630(2,spot->x,spot->y,spot->z,0,0);
        if(id<0)break;
        Contact contact={.id=id,.type=BANANA,.delay=i*3,.sound=1,.receipt=0xa0|(4*world+file)};
        enqueue(&contact);
        made++;
    }
    waiting+=made;
    if(!made)playSound(0x2a0,0x7fff,63,1,0,0);
    recomp_printf("SILVER bunch flights=%d\n",made);
}
static void award(int slot,int amount,const SilverSpot *spot){
    progress_put(slot,1,1);
    if(spot && spot->type==6){
        int wallet=progress_get(488,8);
        if(wallet<255)wallet++;
        progress_put(488,8,wallet);FIELD(short,moves,6)=wallet;
        func_global_asm_806F8BC4(1,0,0);func_global_asm_806F79E0(0x1c,0);
        recomp_printf("FUNKY silver coin bit=%d wallet=%d\n",slot,wallet);
    }else{
        total+=amount;
        if(amount==5)bunch_flights(spot);
        else playSound(0x2a0,0x7fff,63,1,0,0);
        refresh_count();func_global_asm_806F8BC4(0,0,0);
        if(total==50)playSong(172,1);
        recomp_printf("SILVER banana bit=%d units=%d total=%d\n",slot,amount,total);
    }
    func_global_asm_8060DEC8();
}
RECOMP_CALLBACK("*",recomp_on_map_load) void clear_silver(void){file=-1;waiting=0;}
static int prop_index(const SilverSpot *s){
    short id=D_global_asm_807F6240[s->id];
    int i=id<0?-1:func_global_asm_80659470(id);
    if(i<0 || i>=D_global_asm_80747D70)return -1;
    u8 *prop=D_global_asm_807F6000+i*0x90;
    return FIELD(short,prop,0x84)==s->type && FIELD(short,prop,0x8a)==s->id?i:-1;
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void update_silver_pickups(void){
    if(!adventure() || current_file>=3 || object_timer<12 || !gPlayerPointer || !D_global_asm_807F6000)return;
    int area=silver_area(current_map);
    if(area==7)area=-1;
    const SilverSpot *ground=campaign_spots[area<0?0:area];
    if(file!=current_file){
        world=area<0?0:area;
        for(int w=0;w<CAMPAIGN_COUNT;w++)if(w!=world)FIELD(short,moves,0xa+2*w)=silver_banana_count(w)-silver_fed(w);
        file=current_file;waiting=0;owned_spots=0;total=silver_banana_count(world);
        for(unsigned j=0;j<COUNT(spots);j++)if(area>=0 && ground[j].map==current_map && progress_get(ground[j].slot,1)){
            owned_spots|=1u<<j;

            if(area>=0){int i=prop_index(&ground[j]);if(i>=0)func_global_asm_806355DC(i,0);}
        }
        refresh_count();
        if(current_map==7)recomp_printf("SILVER layout file=%d total=%d wallet=%d first_single=%d\n",file,total,progress_get(488,8),prop_index(&spots[3])>=0);
    }
    if(area<0 || !krusha() || (global_properties_bitfield&2) || gPlayerPointer[0x154]==0x42)return;
    for(unsigned j=0;j<COUNT(spots);j++){
        if(owned_spots&(1u<<j))continue;
        const SilverSpot *s=&ground[j];
        if(s->map!=current_map)continue;
        float x=FIELD(float,gPlayerPointer,0x7c)-s->x,y=FIELD(float,gPlayerPointer,0x80)-s->y,z=FIELD(float,gPlayerPointer,0x84)-s->z;
        if(x*x+z*z>18*18 || y < -26 || y>26)continue;
        int i=prop_index(s);if(i<0)continue;
        owned_spots|=1u<<j;
        if(s->type==4)func_global_asm_806355DC(i,0); // Five separate children.
        else fly_private_pickup(i);
        award(s->slot,s->type==4?5:1,s);
    }
}

extern short func_global_asm_80688E68(void*);
int silver_balloon_slot(u8 *actor){
    if((unsigned)campaign_area(current_map)>=7 || !adventure() || !actor || FIELD(int,actor,0x58)!=147)return -1;
    int id=func_global_asm_80688E68(actor);
    return id==600 || id==601 ? campaign_worlds[campaign_area(current_map)].balloon+id-600 : -1;
}
static const struct {u32 id;u8 across,down,flags,codec;u32 rgba;u8 animated,table;u16 width,height,count,ids[8];}
    balloon={0x4b520110,1,1,0,2,~0u,0,1,32,64,8,{7300,7301,7302,7303,7304,7305,7306,7307}};
extern void func_global_asm_806A7600(const void*),deleteActor(void*),func_global_asm_80686CF8(void*);
extern u8 D_global_asm_80721004[],D_global_asm_807FBD70;
extern void func_global_asm_80723484(int,void*),func_global_asm_807238D4(int,float*,float*,float*);
extern float func_global_asm_80612794(short);
extern void func_global_asm_807149B8(u8),func_global_asm_8071498C(void*),func_global_asm_80714950(int);
extern void func_global_asm_8071EB70(void),changeActorColor(u8,u8,u8,u8),func_global_asm_80714A28(int),func_global_asm_80714998(int);
extern void *func_global_asm_80714C08(const void*,float,void*,int,u8);
RECOMP_PATCH void func_global_asm_806A7BB8(void){
    u8 *actor=gCurrentActorPointer;
    int slot=silver_balloon_slot(actor);
    if(slot<0){func_global_asm_806A7600(D_global_asm_80721004);return;}
    if(progress_get(slot,1)){deleteActor(actor);return;}
    if(!(FIELD(u32,actor,0x60)&0x10)){func_global_asm_806A7600(&balloon);return;}
    u8 *data=FIELD(u8*,actor,0x174);
    int route=(signed char)data[2];
    if(route!=-1){
        func_global_asm_80723484(route,actor);
        func_global_asm_807238D4(route,(float*)(actor+0x7c),(float*)(actor+0x80),(float*)(actor+0x84));
    }
    FIELD(float,actor,0x80)+=5*func_global_asm_80612794(FIELD(short,data,4));
    FIELD(short,data,4)=(FIELD(short,data,4)+0x50)&4095;
    if(*(u32*)0x8076a068%24==0){
        func_global_asm_807149B8(1);
        if(krusha()){func_global_asm_8071498C(func_global_asm_8071EB70);func_global_asm_80714950(0x226);}
        else changeActorColor(255,255,255,150);
        func_global_asm_80714A28(4);func_global_asm_80714998(3);func_global_asm_80714C08(&balloon,.8f,actor,1,2);
        actor[0x144]=2;
    }
    if(file==current_file && krusha() && D_global_asm_807FBD70==4){
        func_global_asm_80686CF8(actor);playSound(0x2bf,0x7fff,63,1,5,0);
        award(slot,10,0);deleteActor(actor);
    }
}
