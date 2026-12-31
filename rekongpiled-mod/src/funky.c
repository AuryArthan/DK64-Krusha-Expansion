#include "modding.h"
typedef unsigned char u8;
typedef signed char s8;
typedef short s16;
typedef unsigned short u16;
typedef unsigned int u32;
#define FIELD(t,p,n) (*(t*)((u8*)(p)+(n)))
extern int current_map,adventure(void),progress_get(int,int);
extern void progress_put(int,int,int);
extern u8 current_character_index[],current_file,D_global_asm_807FC950[];
extern u8 *gPlayerPointer,*gCurrentActorPointer,*D_global_asm_807F6000;
extern int D_global_asm_80747D70;
extern s16 D_global_asm_807F614A;
extern u16 D_global_asm_80750AC8;
extern u32 object_timer;
extern void func_global_asm_8060DEC8(void),func_global_asm_806355DC(int,u8);
extern s16 func_global_asm_80632630(int,float,float,float,float,u8);
extern void changeCollectableCount(int,u8,s16),playSound(short,int,float,float,int,int);
extern int getLevelIndex(int,int),isFlagSet(short,int);
extern void stock_offer(u8*,u8*,int),stock_purchase(u8*,u8*);
extern void purchase_title(void),projectile_behavior(void);
extern u8 *getTextString(int,int,int);
extern u16 *D_global_asm_807FBB54;
extern void playActorAnimation(void*,int);
enum { WALLET=488, GUN=507 };
static u8 *const krusha_moves=D_global_asm_807FC950+5*0x5e;
static int playing_krusha(void){return adventure() && current_character_index[0]==5;}
// Only native refill-loads replenish ammo. A sixth gun alone is invisible to the original five-slot check.
extern void stock_refill(void);
extern void func_global_asm_806F0C18(void*),func_global_asm_806F0D68(void*);
static u8 *last_player,*last_model;
RECOMP_PATCH void func_global_asm_8060D7A8(void){
    extern void reset_cage_session(void);
    reset_cage_session();
    stock_refill();
    extern void refill_roar_on_load(void);
    refill_roar_on_load();
    if(current_file<3 && progress_get(GUN,1) && !D_global_asm_807FC950[2])
        FIELD(u16,D_global_asm_807FC950,0x2f0)=25 << D_global_asm_807FC950[3];
}
RECOMP_CALLBACK("*",recomp_on_map_load) void clear_coins(void){
    last_model=last_player=0;
}
static void sync_team_weapons(void){
    u8 team_guns=0;
    for(int k=0;k<5;k++)team_guns|=D_global_asm_807FC950[0x5e*k+2];
    krusha_moves[2]=(team_guns&6)|progress_get(GUN,1);
    krusha_moves[1]=D_global_asm_807FC950[1]; // team Simian Slam
    krusha_moves[3]=D_global_asm_807FC950[3]; // team ammo belt
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void japes_wallet(void){
    if(!adventure() || current_file>=3 || object_timer<12 || !gPlayerPointer)return;
    FIELD(u16,krusha_moves,6)=progress_get(WALLET,8);
    sync_team_weapons();
    if(playing_krusha() && FIELD(int,gPlayerPointer,0x58)==7 && FIELD(u8*,gPlayerPointer,0) && FIELD(u8*,gPlayerPointer,0x174)){
        u8 *model=FIELD(u8*,gPlayerPointer,0);
        if(gPlayerPointer!=last_player || model!=last_model){
            if(FIELD(u8*,gPlayerPointer,0x174)[0x8c])func_global_asm_806F0D68(gPlayerPointer);
            else func_global_asm_806F0C18(gPlayerPointer);
        }
        last_player=gPlayerPointer;last_model=model;
    }else last_model=last_player=0;

}
typedef struct { u8 kind,value,price; } Offer;
static const Offer weapon_shop[7]={{2,1,3},{0},{3,1,3},{0},{2,2,5},{3,2,5},{2,3,7}};
static const Offer *shown_offer;
static const Offer *next_weapon_offer(void){
    int last=6;
    while(last>=0 && !isFlagSet(0x1c5+last,0))last--;
    for(int w=0;w<=last;w++){
        const Offer *offer=&weapon_shop[w];
        if(!offer->kind)continue;
        int have=krusha_moves[offer->kind];
        if(offer->kind==2?(have&(1<<(offer->value-1)))!=0:have>=offer->value)continue;
        return offer;
    }
    return 0;
}
RECOMP_PATCH void func_menu_80025FB4(u8 *menu,u8 *moves,int first){
    if(!playing_krusha()){stock_offer(menu,moves,first);return;}
    shown_offer=0; // The native shop price table has five rows.
    menu[12]=getLevelIndex(current_map,0); menu[11]=0xff;
    menu[16]=D_global_asm_807FC950[0x2fc];
    FIELD(s16,menu,4)=0;D_global_asm_80750AC8=0;
    if(current_map==25){
        extern void candy_offer(u8*);
        candy_offer(menu);return;
    }
    if(current_map==1 && (shown_offer=next_weapon_offer())){
        menu[11]=shown_offer->kind;menu[17]=shown_offer->value;
        FIELD(s16,menu,4)=shown_offer->price;D_global_asm_80750AC8=shown_offer->price;
    }
    recomp_printf("FUNKY offer map=%d type=%d price=%d wallet=%d\n",current_map,(s8)menu[11],FIELD(s16,menu,4),FIELD(u16,moves,6));
}
RECOMP_PATCH void func_menu_80025E04(u8 *menu,u8 *moves){
    if(!playing_krusha()){stock_purchase(menu,moves);return;}
    if(current_map==25){
        extern void candy_purchase(u8*);
        candy_purchase(menu);return;
    }
    const Offer *offer=current_map==1?next_weapon_offer():0;
    int wallet=progress_get(WALLET,8);
    if(!offer || offer!=shown_offer || menu[11]!=offer->kind || menu[17]!=offer->value ||
       FIELD(s16,menu,4)!=offer->price || wallet<offer->price)return;
    if(offer==weapon_shop)progress_put(GUN,1,1);
    progress_put(WALLET,8,wallet-offer->price);
    stock_purchase(menu,moves);
    sync_team_weapons();
    changeCollectableCount(2,0,9999);
    recomp_printf("FUNKY sale kind=%d value=%d price=%d wallet=%d\n",offer->kind,offer->value,offer->price,progress_get(WALLET,8));
    recomp_printf("FUNKY purchase wallet=%d gun=%d ammo=%d\n",FIELD(u16,moves,6),moves[2]&1,FIELD(u16,D_global_asm_807FC950,0x2f0));
}
RECOMP_PATCH void playAnimation(u8 *actor,int role){
    if(role==0x85 && current_map==1 && actor==gPlayerPointer && playing_krusha()){
        role=141; recomp_printf("FUNKY native bazooka demonstration\n");
    }
    playActorAnimation(actor,D_global_asm_807FBB54[role*7+FIELD(int,actor,0x58)-2]);
}
u8 *shop_title(int bank,int index,int arg){
    if(current_map==1 && playing_krusha() && shown_offer==weapon_shop)return (u8*)"BAZOOKA";
    if(current_map==25 && playing_krusha())return (u8*)"PRIMITIVE ROAR";
    return getTextString(bank,index,arg);
}
RECOMP_PATCH void func_menu_80027988(void){purchase_title();}

typedef struct {
    u32 id;u8 across,down,flags,codec;u32 rgba;u8 animated,table;u16 width,height,count,ids[16];
} Sprite;
static const Sprite lime={0x4b520140,1,1,0,2,~0u,0,1,32,32,16,{7700,7701,7702,7703,7704,7705,7706,7707,7708,7709,7710,7711,7712,7713,7714,7715}};
static const Sprite silver_banana={0x4b520100,1,1,0,2,~0u,1,1,44,44,8,{7100,7101,7102,7103,7104,7105,7106,7107}};
static const Sprite silver={0x4b520101,1,1,0,2,~0u,1,1,48,42,8,{7108,7109,7110,7111,7112,7113,7114,7115}};
const void *krusha_silver_banana_icon(void) { return &silver_banana; }
const void *krusha_silver_coin_icon(void) { return &silver; }
static const Sprite shout={0x4b520131,2,1,0,2,~0u,0,1,32,64,1,{7600,7601}};
static const Sprite face={0x4b520130,2,1,0,2,~0u,0,1,32,64,1,{7001,7002}};
extern void *func_global_asm_80714C08(const void*,float,void*,int,u8);
extern void func_global_asm_80690C60(u16,void*,const void*,u8);
void *round_sprite(const void *sprite,float scale,void *actor,int bone,u8 mode){
    if(playing_krusha()){
        sprite=&lime;
        recomp_printf("FUNKY live lime shot actor=%d ammo=%d\n",FIELD(int,gCurrentActorPointer,0x58),FIELD(u16,D_global_asm_807FC950,0x2f0));
    }
    return func_global_asm_80714C08(sprite,scale,actor,bone,mode);
}
void round_trail(u16 kind,void *actor,const void *sprite,u8 mode){
    func_global_asm_80690C60(kind,actor,playing_krusha()?&lime:sprite,mode);
}
RECOMP_PATCH void func_global_asm_80694948(void){
    extern void cage_contact(u8*);
    projectile_behavior();cage_contact(gCurrentActorPointer);
}

extern int func_global_asm_806C8DE0(int),D_global_asm_80754288;
extern const void *krusha_blueprint_icon(void);
RECOMP_PATCH void *func_global_asm_806FACE8(u32 arg0){
    void *sprite;
    u32 kong;

    if(playing_krusha()){
        if(arg0==7)return (void*)&shout;
        if(arg0==12)return (void*)krusha_blueprint_icon();
        if(arg0==0)return (void*)&silver_banana;
        if(arg0==25)return (void*)&face;
        if(arg0==1 || arg0==14)return (void*)&silver;
        if(arg0==2 || arg0==3)return (void*)&lime;
    }
    sprite = 0;
    kong = func_global_asm_806C8DE0(0);
    if (arg0 == 0xD) {
        kong = D_global_asm_80754288;
        // The pad owns this color even when another playable Kong stands on it.
        if(kong==5 && current_map==42 && adventure())return (void*)&silver_banana;
    }
    switch (arg0) {
        case 0:
        case 13:
            switch (kong) {
                case 1:
                    sprite = (void*)0x8072057C;
                    break;
                case 0:
                    sprite = (void*)0x807205E8;
                    break;
                case 3:
                    sprite = (void*)0x8072060C;
                    break;
                case 2:
                    sprite = (void*)0x807205C4;
                    break;
                case 4:
                case 5:
                    sprite = (void*)0x807205A0;
                    break;
            }
            break;
        case 6:
            sprite = (void*)0x80720488;
            break;
        case 4:
            sprite = (void*)0x807204BC;
            break;
        case 2:
        case 3:
            switch (kong) {
                case 1:
                    sprite = (void*)0x807200A0;
                    break;
                case 0:
                    sprite = (void*)0x807206A8;
                    break;
                case 3:
                    sprite = (void*)0x80720854;
                    break;
                case 2:
                    sprite = (void*)0x8072029C;
                    break;
                case 4:
                    sprite = (void*)0x807201A0;
                    break;
                case 5:
                    sprite = (void*)0x80720268;
                    break;
            }
            break;
        case 1:
        case 14:
            switch (kong) {
                case 1:
                    sprite = (void*)0x807203B0;
                    break;
                case 0:
                    sprite = (void*)0x8072041C;
                    break;
                case 3:
                    sprite = (void*)0x80720440;
                    break;
                case 2:
                    sprite = (void*)0x807203F8;
                    break;
                case 4:
                case 5:
                    sprite = (void*)0x807203D4;
                    break;
            }
            break;
        case 11:
            sprite = (void*)0x807207BC;
            break;
        case 7:
            switch (kong) {
                case 1:
                    sprite = (void*)0x80720878;
                    break;
                case 0:
                    sprite = (void*)0x80720890;
                    break;
                case 3:
                    sprite = (void*)0x807208A8;
                    break;
                case 2:
                    sprite = (void*)0x807208D8;
                    break;
                case 4:
                case 5:
                    sprite = (void*)0x807208C0;
                    break;
            }
            break;
        case 5:
            sprite = (void*)0x80720508;
            break;
        case 8:
            sprite = (void*)0x8072052C;
            break;
        case 9:
            sprite = (void*)0x8072052C;
            break;
        case 10:
            sprite = (void*)0x80720558;
            break;
        case 12:
            switch (kong) {
                case 1:
                    sprite = (void*)0x807209EC;
                    break;
                case 0:
                    sprite = (void*)0x80720A34;
                    break;
                case 3:
                    sprite = (void*)0x80720A58;
                    break;
                case 2:
                    sprite = (void*)0x807207E0;
                    break;
                case 4:
                case 5:
                    sprite = (void*)0x80720A10;
                    break;
            }
            break;
        case 16:
            sprite = (void*)0x8072145C;
            break;
        case 17:
            sprite = (void*)0x80721250;
            break;
        case 18:
            sprite = (void*)0x80721200;
            break;
        case 19:
            sprite = (void*)0x8072121C;
            break;
        case 20:
            sprite = (void*)0x807214A0;
            break;
        case 21:
            sprite = (void*)0x807214B8;
            break;
        case 22:
            sprite = (void*)0x807214D0;
            break;
        case 23:
            sprite = (void*)0x807214E8;
            break;
        case 24:
            sprite = (void*)0x80721500;
            break;
    }
    return sprite;
}
