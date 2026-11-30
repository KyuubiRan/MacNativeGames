.text
.p2align 2
// x0=isolated original call/branch window,x1=damage component,x2=attributes,x3=snapshot.
.globl _critical_call
_critical_call:
 stp x29,x30,[sp,#-144]!
 stp x19,x20,[sp,#16]
 stp x21,x22,[sp,#32]
 stp x23,x24,[sp,#48]
 stp x25,x26,[sp,#64]
 stp x27,x28,[sp,#80]
 stp d8,d9,[sp,#96]
 str x3,[sp,#112]
 mov x9,x0
 mov x21,x1
 mov x22,x2
 mov x19,#0x1919
 mov x20,#0x2020
 mov x23,#0x2323
 mov x24,#0x2424
 mov x25,#0x2525
 mov x26,#0x2626
 mov x27,#0x2727
 mov x28,#0x2828
 mov x16,#0x1234
 mov x17,#0x5678
 fmov d8,#1.0
 fmov d9,#2.0
 mov x10,sp
 str x10,[sp,#120]
 blr x9
 mrs x10,nzcv
 ldr x9,[sp,#112]
 stp x16,x17,[x9]
 str x10,[x9,#16]
 stp x19,x20,[x9,#24]
 stp x21,x22,[x9,#40]
 stp x23,x24,[x9,#56]
 stp x25,x26,[x9,#72]
 stp x27,x28,[x9,#88]
 mov x10,sp
 ldr x11,[sp,#120]
 stp x10,x11,[x9,#104]
 stp d8,d9,[x9,#120]
 ldp d8,d9,[sp,#96]
 ldp x27,x28,[sp,#80]
 ldp x25,x26,[sp,#64]
 ldp x23,x24,[sp,#48]
 ldp x21,x22,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#144
 ret

.globl _critical_wear_call
_critical_wear_call:
 stp x29,x30,[sp,#-16]!
 mov x11,x0
 mov w8,w1
 mov w9,w2
 mov w10,w3
 blr x11
 ldp x29,x30,[sp],#16
 ret
