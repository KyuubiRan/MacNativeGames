.text
.p2align 2
.globl _homing_resolve_fixture
_homing_resolve_fixture:
    mov x1,x8
    b _homing_resolve_mock

/* Enter the native preparation function at its affiliation gate. The search and no-search
   exits return through x28 after native calls have replaced LR. */
.globl _homing_acquire_fixture
_homing_acquire_fixture:
    sub sp,sp,#0x100
    stp x29,x30,[sp,#0xb0]
    stp x20,x19,[sp,#0xc0]
    stp x22,x21,[sp,#0xd0]
    stp x28,x27,[sp,#0xe0]
    add x29,sp,#0xa0
    mov x16,x0
    mov x21,x1
    mov x19,x2
    mov x20,x3
    mov x22,x4
    mov x0,x5
    adr x28,1f
    br x16
1:
    ldp x28,x27,[sp,#0xe0]
    ldp x22,x21,[sp,#0xd0]
    ldp x20,x19,[sp,#0xc0]
    ldp x29,x30,[sp,#0xb0]
    add sp,sp,#0x100
    ret

/* Run the real initialization flag branch and target-copy block with its native live registers. */
.globl _homing_init_fixture
_homing_init_fixture:
    sub sp,sp,#0x100
    stp x29,x30,[sp,#0xc0]
    stp x20,x19,[sp,#0xd0]
    stp x22,x21,[sp,#0xe0]
    stp x28,x27,[sp,#0xf0]
    add x29,sp,#0x40
    mov x16,x0
    mov x19,x1
    add x20,x1,#0x70
    mov x21,x2
    adr x28,1f
    blr x16
1:
    ldp x28,x27,[sp,#0xf0]
    ldp x20,x19,[sp,#0xd0]
    ldp x22,x21,[sp,#0xe0]
    ldp x29,x30,[sp,#0xc0]
    add sp,sp,#0x100
    ret

/* ABI probe around the actual patched entry; record callee-saved registers and stack balance. */
.globl _homing_call_fixture
_homing_call_fixture:
    stp x29,x30,[sp,#-0x60]!
    stp x20,x19,[sp,#0x10]
    stp x22,x21,[sp,#0x20]
    stp d9,d8,[sp,#0x30]
    stp x2,xzr,[sp,#0x40]
    mov x29,sp
    mov x16,x0
    mov x0,x1
    mov x19,#0x1919
    mov x20,#0x2020
    mov x21,#0x2121
    mov x22,#0x2222
    fmov d8,#1.0
    fmov d9,#2.0
    blr x16
    ldr x8,[sp,#0x40]
    stp x19,x20,[x8]
    stp x21,x22,[x8,#0x10]
    stp d8,d9,[x8,#0x20]
    mov x9,sp
    sub x9,x9,x29
    str x9,[x8,#0x30]
    ldp d9,d8,[sp,#0x30]
    ldp x22,x21,[sp,#0x20]
    ldp x20,x19,[sp,#0x10]
    ldp x29,x30,[sp],#0x60
    ret
