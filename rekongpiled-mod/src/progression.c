// The native player has room for a sixth CharacterProgress record but saves
// five. Use the same seven donation fields as the ROM expansion.
#include "modding.h"
#include "campaign-worlds.h"
typedef unsigned char u8;
extern u8 current_file,D_global_asm_807FC950[];
extern short D_global_asm_807FC930[],D_global_asm_807FC828[];
extern int current_map,progress_get(int,int),silver_banana_count(int),isFlagSet(short,int);
extern void progress_put(int,int,int),native_feed(void),fast_feed(void);
extern int speed_mode_active(void);
extern int native_percentage(void);
static short *field(int offset,int world){return (short*)(D_global_asm_807FC950+5*0x5e + offset+world*2);}
int silver_fed(int world){return (unsigned)world<7?progress_get(384+7*world,7):0;}

extern void native_load_slot(u8,int),native_save_slot(void),native_team_totals(void);
RECOMP_PATCH void func_global_asm_8060DC3C(u8 slot,int refill){
    native_load_slot(slot,refill);
    if(current_file>=3)return;
    for(int w=0;w<8;w++){
        int fed=silver_fed(w), collected=silver_banana_count(w);
        if(fed>collected)fed=collected;
        *field(0x26,w)=fed;
        *field(0xa,w)=collected-fed;
        *field(0x42,w)=progress_get(snide_bit(w),1)+progress_get(boss_bit(w),1)+progress_get(cage_bit(w),1);
        if(w<7)D_global_asm_807FC930[w]+=fed;
    }
}
static void store_donations(void){
    if(current_file>=3 || current_map!=42)return;
    for(int w=0;w<7;w++){
        int fed=*field(0x26,w);
        if(fed!=silver_fed(w) && fed>=0 && fed<=silver_banana_count(w))progress_put(384+7*w,7,fed);
    }
}
RECOMP_PATCH void func_global_asm_8060DEC8(void){store_donations();native_save_slot();}
RECOMP_PATCH void func_global_asm_806BE09C(void){
    if(current_map==42 && speed_mode_active())fast_feed();
    else native_feed();
    store_donations();
}

// B. Locker and the Adventure HUD ask a different question from the file menu:
// how many Golden Bananas the team owns right now. Preserve the stock count
// and include the sixth progress record maintained by pickups and file load.
extern int native_gate_total(void),adventure(void);
RECOMP_PATCH int func_global_asm_806FB418(void){
    int total=native_gate_total();
    if(adventure() && current_file<3){
        for(int w=0;w<8;w++)total+=*field(0x42,w);
    }
    return total;
}

// All callers of the vanilla collector start with freshly calculated team totals.
// The pause ledger and file-select percentage therefore see the same earned rewards.
RECOMP_PATCH void func_global_asm_806ABE3C(void){
    native_team_totals();
    if(current_file>=3)return;
    for(int w=0;w<8;w++){
        int returned=progress_get(snide_bit(w),1);
        D_global_asm_807FC828[0]+=returned+progress_get(boss_bit(w),1)+progress_get(cage_bit(w),1);
        D_global_asm_807FC828[7]+=returned;
    }
}
/* Both the native file preview and Start with all Kongs call this once,
 * after loading the slot and tallying the original five. */
extern void add_krusha_to_file_card(void);
RECOMP_PATCH int func_menu_80032304(void){
    int ordinary=native_percentage();
    add_krusha_to_file_card();
    short *t=D_global_asm_807FC828;
    if(current_file<3 && t[0]==225 && t[1]==10 && t[2]==8 && t[3]==40 && t[4]==1 && t[5]==20 && t[6]==1 && t[7]==48 && isFlagSet(0x12d,0))return 111;
    return ordinary;
}
