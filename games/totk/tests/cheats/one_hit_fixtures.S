.text
.p2align 2
/* Native C++ ScopedActor resolver writes its nontrivial16-byte result through x8.
   The runtime shim must supply it; this service boundary validates it in a C fixture. */
.globl _one_hit_resolver_boundary
_one_hit_resolver_boundary:
    mov x1,x8
    b _one_hit_resolve
/* Execute the installed infinite-health veneer and native health property's vcall.
   Keep a separate resume address because that original BLR overwrites LR. */
.globl _one_hit_health
_one_hit_health:
    sub sp,sp,#96
    stp x29,x30,[sp,#64]
    stp x19,x20,[sp,#80]
    mov x29,sp
    mov x9,x0
    mov x19,x1
    mov x0,x2
    adr x10,Lone_hit_health_resume
    str x10,[sp,#48]
    blr x9
Lone_hit_health_resume:
    ldp x19,x20,[sp,#80]
    ldp x29,x30,[sp,#64]
    add sp,sp,#96
    ret
