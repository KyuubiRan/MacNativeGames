.text
.p2align 2
// Replay collect's actual frame and x20=Effect/x19=output convention, then branch to its patched epilogue.
.globl _movement_fixture_start, _movement_fixture_cut, _movement_fixture_end
_movement_fixture_start:
 stp x29,x30,[sp,#-64]!
 stp x28,x23,[sp,#16]
 mov x29,sp
 stp x22,x21,[sp,#32]
 stp x20,x19,[sp,#48]
 sub sp,sp,#0x290
 mov x20,x0
 mov x19,x1
_movement_fixture_cut:
 nop
_movement_fixture_end:

// x0=entry,x1=Effect,x2=output,x3=snapshot,w4=flag seed.
.globl _movement_call
_movement_call:
 stp x29,x30,[sp,#-160]!
 stp x19,x20,[sp,#16]
 stp x21,x22,[sp,#32]
 stp x23,x24,[sp,#48]
 stp x25,x26,[sp,#64]
 stp x27,x28,[sp,#80]
 stp d8,d9,[sp,#96]
 str x3,[sp,#112]
 mov x9,x0
 mov x0,x1
 mov x1,x2
 mov x19,#0x1919
 mov x20,#0x2020
 mov x21,#0x2121
 mov x22,#0x2222
 mov x23,#0x2323
 mov x24,#0x2424
 mov x25,#0x2525
 mov x26,#0x2626
 mov x27,#0x2727
 mov x28,#0x2828
 mov x16,#0x1234
 mov x17,#0x5678
 mov x10,sp
 str x10,[sp,#120]
 fmov d8,#1.0
 fmov d9,#2.0
 cmp w4,#0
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
 ldp x29,x30,[sp],#160
 ret

// x0=original UI bool-load site,x1=UI parameter,x2=register snapshot,w3=flag seed.
.globl _movement_ui_call
_movement_ui_call:
 stp x29,x30,[sp,#-32]!
 stp x19,x20,[sp,#16]
 mov x11,x0
 mov x9,x1
 mov x19,x2
 mov x16,#0x1234
 mov x17,#0x5678
 cmp w3,#0
 blr x11
 mrs x10,nzcv
 stp x16,x17,[x19]
 stp x10,x9,[x19,#16]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#32
 ret

// Original VisualizeLife47 consumer's x19=Condition state,x20=context(view-8) convention.
.globl _movement_info_consume
_movement_info_consume:
 stp x29,x30,[sp,#-32]!
 stp x19,x20,[sp,#16]
 mov x11,x0
 mov x19,x2
 sub x20,x1,#8
 blr x11
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#32
 ret
