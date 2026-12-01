.text
.p2align 2
// x0=entry,x1=camera/options,x2=frame,x3=snapshot,w4=result register,w5=NZCV seed;s0=raw turn delta.
.globl _camera_sensitivity_call
_camera_sensitivity_call:
 sub sp,sp,#176
 stp x29,x30,[sp,#16]
 stp x19,x20,[sp,#32]
 stp q8,q9,[sp,#64]
 str q10,[sp,#96]
 str x3,[sp,#112]
 str w4,[sp,#120]
 mov x10,sp
 str x10,[sp,#128]
 str s0,[sp]
 str s0,[sp,#12]
 fmov s8,s0
 fmov s9,s0
 fmov s10,s0
 mov x9,x0
 mov x0,x1
 mov x19,x1
 mov x20,x2
 mov x8,x2
 mov x16,#0x1234
 mov x17,#0x5678
 movi v31.16b,#0xa5
 cmp w5,#0
 blr x9
 mrs x10,nzcv
 ldr x9,[sp,#112]
 stp x16,x17,[x9]
 str x10,[x9,#16]
 mov x10,sp
 ldr x11,[sp,#128]
 sub x10,x10,x11
 str x10,[x9,#24]
 str q31,[x9,#32]
 stp s8,s9,[x9,#48]
 str s10,[x9,#56]
 ldr w10,[sp,#120]
 cbz w10,1f
 fmov s0,s8
1:
 ldr q10,[sp,#96]
 ldp q8,q9,[sp,#64]
 ldp x19,x20,[sp,#32]
 ldp x29,x30,[sp,#16]
 add sp,sp,#176
 ret
