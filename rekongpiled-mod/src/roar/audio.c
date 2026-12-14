#include "modding.h"
#include <ultra64.h>
#include <PR/libaudio.h>
#include "scream.h"

extern u8 asset_voice_left[],asset_voice_right[];
extern ALBank *D_global_asm_8076D1F8;
extern void *func_global_asm_80737638(ALBank*,s16,u16,u8,f32,u8,void**);
extern void func_global_asm_80737924(void*);
extern int current_map;
extern u32 object_timer;
enum { BOOKS=0x450f0000, LEFT=0x45100000, RIGHT=0x45110000 };
enum { TAP=0x45110000+0x20000, TAP_BYTES=240*9 };
extern u8 asset_prison_tap[];
static ALEnvelope tap_envelope={0,173468,0,127,0};
static ALKeyMap tap_key={.keyBase=46};
static ALWaveTable tap_wave={.base=(u8*)TAP,.len=TAP_BYTES,.type=AL_ADPCM_WAVE,.flags=1};
static ALSound tap_sound={&tap_envelope,&tap_key,&tap_wave,64,107,1};
static ALInstrument tap_inst={.soundCount=1,.soundArray={&tap_sound}};
static ALBank tap_bank={.instCount=1,.flags=1,.sampleRate=22050,.instArray={&tap_inst}};
void krushaPlayPrisonTap(u16 volume){
    if(!D_global_asm_8076D1F8)return;
    ALSound *stock=D_global_asm_8076D1F8->instArray[0]->soundArray[0x8a];
    OSPri pri=osGetThreadPri(0);
    osSetThreadPri(0,0x1a);
    tap_wave.waveInfo.adpcmWave.book=stock->wavetable->waveInfo.adpcmWave.book;
    u8 reverb=*(u8*)0x8077058e;
    func_global_asm_80737638(&tap_bank,1,volume,63,.85719654f,reverb>=0x15?reverb*100/255:0,0);
    osSetThreadPri(0,pri);
}
static ALEnvelope envelope={0,KRUSHA_SCREAM_MICROSECONDS,0,127,127};
static ALKeyMap key={.keyBase=60};
static ALWaveTable wave[2]={
    {.base=(u8*)LEFT,.len=KRUSHA_SCREAM_LEFT_BYTES,.type=AL_ADPCM_WAVE,.flags=1},
    {.base=(u8*)RIGHT,.len=KRUSHA_SCREAM_RIGHT_BYTES,.type=AL_ADPCM_WAVE,.flags=1}
};
static ALSound sound[2]={{&envelope,&key,wave,64,127,1},{&envelope,&key,wave+1,64,127,1}};
static ALInstrument inst[2]={
    {.volume=127,.pan=64,.priority=64,.flags=1,.soundCount=1,.soundArray={sound}},
    {.volume=127,.pan=64,.priority=64,.flags=1,.soundCount=1,.soundArray={sound+1}}
};
static ALBank bank[2]={
    {.instCount=1,.flags=1,.sampleRate=22050,.instArray={inst}},
    {.instCount=1,.flags=1,.sampleRate=22050,.instArray={inst+1}}
};
static void *handles[2];
static unsigned reads[2],misses,starved,stock_calls,max_offset[2];
static u8 *const sources[2]={asset_voice_left,asset_voice_right};
static const u32 starts[2]={LEFT,RIGHT};
static const u32 sizes[2]={KRUSHA_SCREAM_LEFT_BYTES,KRUSHA_SCREAM_RIGHT_BYTES};
static const u8 *const books[2]={(u8*)&scream_left_book,(u8*)&scream_right_book};
static int prepare(void){
    // CPU-side metadata is readable in mod RAM. The RSP reads its own
    // coefficients from a fresh native DMA cache page on each decoder pull.
    wave[0].waveInfo.adpcmWave.book=(ALADPCMBook*)books[0];
    wave[1].waveInfo.adpcmWave.book=(ALADPCMBook*)books[1];
    return 1;
}
s32 supply_private_page(OSIoMesg *msg,s32 priority,s32 direction,u32 addr,void *dst,u32 length,OSMesgQueue *queue){
    u8 *out=dst;
    unsigned right=addr>=RIGHT, offset=addr-starts[right];
    if(addr>=TAP && addr-TAP<TAP_BYTES){
        unsigned pos=addr-TAP;
        for(u32 i=0;i<length;i++)out[i]=pos+i<TAP_BYTES?asset_prison_tap[pos+i]:0;
    }else if(addr==BOOKS){
        for(u32 i=0;i<length;i++){
            if(i<sizeof(scream_left_book))out[i]=books[0][i];
            else if(i>=144 && i-144<sizeof(scream_right_book))out[i]=books[1][i-144];
            else out[i]=0;
        }
    }else if(offset<sizes[right]){
        for(u32 i=0;i<length;i++)out[i]=offset+i<sizes[right]?sources[right][offset+i]:0;
    }else{
        starved++;for(u32 i=0;i<length;i++)out[i]=0;
    }
    misses++;
    s32 result=osSendMesg(queue,(OSMesg)msg,OS_MESG_NOBLOCK);
    if(result)starved++;
    return result;
}
extern s32 native_private_dma(s32,s32,void*);
typedef struct CachePage {struct CachePage *next,*prev; u32 address,stamp;u8 *data;} CachePage;
extern struct {u32 initialized;CachePage *active,*free;} D_global_asm_80770188;
static s32 page_read(u32 addr,s32 bytes,void *state){
    s32 result=native_private_dma(addr,bytes,state);
    // Verify that the returned pointer really belongs to the requested native
    // cache window. Stock falls back to a list node when its cache is full.
    for(CachePage *p=D_global_asm_80770188.active;p;p=p->next){
        u32 offset=addr-p->address;
        if(offset<2048 && offset+bytes<=2048 && (((u32)p->data+offset)&0x1fffffff)==(u32)result)return result;
    }
    starved++;
    return result;
}
static s32 dispatch(s32 addr,s32 bytes,void *state){
    unsigned ch=(unsigned)addr>=RIGHT;
    reads[ch]++;
    unsigned end=(unsigned)addr-starts[ch]+bytes;
    if(max_offset[ch]<end)max_offset[ch]=end;
    return page_read(addr,bytes,state);
}
typedef struct {u8 pad[0x20];ALWaveTable *table;s32 bookbytes;ALDMAproc fetch;void *dma_state;} Decoder;
extern void *native_pull(Decoder*,short*,int,void*);
RECOMP_PATCH void *func_global_asm_80740100(Decoder *voice,short *offset,int count,void *commands){
    if(voice->table==&tap_wave){
        ALDMAproc original=voice->fetch;
        voice->fetch=native_private_dma;
        void *result=native_pull(voice,offset,count,commands);
        voice->fetch=original;
        return result;
    }
    if(voice->table!=wave && voice->table!=wave+1){stock_calls++;return native_pull(voice,offset,count,commands);}
    unsigned ch=voice->table==wave+1;
    unsigned phys=page_read(BOOKS,288,voice->dma_state);
    voice->table->waveInfo.adpcmWave.book=(ALADPCMBook*)((phys|0x80000000)+ch*144);
    ALDMAproc original=voice->fetch;
    voice->fetch=dispatch;
    void *result=native_pull(voice,offset,count,commands);
    voice->fetch=original;
    // The sound player may read orders and predictor counts between pulls.
    voice->table->waveInfo.adpcmWave.book=(ALADPCMBook*)books[ch];
    return result;
}
RECOMP_EXPORT void play_roar_audio(void){
    if(!D_global_asm_8076D1F8)return;
    prepare();
    OSPri pri=osGetThreadPri(0);
    osSetThreadPri(0,0x1a);
    for(int i=0;i<2;i++){
        if(handles[i])func_global_asm_80737924(handles[i]);
        func_global_asm_80737638(bank+i,1,32767,i?127:0,1.0f,0,&handles[i]);
    }
    osSetThreadPri(0,pri);
}

// Snapshot the production decoder while an optional verification mod is active.
RECOMP_EXPORT void roar_audio_snapshot(unsigned *out){
    out[0]=reads[0];out[1]=reads[1];out[2]=misses;out[3]=starved;out[4]=stock_calls;
    out[5]=(unsigned)handles[0];out[6]=(unsigned)handles[1];
    out[7]=max_offset[0];out[8]=max_offset[1];
}
