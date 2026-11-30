.text
.p2align 2
/* Bounded caller frame for a real patched native BL and its real TBZ/TBNZ consumer.
   Stop points load the explicit resume address after the guest BL has replaced LR. */
.globl _shrine_call
_shrine_call:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    mov x29,sp
    mov x9,x0
    mov x0,x1
    mov x1,x2
    mov w2,w3
    adr x10,Lshrine_resume
    str x10,[sp,#64]
    blr x9
Lshrine_resume:
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
/* Execute original quick-select capsule code2125b68..2125bd0, including the
   GameData read-success branch and its following per-category permission check. */
.globl _shrine_capsule_category
_shrine_capsule_category:
    sub sp,sp,#128
    stp x29,x30,[sp,#80]
    stp x25,x26,[sp,#96]
    str x28,[sp,#112]
    add x29,sp,#32
    mov x9,x0
    mov x26,x1
    mov x25,x2
    strb wzr,[sp,#24]
    adr x10,Lshrine_capsule_resume
    str x10,[sp,#64]
    blr x9
Lshrine_capsule_resume:
    ldr x28,[sp,#112]
    ldp x25,x26,[sp,#96]
    ldp x29,x30,[sp,#80]
    add sp,sp,#128
    ret
/* Actual Pouch capsule context-menu AND: scene permission AND native action permission.
   Stop just after the original UI enable call, keeping all argument preparation native. */
.globl _shrine_capsule_menu
_shrine_capsule_menu:
    sub sp,sp,#160
    stp x29,x30,[sp,#96]
    stp x19,x20,[sp,#112]
    stp x22,x23,[sp,#128]
    add x29,sp,#64
    mov x9,x0
    mov x20,x1
    mov w22,#0
    adr x10,Lshrine_capsule_menu_resume
    str x10,[sp,#64]
    blr x9
Lshrine_capsule_menu_resume:
    ldp x22,x23,[sp,#128]
    ldp x19,x20,[sp,#112]
    ldp x29,x30,[sp,#96]
    add sp,sp,#160
    ret
