.text
.p2align 2
/* fn,row,initial total,flag seed,state -> native accumulated UI cost. */
.globl _autobuild_ui
_autobuild_ui:
    stp x29,x30,[sp,#-64]!
    stp x19,x20,[sp,#16]
    str x21,[sp,#32]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov w21,w2
    mov x19,x4
    mov x16,#0x1234
    mov x17,#0x5678
    cmp w3,#0
    blr x9
    mrs x9,nzcv
    stp x16,x17,[x19]
    str x9,[x19,#16]
    stp w8,w21,[x19,#24]
    mov w0,w21
    ldr x21,[sp,#32]
    ldp x19,x20,[sp,#16]
    ldp x29,x30,[sp],#64
    ret
/* fn,row,budget,state -> native affordability decision; state captures remaining W20 and SUBS flags. */
.globl _autobuild_budget
_autobuild_budget:
    stp x29,x30,[sp,#-64]!
    stp x19,x20,[sp,#16]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov w20,w2
    mov x19,x3
    mov x16,#0x1234
    mov x17,#0x5678
    cmp w2,#0
    blr x9
    mrs x9,nzcv
    stp x16,x17,[x19]
    str x9,[x19,#16]
    stp w8,w20,[x19,#24]
    ldp x19,x20,[sp,#16]
    ldp x29,x30,[sp],#64
    ret
/* fn,row,name,manager -> original debit argument preparation and installed call; no inventory service runs.
   The stopped snippet reloads the explicit resume address because its BL overwrites LR. */
.globl _autobuild_debit
_autobuild_debit:
    sub sp,sp,#64
    stp x29,x30,[sp,#32]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov x1,x2
    str x3,[sp,#16]
    add x8,sp,#16
    adr x10,Lautobuild_debit_resume
    str x10,[sp,#8]
    blr x9
Lautobuild_debit_resume:
    ldp x29,x30,[sp,#32]
    add sp,sp,#64
    ret
