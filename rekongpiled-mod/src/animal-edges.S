// Same three small branches as the released ROM, relocated into the mod.
.text
.set noreorder
.set noat
.globl crate_owner
.type crate_owner,@function
crate_owner:
    bne $3,$1,2f
    nop
    lui $1,%hi(current_map)
    lw $1,%lo(current_map)($1)
    xori $1,$1,34
    bne $1,$0,1f
    nop
    bne $2,$10,2f
    nop
1:  addiu $5,$0,1
2:  jr $31
    nop
.size crate_owner,.-crate_owner
.globl animal_zone
.type animal_zone,@function
animal_zone:
    lui $1,%hi(current_map)
    lw $1,%lo(current_map)($1)
    xori $1,$1,34
    bne $1,$0,1f
    nop
    move $25,$0
1:  jr $31
    nop
.size animal_zone,.-animal_zone
.globl animal_depth
.type animal_depth,@function
animal_depth:
    addiu $sp,$sp,-24
    sw $31,20($sp)
    jal crate_swim_depth
    lw $5,0($16)
    lw $31,20($sp)
    addiu $sp,$sp,24
    swc1 $f0,44($sp)
    lw $14,0($16)
    jr $31
    addiu $1,$0,0x4e
.size animal_depth,.-animal_depth
