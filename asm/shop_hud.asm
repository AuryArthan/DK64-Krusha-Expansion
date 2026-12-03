; Native 806F9848 creates the currency sprite, the face, then the amount.
; Reuse the retired title renderer's body in the global overlay. This keeps
; the same boot allocation and the hook is available whenever the HUD draws.
.create "obj/shop-hud.bin", 0x8071376C
.area 0x807138A4 - 0x8071376C
mirrorShopHUDInit:
    lui t0, hi(mirrorModeEnabled)
    lw t0, lo(mirrorModeEnabled)(t0)
    beqz t0, @@native
    li t1, 1
    beq a0, t1, @@currency
    li t2, 14
    bne a0, t2, @@native
    nop
@@currency:
    lui t0, hi(CurrentMap)
    lw t0, lo(CurrentMap)(t0)
    beq t0, t1, @@shop      ; Funky
    li t2, 5
    beq t0, t2, @@shop      ; Cranky
    li t2, 25
    bne t0, t2, @@native    ; Candy
    nop
@@shop:
    addiu sp, sp, -0x20
    sw ra, 0x1C(sp)
    lui t0, hi(HUD)
    lw t0, lo(HUD)(t0)
    sll t2, a0, 1
    addu t2, t2, a0
    sll t2, t2, 4           ; HUD entries are 0x30 bytes
    addu t0, t0, t2
    sw t0, 0x18(sp)
    beq a0, t1, @@place
    li t2, 30               ; wallet on the left
    li t2, 290              ; asking price on the right
@@place:
    jal 0x806F9848          ; native constructor sets digit alignment from X
    sw t2, 8(t0)
    lw t0, 0x18(sp)
    lw t0, 0x28(t0)         ; currency icon
    lw t1, 0x18(t0)         ; portrait node
    lw t1, 0x14(t1)
    lw t1, 8(t1)            ; portrait sprite
    lwc1 f0, 0x360(t1)
    neg.s f0, f0
    swc1 f0, 0x360(t1)      ; flip just the face, around its own center
@@slide:
    lwc1 f0, 4(t0)
    neg.s f0, f0
    swc1 f0, 4(t0)          ; enter/leave from the new side of the screen
    lw t0, 0x18(t0)
    bnez t0, @@slide
    nop
    lw ra, 0x1C(sp)
    jr ra
    addiu sp, sp, 0x20
@@native:
    j 0x806F9848
    nop

; The remaining space in this retired routine holds both transition adapters.
wideGradientFade:
    addiu sp,sp,-0x20
    sw ra,0x1C(sp)
    jal 0x80703AB0          ; original gradient, including its opacity
    sw a0,0x18(sp)          ; first command in this draw
    lw a0,0x18(sp)
    or a1,v0,r0             ; first unused command
    lw ra,0x1C(sp)
    j fullViewportTint      ; same scoped projection as water and weather
    addiu sp,sp,0x20

wideIrisVertexAddress:
    lui t0,hi(ScreenRatio)
    lbu t0,lo(ScreenRatio)(t0)
    beqz t0,@@address       ; a0 already points at the native 4:3 quad
    nop
    la a0,wideIrisVertices
@@address:
    j osVirtualToPhysical
    nop
.endarea
.close

; Use the unreachable body of the replaced save-size initializer, after its
; entry jump. The static RSP vertices remain aligned and live for all tasks.
.create "obj/wide-iris.bin", 0x8060B7F8
.area 0x8060B84C - 0x8060B7F8
wideIrisVertices:
    ; Native +/-128 extended by 1.5 to cover the rotated viewport diagonal.
    ; Enlarge S/T about 1024 by the same factor. Clamping extends the black
    ; border while preserving the original aperture, scale and rotation.
    .dh -192,-192,-10,0,-25088, 27136,0,0
    .dh  192,-192,-10,0, 27136, 27136,0,0
    .dh  192, 192,-10,0, 27136,-25088,0,0
    .dh -192, 192,-10,0,-25088,-25088,0,0
.endarea
.close
