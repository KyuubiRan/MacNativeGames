.text
.p2align 2
/* Execute an installed world-call or inventory-credit BL, with a bounded synthetic native caller stack.
   The stopped native snippet loads the explicit resume address from sp+0x40 after its BL overwrites LR. */
.globl _pickup_multiplier_call
_pickup_multiplier_call:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x19,x20,[sp,#96]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov x1,x2
    mov x2,x3
    mov x3,x4
    mov x19,x0
    mov w20,w1
    adr x10,Lpickup_multiplier_call_resume
    str x10,[sp,#64]
    blr x9
Lpickup_multiplier_call_resume:
    ldp x19,x20,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
/* Execute the original capacity arithmetic, including its native CMP and B.GE; full function services are mocked. */
.globl _pickup_multiplier_cap
_pickup_multiplier_cap:
    sub sp,sp,#80
    stp x29,x30,[sp,#32]
    str x21,[sp,#48]
    mov x29,sp
    mov x9,x0
    mov w21,w2
    str w1,[sp,#20]
    mov w8,#1
    str w8,[sp,#16]
    str w3,[sp,#8]
    blr x9
    ldr x21,[sp,#48]
    ldp x29,x30,[sp,#32]
    add sp,sp,#80
    ret
/* fn,manager,name,count,native stack slots -> the installed world BundleActor call with its real stack prefix. */
.globl _pickup_multiplier_bundle_call
_pickup_multiplier_bundle_call:
    sub sp,sp,#112
    stp x29,x30,[sp,#80]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov x1,x2
    mov w10,w3
    mov x11,x4
    ldp x12,x13,[x11]
    stp x12,x13,[sp]
    ldp x12,x13,[x11,#16]
    stp x12,x13,[sp,#16]
    ldp x12,x13,[x11,#32]
    stp x12,x13,[sp,#32]
    ldp x12,x13,[x11,#48]
    stp x12,x13,[sp,#48]
    mov x2,#0x3456
    mov x3,#8
    mov w4,w10
    mov w5,#1
    mov x6,#0
    mov w7,#0
    adr x10,Lpickup_multiplier_bundle_resume
    str x10,[sp,#64]
    blr x9
Lpickup_multiplier_bundle_resume:
    ldp x29,x30,[sp,#80]
    add sp,sp,#112
    ret

/* Installed world capacity BL, five original native arguments, and unchanged native result branch. */
.globl _pickup_full_query
_pickup_full_query:
    sub sp,sp,#96
    stp x29,x30,[sp,#80]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov x1,x2
    mov w2,w3
    mov x3,x4
    mov w4,w5
    adr x10,Lpickup_full_resume
    str x10,[sp,#64]
    blr x9
Lpickup_full_resume:
    ldp x29,x30,[sp,#80]
    add sp,sp,#96
    ret
