#include "game.h"

enum { CANDY = 25, LESSON_BIT = 508 };
static int lesson, greeted;
extern void func_global_asm_8060DEC8(void);
extern void stock_shop_control(u8*,KongBase*,int);
extern void stock_load_text(void*,u16,u8);
extern u8 stock_action(s16,void*,u8),krushaRoarStart(void);
extern void progress_put(int,int,int);

static void restore_ownership(void) {
    u8 upgrades=0;
    for(int k=0;k<5;k++)upgrades|=D_global_asm_807FC950[k].instrument_bitfield;
    D_global_asm_807FC950[5].instrument_bitfield=(upgrades&14)|progress_get(LESSON_BIT,1);
}
static int capacity(void) {
    int bits=D_global_asm_807FC950[5].instrument_bitfield, count=1;
    if(!(bits&1))return 0;
    while(bits){count++;bits>>=1;}
    return count*5;
}
void refill_roar_on_load(void) {
    if(current_file>=3)return;
    restore_ownership();
    D_global_asm_807FC950[5].instrument_energy=capacity()/2;
}
RECOMP_CALLBACK("*",dk64recomp_every_frame) void update_roar_ownership(void) {
    if(!adventure() || current_file>=3 || object_timer<12 || !gPlayerPointer)return;
    restore_ownership();
}
RECOMP_CALLBACK("*",recomp_on_map_load) void clear_lesson(void){lesson=greeted=0;}
void candy_offer(u8 *menu) {
    if(!progress_get(LESSON_BIT,1)){
        menu[11]=4;menu[17]=1;lesson=1;
    }
    recomp_printf("CANDY offer lesson=%d type=%d\n",lesson,(signed char)menu[11]);
}
void candy_purchase(u8 *menu) {
    if(!lesson || menu[11]!=4 || menu[17]!=1 || progress_get(LESSON_BIT,1))return;
    progress_put(LESSON_BIT,1,1);
    restore_ownership();
    D_global_asm_807FC950[5].instrument_energy=capacity();
    func_global_asm_8060DEC8();
    recomp_printf("CANDY learned energy=%d\n",D_global_asm_807FC950[5].instrument_energy);
}
RECOMP_PATCH void func_menu_80027028(u8 *menu,KongBase *moves,int flag) {
    if(current_map==CANDY && sixth_player()){
        if(lesson && !progress_get(LESSON_BIT,1) && menu[13]==1 && (menu[14]==1 || menu[14]==5))
            menu[14]=10;
        if(menu[13]==3 && menu[14]==1){
            KongBase farewell=*moves;
            farewell.instrument_bitfield&=~1;
            stock_shop_control(menu,&farewell,flag);
            return;
        }
    }
    stock_shop_control(menu,moves,flag);
}
RECOMP_PATCH void loadText(void *actor,u16 bank,u8 index) {
    if(current_map==CANDY && bank==9 && sixth_player() && actor && ((actorData*)actor)->actorType==191){
        if(lesson && index==18)index=23;
        else if(progress_get(LESSON_BIT,1)){
            // Her native first-instrument sale also queues the shared-melon announcement.
            if(!index || (lesson && (index==1 || index==10 || index==21)))return;
        }else if(lesson && (!index || index==3 || index==4)){
            if(greeted)return;
            greeted=1;index=22;
        }
        recomp_printf("CANDY dialogue=%d\n",index);
    }
    stock_load_text(actor,bank,index);
}
RECOMP_PATCH u8 setAction(s16 action,void *actor,u8 player) {
    if(action==0x53 && !player && sixth_player()){
        if(current_map!=CANDY)return krushaRoarStart();
        if(lesson){
            roar_pose(gPlayerPointer);
            play_roar_audio();
            recomp_printf("CANDY demonstration\n");
        }
        return 1;
    }
    u8 accepted=stock_action(action,actor,player);
    extern void select_gb_victory(void);
    if(accepted && action==0x29)select_gb_victory();
    extern void m4EncounterActionResult(s16,void*,u8,u8);
    m4EncounterActionResult(action,actor,player,accepted);
    return accepted;
}
