.text
.set noreorder
.set noat
.globl boulder_bunch_owner
.type boulder_bunch_owner,@function
# At the Adventure actor scan's owner check, t7 is the matched actor type,
# s2 is the actor, and v0 already contains the native definition's owner.
# t2 is scratch here and gets reloaded by the caller before conversion.
boulder_bunch_owner:
    addiu $10,$0,110
    bne $15,$10,1f
    nop
    addiu $10,$0,6
    bne $2,$10,2f
    nop
    lbu $10,0x154($18)
    addiu $10,$10,-100
    bne $10,$0,1f
    nop
    addu $2,$0,$0
1:  jr $31
    nop
2:  jr $31
    addiu $2,$0,-1
.size boulder_bunch_owner,.-boulder_bunch_owner
