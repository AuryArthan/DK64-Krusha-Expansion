#include "modding.h"
#include <ultra64.h>

extern OSMesgQueue D_global_asm_807EE0D0;
extern u8 D_global_asm_80746834;

// Only the EEPROM worker calls this serial wait. The host timer thread may
// still inspect the one-shot timer after waking the worker. Keep the timer
// alive when the worker reuses its stack to build the next save record.
RECOMP_PATCH void func_global_asm_8060B84C(float milliseconds) {
    static OSTimer timer;
    OSMesg received;
    // Both native waits (1 and 15 ms) use microseconds * 3000 / 64.
    u32 micros = (u32)(milliseconds * 1000.0f);
    osSetTimer(&timer, ((u64)micros * 3000) >> 6, 0, &D_global_asm_807EE0D0, NULL);
    D_global_asm_80746834 = 1;
    osRecvMesg(&D_global_asm_807EE0D0, &received, OS_MESG_BLOCK);
    D_global_asm_80746834 = 0;
}
