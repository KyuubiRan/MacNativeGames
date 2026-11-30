.text
.p2align 2
/* Isolated installed TBZ/TBNZ site. Stop points restore the explicit resume address
   so the fixture can verify NZCV and scratch-register preservation. */
.globl _gloom_branch
_gloom_branch:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x19,x20,[sp,#96]
    mov x29,sp
    mov x9,x0
    mov x19,x1
    mov w8,w2
    mov w10,w2
    mov x20,x4
    mov x16,#0x1234
    mov x17,#0x5678
    adr x11,Lgloom_branch_resume
    str x11,[sp,#64]
    cmp w3,#0
    blr x9
Lgloom_branch_resume:
    mrs x9,nzcv
    stp x16,x17,[x20]
    str x9,[x20,#16]
    ldp x19,x20,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
/* Original440380 ordinary HP calculation, including hard-Gloom conversion/zeroing,
   yellow-heart absorption, native max/broken clamp and exclusive atomic HP write. */
.globl _gloom_health
_gloom_health:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x19,x20,[sp,#96]
    stp x23,x25,[sp,#112]
    mov x29,sp
    mov x9,x0
    mov x19,x1
    mov x25,x2
    ldr x12,[x19,#0x1830]
    adr x10,Lgloom_health_resume
    str x10,[sp,#64]
    blr x9
Lgloom_health_resume:
    ldp x23,x25,[sp,#112]
    ldp x19,x20,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
/* Native hard/full admission441480, or terrain/recovery44057c. Execute the real
   conversion, broken-heart and maximum-heart routines. Only game service boundaries
   are bounded by the C fixture. Original native locals use fp-8; keep that slot free. */
.globl _gloom_corruption
_gloom_corruption:
    sub sp,sp,#256
    stp x29,x30,[sp,#144]
    stp x19,x20,[sp,#160]
    stp x21,x22,[sp,#176]
    stp x23,x24,[sp,#192]
    stp x25,x26,[sp,#208]
    str d8,[sp,#224]
    add x29,sp,#128
    mov x9,x0
    mov x19,x1
    mov x25,x2
    mov x23,x3
    mov x20,#0
    adr x10,Lgloom_corruption_resume
    str x10,[sp,#64]
    blr x9
Lgloom_corruption_resume:
    ldr d8,[sp,#224]
    ldp x25,x26,[sp,#208]
    ldp x23,x24,[sp,#192]
    ldp x21,x22,[sp,#176]
    ldp x19,x20,[sp,#160]
    ldp x29,x30,[sp,#144]
    add sp,sp,#256
    ret
/* The real installed infinite-health veneer and its displaced property vcall. */
.globl _gloom_refill
_gloom_refill:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x19,x20,[sp,#96]
    mov x29,sp
    mov x9,x0
    mov x19,x1
    mov x0,x2
    adr x10,Lgloom_refill_resume
    str x10,[sp,#64]
    blr x9
Lgloom_refill_resume:
    ldp x19,x20,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
