.text
.p2align 2
/* fn,manager -> execute the real inlined held-list debit loop. The native snippet owns sp+0x1b8.
   Its calls overwrite LR, so the fixture's stop instruction reloads this explicit resume address. */
.globl _drop_inline
_drop_inline:
    sub sp,sp,#0x1d0
    stp x29,x30,[sp,#16]
    stp x19,x20,[sp,#32]
    stp x21,x22,[sp,#48]
    mov x29,sp
    str x1,[sp,#0x1b8]
    adr x8,Ldrop_resume
    str x8,[sp,#8]
    blr x0
Ldrop_resume:
    ldp x21,x22,[sp,#48]
    ldp x19,x20,[sp,#32]
    ldp x29,x30,[sp,#16]
    add sp,sp,#0x1d0
    mov w0,#1
    ret
/* fn,manager,node -> execute the second original inline debit site for one node. */
.globl _drop_inline_single
_drop_inline_single:
    sub sp,sp,#0x1d0
    stp x29,x30,[sp,#16]
    stp x19,x20,[sp,#32]
    stp x21,x22,[sp,#48]
    str x23,[sp,#64]
    mov x29,sp
    mov x22,x2
    add x23,x2,#0x50
    str x1,[sp,#0x1b8]
    adr x8,Ldrop_single_resume
    str x8,[sp,#8]
    blr x0
Ldrop_single_resume:
    ldr x23,[sp,#64]
    ldp x21,x22,[sp,#48]
    ldp x19,x20,[sp,#32]
    ldp x29,x30,[sp,#16]
    add sp,sp,#0x1d0
    mov w0,#1
    ret
