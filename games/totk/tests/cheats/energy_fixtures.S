.text
.p2align 2
// x0=isolated entry,x1=gauge state,x2=register snapshot,w3=incoming flag seed;
// s0=rate/change,s1=unused(previous is loaded by native prefix),s2=delta.
.globl _energy_call
_energy_call:
 stp x29,x30,[sp,#-64]!
 stp x19,x20,[sp,#16]
 str d8,[sp,#32]
 mov x9,x0
 mov x19,x1
 mov x20,x2
 fmov s8,s2
 mov x16,#0x1234
 mov x17,#0x5678
 cmp w3,#0
 blr x9
 mrs x9,nzcv
 stp x16,x17,[x20]
 stp x9,x19,[x20,#16]
 stp s1,s2,[x20,#32]
 ldr d8,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#64
 ret
