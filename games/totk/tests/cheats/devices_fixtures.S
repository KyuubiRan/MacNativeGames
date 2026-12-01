.text
.p2align 2
/* fn,damage,state,registers,condition,delta,speed,rate -> native damage result.
   The original snippet reads its two time inputs from sp+8/+12, so leave these offsets untouched. */
.globl _devices_call
_devices_call:
    sub sp,sp,#112
    stp x29,x30,[sp,#16]
    stp x19,x20,[sp,#32]
    stp x21,x25,[sp,#48]
    add x29,sp,#16
    mov x19,x1
    mov x21,x2
    mov x20,x3
    mov w25,w4
    stp s0,s1,[sp,#8]
    fmov s0,s2
    mov x16,#0x1234
    mov x17,#0x5678
    cmp w4,#0
    blr x0
    stp x16,x17,[x20]
    mrs x8,nzcv
    str x8,[x20,#16]
    str x19,[x20,#24]
    str x21,[x20,#32]
    ldr w0,[x19]
    ldp x21,x25,[sp,#48]
    ldp x19,x20,[sp,#32]
    ldp x29,x30,[sp,#16]
    add sp,sp,#112
    ret
/* fn,state,registers,catchup -> accumulator after native deferred-use arithmetic. */
.globl _devices_deferred
_devices_deferred:
    stp x29,x30,[sp,#-48]!
    stp x20,x21,[sp,#16]
    mov x29,sp
    mov x8,x0
    mov x21,x1
    mov x20,x2
    mov w0,w3
    mov x16,#0x1234
    mov x17,#0x5678
    cmp w3,#0
    blr x8
    stp x16,x17,[x20]
    mrs x8,nzcv
    str x8,[x20,#16]
    ldr s0,[x21,#20]
    ldp x20,x21,[sp,#16]
    ldp x29,x30,[sp],#48
    ret
/* Run the native hit/punch integer addition, with the native hash lookup's result supplied as W13. */
.globl _devices_hit
_devices_hit:
    stp x29,x30,[sp,#-64]!
    str x19,[sp,#16]
    mov x29,sp
    mov x19,x1
    mov w13,w2
    blr x0
    ldr w0,[x19]
    ldr x19,[sp,#16]
    ldp x29,x30,[sp],#64
    ret

/* Enter the native spring death call with the original motion and attachment registers.
   The fixture replaces the subsequent instruction with BR X20 to return here. */
.globl _devices_spring_end
_devices_spring_end:
    stp x29,x30,[sp,#-48]!
    stp x19,x20,[sp,#16]
    str x21,[sp,#32]
    mov x8,x0
    mov x0,x1
    mov x19,x2
    mov x21,x3
    mov w1,#0x10
    mov x2,xzr
    adr x20,1f
    br x8
1:  ldr x21,[sp,#32]
    ldp x19,x20,[sp,#16]
    ldp x29,x30,[sp],#48
    ret

/* The rocket call sites receive distinct motion and player registers. */
.globl _devices_rocket_call
_devices_rocket_call:
    stp x29,x30,[sp,#-64]!
    stp x19,x20,[sp,#16]
    stp x21,x22,[sp,#32]
    str x23,[sp,#48]
    mov x8,x0
    mov x0,x1
    mov x1,x2
    mov w2,w3
    mov x19,x4
    mov x20,x5
    mov x21,x4
    adr x23,1f
    br x8
1:  ldr x23,[sp,#48]
    ldp x21,x22,[sp,#32]
    ldp x19,x20,[sp,#16]
    ldp x29,x30,[sp],#64
    ret
