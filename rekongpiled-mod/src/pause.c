// The official player owns the pause display list, aspect handling and sprite
// lifecycle. Extend the controller and its data sources at the Adventure boundary.
#include "modding.h"
#include "campaign-worlds.h"
typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
typedef struct {
    float phase, spin;
    s16 area[2], scroll[2], angle;
    s8 page, next_page, kong, bank;
} Menu;

typedef struct {
    u32 id;
    u8 across, down, flags, codec;
    u32 rgba;
    u8 animated, table;
    unsigned short width, height, frames, images[2];
} Face;

_Static_assert(__builtin_offsetof(Menu, page) == 0x12, "native pause menu layout");
_Static_assert(__builtin_offsetof(Face, images) == 0x14, "native sprite layout");
static const Face face = {0x4b525553, 2, 1, 0, 2, 0xffffffff, 0, 1, 32, 64, 1, {7001, 7002}};
static const struct {
    u32 id;
    u8 across, down, flags, codec;
    u32 rgba;
    u8 animated, table;
    unsigned short width, height, frames, images[8];
} silver_blueprint = {0x4b520102,1,1,0,2,0xffffffff,1,1,48,42,8,{7116,7117,7118,7119,7120,7121,7122,7123}};
extern const void *krusha_silver_banana_icon(void), *krusha_silver_coin_icon(void);
extern u8 D_global_asm_807FDB1D, D_global_asm_807FC80F;
extern u8 D_global_asm_80721518[];
const void *krusha_blueprint_icon(void){ return &silver_blueprint; }
const void *krusha_hud_face(void){ return &face; }
const s16 pause_angles[6] = {0, 682, 1364, 2046, 2728, 3410};
u8 pause_unlocked[6] = {1, 0, 0, 0, 0, 0};

extern int adventure(void),krusha_recruited(void),progress_get(int,int);
extern int isFlagSet(short,u8),countSetFlags(int,int,u8),func_global_asm_806C8DE0(int);
extern u8 D_global_asm_807FC950[];
extern u8 current_file,D_global_asm_80750530[],D_global_asm_807505D0;
extern unsigned krushaRecruitmentKeys(unsigned file);
extern s8 D_global_asm_80750560[],D_global_asm_807FC80C,D_global_asm_807FC818[];
extern s16 D_global_asm_807FC828[],D_global_asm_807FC836;
extern void *D_global_asm_80750518[];
extern float D_global_asm_807FC840[],D_global_asm_807FC868[],D_global_asm_807FC890[];
extern char D_global_asm_807211D0[],D_global_asm_80720C34[],D_global_asm_80720D80[],D_global_asm_80720D5C[];
extern char D_global_asm_80720D38[],D_global_asm_8072104C[];
extern void pause_control(void),pause_stock_control(void),func_global_asm_806ABE3C(void);
extern int pause_start_scroll(Menu*,int,int),func_global_asm_806ABC94(Menu*,int,int);
extern void func_global_asm_806AA304(Menu*,int),func_global_asm_806AB4EC(Menu*,const void*,int,int,float,u8,int);
extern void pause_label(Menu*,int,int,int,int,int,int,int);
extern void *pause_heading(void*,Menu*,int),*printText(void*,s16,s16,float,char*);
extern void *pause_fraction(s16,s16,s16,s16,void*,s8,float);
extern float func_global_asm_80612794(int),func_global_asm_80612790(int);

extern int silver_banana_count(int),silver_coin_count(int);
static int log_fraction,shown_world=-1;
u8 pause_has_details;
static struct {
    int bananas[CAMPAIGN_COUNT], coins[CAMPAIGN_COUNT], gbs[CAMPAIGN_COUNT];
    int held[CAMPAIGN_COUNT], returned[CAMPAIGN_COUNT], wallet;
    int native_blueprints, silver_blueprints, silver_coins;
} totals;
enum { FIRST_COIN = 0x18C, FIRST_NATIVE_BLUEPRINT = 0x1D5, NATIVE_BLUEPRINT_COUNT = 40 };

static int valid(void) {
    return adventure() && current_file < 3;
}

static int world(Menu *menu, int bank) {
    return D_global_asm_80750560[menu->area[bank]];
}

static int bits(int start, int length) {
    unsigned value = progress_get(start, length);
    int count = 0;
    for (; value; value >>= 1) count += value & 1;
    return count;
}

void pause_totals(void) {
    enum { WALLET = 488 };
    func_global_asm_806ABE3C();
    pause_has_details=D_global_asm_807FC828[0]>0 || krushaRecruitmentKeys(current_file);
    for (int k = 0; k < 5; k++) pause_unlocked[k] = D_global_asm_80750530[k];
    pause_unlocked[5]=krusha_recruited();
    totals.wallet=pause_unlocked[5]?progress_get(WALLET,8):0;
    totals.native_blueprints=countSetFlags(FIRST_NATIVE_BLUEPRINT,NATIVE_BLUEPRINT_COUNT,0);
    totals.silver_blueprints=0;
    totals.silver_coins=0;
    for(int w=0;w<CAMPAIGN_COUNT;w++){
        totals.bananas[w]=pause_unlocked[5]?silver_banana_count(w):0;
        totals.coins[w]=pause_unlocked[5]?silver_coin_count(w):0;
        totals.held[w]=pause_unlocked[5]?progress_get(blueprint_bit(w),1):0;
        totals.returned[w]=pause_unlocked[5]?progress_get(snide_bit(w),1):0;
        totals.gbs[w]=pause_unlocked[5]?bits(boss_bit(w),2)+totals.returned[w]:0;
        totals.silver_blueprints+=totals.held[w];
        totals.silver_coins+=totals.coins[w];
    }
}

RECOMP_PATCH void func_global_asm_806A8158(void) {
    if (valid()) pause_control();
    else pause_stock_control();
}

int pause_world_input(Menu *m,int moving,int input){
    // Only the first tick of a personal-page change needs our sprite builder.
    // The host handles all movement and its interpolation reset on arrival.
    if(!moving && m->page==1 && (input&12))return pause_start_scroll(m,0,input);
    return func_global_asm_806ABC94(m,moving,input);
}
extern void krushaPauseTotalsBuild(void*);
extern int krushaPauseTotalsCategory(void);
extern void *krushaPauseTotalsDraw(void*,void*);
extern void *func_global_asm_806A92B4(void*,void*);

// Mode 10 reads the five faces' positions from the previous draw. Give the
// sixth face's mode 3 sprite the same snapshot without extending host arrays.
static Menu wheel_snapshot;
void *pause_draw_categories(void *dl,void *actor){
    Menu *m=*(Menu**)((u8*)actor+0x174);
    if(m->page==1)wheel_snapshot=*m;
    else wheel_snapshot.phase=2; // Retire outgoing wheel sprites.
    if(!valid() || m->page!=3)return func_global_asm_806A92B4(dl,actor);
    // Let the official player's render callback build its interpolated common
    // display list. Its eight-category heading and fraction occupy case 3.
    m->page=-1;
    dl=func_global_asm_806A92B4(dl,actor);
    m->page=3;
    dl=krushaPauseTotalsDraw(dl,m);
    extern unsigned krushaColoredKeysPauseTrace[];
    static int last=-1,previous_alpha=-1;
    int category=krushaPauseTotalsCategory(),alpha=krushaColoredKeysPauseTrace[3];
    if(last!=category || (category==8 && alpha!=previous_alpha && (alpha==72 || alpha==255))){
        extern u8 D_global_asm_807FC83C;
        recomp_printf("PAUSE category=%d choices=%d keys=%d mask=%x alpha=%d,%d,%d,%d,%d\n",category,D_global_asm_807FC83C,krushaColoredKeysPauseTrace[2],krushaColoredKeysPauseTrace[1],
            alpha,krushaColoredKeysPauseTrace[4],krushaColoredKeysPauseTrace[5],krushaColoredKeysPauseTrace[6],krushaColoredKeysPauseTrace[7]);
    }
    last=category;previous_alpha=alpha;
    return dl;
}
static void pause_blueprint(Menu *m,const void *icon,int held,int returned){
    // Let the host apply its usual inactive-blueprint tint.
    D_global_asm_807FC80F=held!=0;
    D_global_asm_807FDB1D=3; // Host ALIGN_LEFT.
    func_global_asm_806AB4EC(m,icon,38,125,.75f,2,2);
    if(returned){
        D_global_asm_807FDB1D=3;
        func_global_asm_806AB4EC(m,D_global_asm_80721518,38,125,.35f,2,13);
    }
}

static void pause_inventory_coins(Menu *m){
    // Silver coins have their own permanent pickup records. Use those to
    // open the inventory counter when no native coin has been found yet.
    unsigned kong=func_global_asm_806C8DE0(0);
    if(kong>=6)return;
    int coins=kong==5?totals.wallet:*(const u16 *)(D_global_asm_807FC950+0x5e*kong+6);
    pause_label(m,290,90,-15,-10,coins,1,0x80);
    D_global_asm_807FDB1D=5; // Host ALIGN_RIGHT.
    func_global_asm_806AB4EC(m,kong==5?krusha_silver_coin_icon():(const void *)1,290,90,.75f,2,1);
}

void pause_build(Menu *m,int update){
    if (!valid()) {
        func_global_asm_806AA304(m, update);
        return;
    }
    if(m->page==1 && m->kong==5 && !pause_unlocked[5])m->kong=0;
    log_fraction=1;shown_world=-1;
    int selected_world=world(m,m->bank);
    int w=(unsigned)selected_world<CAMPAIGN_COUNT?selected_world:0;
    recomp_printf("PAUSE page=%d kong=%d world=%d cb=%d coins=%d wallet=%d gb=%d bp=%d/%d team=%d\n",m->page,m->kong,world(m,m->bank),totals.bananas[w],totals.coins[w],totals.wallet,totals.gbs[w],totals.held[w],totals.returned[w],D_global_asm_807FC828[0]);
    if(m->page==3){
        m->page=-1;func_global_asm_806AA304(m,update);m->page=3;
        krushaPauseTotalsBuild(m);
    }else if(m->page==1 && m->kong==5){
        // Run the player's common bank and interpolation setup. Its five-Kong
        // personal builder would consult medal and stock blueprint flag tables.
        m->page=-1;
        func_global_asm_806AA304(m,update);
        m->page=1;
        if(!update){
            for(int i=0;i<5;i++){
                const void *icon=pause_unlocked[i]?D_global_asm_80750518[i]:D_global_asm_807211D0;
                func_global_asm_806AB4EC(m,icon,i,i,.75f,2,10);
                func_global_asm_806AB4EC(m,icon,i+5,i+5,.75f,2,10);
            }
            func_global_asm_806AB4EC(m,D_global_asm_80720C34,160,120,.75f,2,0);
            if(D_global_asm_807505D0){
                func_global_asm_806AB4EC(m,D_global_asm_80720D80,160,25,.5f,2,11);
                func_global_asm_806AB4EC(m,D_global_asm_80720D5C,160,25,.5f,2,12);
            }
        }
        if((unsigned)selected_world<CAMPAIGN_COUNT){
            if(w<7){
                pause_label(m,30,42,12,-10,totals.bananas[w],2,0);
                D_global_asm_807FDB1D=3; // Host ALIGN_LEFT.
                func_global_asm_806AB4EC(m,krusha_silver_banana_icon(),30,42,.75f,2,2);
            }
            if(totals.native_blueprints || totals.silver_blueprints)
                pause_blueprint(m,&silver_blueprint,totals.held[w],totals.returned[w]);
            func_global_asm_806AB4EC(m,(void*)9,145,203,1,2,2);
        }
    }else{
        func_global_asm_806AA304(m,update);
        if(m->page==0 && totals.silver_coins && !isFlagSet(FIRST_COIN,0))
            pause_inventory_coins(m);
        if(m->page==1 && (unsigned)selected_world<CAMPAIGN_COUNT &&
           totals.silver_blueprints && !totals.native_blueprints){
            // The stock builder did not add a slot. Its sprite resolver uses
            // the selected Kong for colored blueprints.
            extern u8 current_character_index[];
            u8 player=current_character_index[0];
            current_character_index[0]=m->kong;
            pause_blueprint(m,(const void *)12,0,0);
            current_character_index[0]=player;
        }
    }
    // The host builder adds these prompts after the first Golden Banana.
    // Add the same sprites when a colored key opened the detail pages earlier.
    if(!update && pause_has_details && !D_global_asm_807FC828[0]){
        D_global_asm_807FDB1D=3; // Host ALIGN_LEFT.
        func_global_asm_806AB4EC(m,D_global_asm_80720D38,45,200,1,2,1);
        D_global_asm_807FDB1D=5; // Host ALIGN_RIGHT.
        func_global_asm_806AB4EC(m,D_global_asm_8072104C,275,200,1,2,1);
    }
    if(m->page==1 && !update){
        m->angle=pause_angles[m->kong];
        wheel_snapshot=*m;
        const void *icon=pause_unlocked[5]?(const void*)&face:(const void*)D_global_asm_807211D0;
        func_global_asm_806AB4EC(&wheel_snapshot,icon,pause_angles[5],0,.66f,2,3);
    }
}
RECOMP_PATCH void func_global_asm_806AB808(Menu *m,int x,int y,int dx,int dy,int n,int mode,int style){
    if(valid() && m->page==2 && x==36 && y==42){
        int w=world(m,m->bank);
        if((unsigned)w<CAMPAIGN_COUNT){
            n+=totals.bananas[w];
            recomp_printf("PAUSE %s team bananas=%d\n",((const char*[]){"Japes","Aztec","Factory","Galleon","Forest","Caves","Castle","Isles"})[w],n);
        }
    }
    pause_label(m,x,y,dx,dy,n,mode,style);
}

static int sixth_name;
void *pause_name(void *dl,s16 x,s16 y,float scale,char *text){
    return printText(dl,x,y,scale,sixth_name?"KRUSHA":text);
}
static int fraction_world=-1, personal;
RECOMP_PATCH void *func_global_asm_806ABA6C(void *dl,Menu *m,int bank){
    int active=valid(),six=active && m->page==1 && m->kong==5;
    sixth_name=six;
    dl=pause_heading(dl,m,bank);
    sixth_name=0;
    fraction_world=active?world(m,bank):-1;personal=six;
    if(!active || m->page!=1)return dl;
    float open=1-m->phase;
    int dy=4*m->scroll[bank];
    if(open>.05f){
        for(int i=0;i<5;i++){
            int idx=bank*5+i, angle=pause_angles[i]-m->angle;
            D_global_asm_807FC840[idx]=640+func_global_asm_80612794(angle)*180*open;
            D_global_asm_807FC868[idx]=480-func_global_asm_80612790(angle)*180*open+dy;
            D_global_asm_807FC890[idx]=(pause_unlocked[i]?2.65f:3.5f)*open;
        }
    }
    // Both page banks are rendered during a vertical scroll. Submit the
    // extra ledger only for the settled, visible bank, once per frame.
    if(six && bank==m->bank && dy==0 && (unsigned)fraction_world<CAMPAIGN_COUNT && open>.90f && m->spin<.1f){
        if(shown_world!=fraction_world){
            shown_world=fraction_world;
            recomp_printf("PAUSE visible ledger world=%d bananas=%d coins=%d\n",shown_world,totals.bananas[shown_world],totals.coins[shown_world]);
        }

    }
    return dl;
}
RECOMP_PATCH void *func_global_asm_806AA09C(s16 x,s16 y,s16 n,s16 max,void *dl,s8 style,float scale){
    // A heading precedes each visible bank's fraction. Consume that context
    // once, including when a second, off-screen bank is drawn during a scroll.
    int area = fraction_world;
    int krusha_selected = personal;
    fraction_world = -1;
    personal = 0;
    if(valid()){
        if (max == 25 && (unsigned)area<CAMPAIGN_COUNT) {
            n += totals.gbs[area];
            max = 28;
        } else if (max == 5 && krusha_selected) {
            if ((unsigned)area>=CAMPAIGN_COUNT) return dl;
            n = totals.gbs[area];
            max = 3;
        } else if(style==1 && D_global_asm_807FC80C>=0 && D_global_asm_807FC80C<9){
            int category=krushaPauseTotalsCategory();
            if(category==0 && max==200)max=200+3*CAMPAIGN_COUNT;
            if(category==7 && max==40)max=40+CAMPAIGN_COUNT;
        }
    }
    if(log_fraction && y>=0 && y<960 && (max==3 || max==5 || max==28)){
        recomp_printf("PAUSE drawn GB=%d/%d y=%d\n",n,max,y);
        log_fraction=0;
    }
    return pause_fraction(x,y,n,max,dl,style,scale);
}
