.text
.p2align 2
.globl _ultrahand_call
_ultrahand_call:
 stp x29,x30,[sp,#-64]!
 stp x19,x20,[sp,#16]
 str x21,[sp,#32]
 mov x9,x0
 mov x8,x1
 mov x20,x3
 mov x21,x4
 mov x16,#0x1234
 mov x17,#0x5678
 cmp w2,#0
 blr x9
 mrs x9,nzcv
 stp x16,x17,[x20]
 stp x9,x21,[x20,#16]
 ldr x21,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#64
 ret
