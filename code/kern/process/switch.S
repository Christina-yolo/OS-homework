#LAB4 function3 2510725: switch_to
#include <riscv.h>

# switch_to(struct context *from, struct context *to)
#   a0 = from, a1 = to
#
# struct context 的布局见 kern/process/proc.h：
#   ra, sp, s0, s1, s2, ..., s11   （共 14 个 uintptr_t）
# 只保存/恢复 callee-saved 寄存器；a0/a1 是调用参数，调用者已按约定处理。
    .text
    .globl switch_to
    .type switch_to, @function
    .align 2
switch_to:
    # ---- 保存 from 的上下文 ----
    sd ra,   0*REGBYTES(a0)
    sd sp,   1*REGBYTES(a0)
    sd s0,   2*REGBYTES(a0)
    sd s1,   3*REGBYTES(a0)
    sd s2,   4*REGBYTES(a0)
    sd s3,   5*REGBYTES(a0)
    sd s4,   6*REGBYTES(a0)
    sd s5,   7*REGBYTES(a0)
    sd s6,   8*REGBYTES(a0)
    sd s7,   9*REGBYTES(a0)
    sd s8,  10*REGBYTES(a0)
    sd s9,  11*REGBYTES(a0)
    sd s10, 12*REGBYTES(a0)
    sd s11, 13*REGBYTES(a0)

    # ---- 恢复 to 的上下文 ----
    ld ra,   0*REGBYTES(a1)
    ld sp,   1*REGBYTES(a1)
    ld s0,   2*REGBYTES(a1)
    ld s1,   3*REGBYTES(a1)
    ld s2,   4*REGBYTES(a1)
    ld s3,   5*REGBYTES(a1)
    ld s4,   6*REGBYTES(a1)
    ld s5,   7*REGBYTES(a1)
    ld s6,   8*REGBYTES(a1)
    ld s7,   9*REGBYTES(a1)
    ld s8,  10*REGBYTES(a1)
    ld s9,  11*REGBYTES(a1)
    ld s10, 12*REGBYTES(a1)
    ld s11, 13*REGBYTES(a1)

    ret
    .size switch_to, .-switch_to
