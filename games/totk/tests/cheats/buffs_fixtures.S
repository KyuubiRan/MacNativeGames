.text
.p2align 2
/* native timer tail, timer {current,previous,rate}, clock scale.
   Match the native routine's saved-register layout, then execute its original arithmetic/epilogue. */
.globl _buff_step
_buff_step:
    stp x29,x30,[sp,#-48]!
    str x21,[sp,#16]
    stp x20,x19,[sp,#32]
    mov x29,sp
    mov x19,x1
    mov x20,x2
    br x0
