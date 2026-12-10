#include "../include/common.h"

extern int krushaSinglePlayerAdventure(void);
extern void* stage40NativeLoad(void*,s32,u8);
extern Gfx* stage40NativeDraw(Gfx*,u8*);

void* stage40Load(void* actor,s32 id,u8 flags) {
    if (id==0xDB && krushaEnabled() && krushaSinglePlayerAdventure()) flags|=0x40;
    return stage40NativeLoad(actor,id,flags);
}

/* Matrix 0..22 retain native bone-local coordinates. Blended vertices are
 * stored in global bind coordinates. Subtract each bind origin before
 * interpolating its two native pose matrices. */
Gfx* stage40Draw(Gfx* start,u8* actor) {
    Gfx* end=stage40NativeDraw(start,actor);
    u8* header=*(u8**)actor;
    if (*(u8**)(actor+0x4C)) header=*(u8**)(actor+0x4C);
    if (*(u8**)(actor+0x50)) header=*(u8**)(actor+0x50);
    if (!header || header[0x20]!=23 || header[0x21]!=1) return end;
    u8* data=*(u8**)header;
    if (*(u32*)data!=0x4B343021) return end;
    Mtx* source=*(Mtx**)(actor+8);
    u32 count=*(u32*)(data+8);
    Mtx* out=dk_malloc((23+count+23)*sizeof(Mtx));
    if (!out) return start;
    f32 (*pose)[4][4]=(void*)(out+23+count);
    f32 (*centers)[3]=(void*)(data+16);
    u8* recipe=(u8*)(centers+23);
    for (int i=0;i<23;i++) {
        out[i]=source[i];
        guMtxL2F(pose[i],source+i);
        for (int j=0;j<3;j++)
            for (int k=0;k<3;k++) pose[i][3][j]-=centers[i][k]*pose[i][k][j];
    }
    for (int i=0;i<count;i++,recipe+=4) {
        f32 matrix[4][4];
        f32 w=recipe[2]*(1.0f/32.0f);
        for (int j=0;j<4;j++) {
            for (int k=0;k<3;k++) {
                f32 a=pose[recipe[0]][j][k], b=pose[recipe[1]][j][k];
                matrix[j][k]=a+(b-a)*w;
            }
            matrix[j][3]=(j==3);
        }
        guMtxF2L(matrix,out+23+i);
    }
    osWritebackDCache(out,(23+count)*sizeof(Mtx));
    end[-3].words.w1=(u32)out&0x1fffffff;
    ((void(*)(void*))0x8061134C)(out);
    return end;
}
