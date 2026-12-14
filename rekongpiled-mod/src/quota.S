.text
.set noreorder
.set noat
.globl tns_sixth_quota
.type tns_sixth_quota,@function
tns_sixth_quota:
    lui $1,0x8080
    addu $1,$1,$4
    lhu $1,-0x34b4($1)
    addu $3,$3,$1
    jr $31
    slt $1,$3,$9
.size tns_sixth_quota,.-tns_sixth_quota
