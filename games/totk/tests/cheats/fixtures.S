.text
.p2align 2
.globl _world_call_float
_world_call_float:
 stp x29,x30,[sp,#-80]!
 stp x19,x20,[sp,#16]
 stp x21,x22,[sp,#32]
 str d8,[sp,#48]
 mov x19,x3
 mov x21,x0
 mov x16,#0x1234
 mov x17,#0x5678
 fmov s8,#2.0
 cmp w1,#0
 blr x2
 mrs x8,nzcv
 stp x16,x17,[x19]
 str x8,[x19,#16]
 ldr d8,[sp,#48]
 ldp x21,x22,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#80
 ret
.globl _world_call_int
_world_call_int:
 stp x29,x30,[sp,#-48]!
 stp x19,x20,[sp,#16]
 mov x19,x3
 mov x16,#0x1234
 mov x17,#0x5678
 cmp w1,#0
 blr x2
 mrs x8,nzcv
 stp x16,x17,[x19]
 str x8,[x19,#16]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#48
 ret
// Template whose epilogue is the original three-word stealth window.
.globl _world_epilogue_start
_world_epilogue_start:
 str d8,[sp,#-48]!
 stp x29,x30,[sp,#16]
 stp x20,x19,[sp,#32]
 add x29,sp,#16
 mov x19,x0
 fmov s8,#2.0
 fmov s0,#3.0
 fmov s1,#1.0
 cmp w1,#0
.globl _world_epilogue_cut
_world_epilogue_cut:
 ldp x20,x19,[sp,#32]
 ldp x29,x30,[sp,#16]
 fcsel s0,s1,s0,eq
 fmul s0,s8,s0
 ldr d8,[sp],#48
 ret
.globl _world_epilogue_end
_world_epilogue_end:
