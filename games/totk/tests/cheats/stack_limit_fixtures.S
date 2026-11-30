.text
.p2align 2
/* Original capacity block has sp8=high-ceiling kind, sp10=quantity flag andsp14=stock.
   Its native success/count-full paths store the real reason throughx19 before stopping. */
.globl _stack_limit_capacity
_stack_limit_capacity:
    sub sp,sp,#192
    stp x29,x30,[sp,#112]
    stp x19,x20,[sp,#128]
    stp x21,x22,[sp,#144]
    mov x29,sp
    mov x9,x0
    mov x20,x5
    add x19,x20,#32
    mov w21,w2
    str w1,[sp,#20]
    str w3,[sp,#16]
    str w4,[sp,#8]
    mov x16,#0x1234
    mov x17,#0x5678
    adr x10,Lstack_limit_capacity_resume
    str x10,[sp,#64]
    blr x9
Lstack_limit_capacity_resume:
    mrs x10,nzcv
    stp x16,x17,[x20]
    stp x10,x9,[x20,#16]
    ldp x21,x22,[sp,#144]
    ldp x19,x20,[sp,#128]
    ldp x29,x30,[sp,#112]
    add sp,sp,#192
    ret
/* Actual generic Add new/existing count preparation through the installed native setter BL.
   fn,data,StructHandle,requested,old,nativeCap. Its original frame locations are retained. */
.globl _stack_limit_write
_stack_limit_write:
    sub sp,sp,#1024
    stp x29,x30,[sp,#400]
    stp x19,x20,[sp,#416]
    stp x21,x22,[sp,#432]
    stp x23,x24,[sp,#448]
    mov x29,sp
    mov x9,x0
    mov x24,x1
    mov w19,#0x4481
    movk w19,#0x2234,lsl#16
    mov w20,w5
    mov w8,w5
    mov w0,#1
    add x12,sp,#536
    ldp x10,x11,[x2]
    stp x10,x11,[x12]
    str w3,[sp,#156]
    str w4,[sp,#264]
    adr x10,Lstack_limit_write_resume
    str x10,[sp,#736]
    blr x9
Lstack_limit_write_resume:
    ldp x23,x24,[sp,#448]
    ldp x21,x22,[sp,#432]
    ldp x19,x20,[sp,#416]
    ldp x29,x30,[sp,#400]
    add sp,sp,#1024
    ret
/* Both real bundle multiplication sites: generic Add producesw4; capacity producesw2.
   Capture original flags and scratch registers after the installed saturation veneer. */
.globl _stack_limit_multiply
_stack_limit_multiply:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x19,x20,[sp,#96]
    stp x21,x27,[sp,#112]
    mov x29,sp
    mov x9,x0
    mov w8,w1
    mov w21,w2
    mov w27,w2
    mov x20,x4
    mov x16,#0x1234
    mov x17,#0x5678
    adr x10,Lstack_limit_multiply_resume
    str x10,[sp,#64]
    cmp w3,#0
    blr x9
Lstack_limit_multiply_resume:
    mrs x9,nzcv
    stp x16,x17,[x20]
    str x9,[x20,#16]
    ldp x21,x27,[sp,#112]
    ldp x19,x20,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
