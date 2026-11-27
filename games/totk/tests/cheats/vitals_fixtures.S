.text
.p2align 2
// Isolated veneer caller: x0=entry,x1=value,x2=component/state,w3=flags,x4=register snapshot;
// s0=rate,s1=delta,s2=current. Only the installed veneer and synthetic RET execute.
.globl _vitals_call
_vitals_call:
 stp x29,x30,[sp,#-64]!
 stp x19,x20,[sp,#16]
 str d8,[sp,#32]
 mov x9,x0
 mov x0,x1
 mov x19,x2
 mov x20,x4
 fmov s8,s1
 mov x16,#0x1234
 mov x17,#0x5678
 cmp w3,#0
 blr x9
 mrs x9,nzcv
 stp x16,x17,[x20]
 stp x9,x8,[x20,#16]
 str x19,[x20,#32]
 ldr d8,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#64
 ret
