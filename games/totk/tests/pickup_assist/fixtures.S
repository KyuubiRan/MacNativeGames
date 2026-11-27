.text
.p2align 2
.globl _pickup_fixture_category
_pickup_fixture_category:
 ldr x9,[x0]
 ldr w9,[x9]
 str w9,[x8]
 ret
.globl _pickup_fixture_call
_pickup_fixture_call:
 stp x21,x30,[sp,#-16]!
 mov x21,x2
 blr x3
 ldp x21,x30,[sp],#16
 ret
