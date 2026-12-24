#include <riscv.h>

# switch_to(struct context *from, struct context *to)
#   a0 = from（旧进程的 context 地址），a1 = to（新进程的 context 地址）
#
# struct context 的布局见 kern/process/proc.h：
#   ra, sp, s0, s1, s2, ..., s11   （共 14 个 uintptr_t）
# 只保存/恢复 callee-saved 寄存器；a0/a1 是调用参数，调用者已按约定处理。
    .text                          # 进入代码段
    .globl switch_to               # 导出符号，供 proc.c 调用
    .type switch_to, @function     # 声明 switch_to 是函数（便于调试/反汇编）
    .align 2                       # 4 字节对齐（RISC-V 指令对齐要求）
switch_to:
    # ---- 保存 from 的上下文 ----
    sd ra,   0*REGBYTES(a0)        # 保存返回地址 ra   到 context->ra   （偏移 0）
    sd sp,   1*REGBYTES(a0)        # 保存栈指针 sp     到 context->sp   （偏移 1）
    sd s0,   2*REGBYTES(a0)        # 保存 s0/fp        到 context->s0   （偏移 2）
    sd s1,   3*REGBYTES(a0)        # 保存 s1           到 context->s1   （偏移 3）
    sd s2,   4*REGBYTES(a0)        # 保存 s2           到 context->s2   （偏移 4）
    sd s3,   5*REGBYTES(a0)        # 保存 s3           到 context->s3   （偏移 5）
    sd s4,   6*REGBYTES(a0)        # 保存 s4           到 context->s4   （偏移 6）
    sd s5,   7*REGBYTES(a0)        # 保存 s5           到 context->s5   （偏移 7）
    sd s6,   8*REGBYTES(a0)        # 保存 s6           到 context->s6   （偏移 8）
    sd s7,   9*REGBYTES(a0)        # 保存 s7           到 context->s7   （偏移 9）
    sd s8,  10*REGBYTES(a0)        # 保存 s8           到 context->s8   （偏移 10）
    sd s9,  11*REGBYTES(a0)        # 保存 s9           到 context->s9   （偏移 11）
    sd s10, 12*REGBYTES(a0)        # 保存 s10          到 context->s10  （偏移 12）
    sd s11, 13*REGBYTES(a0)        # 保存 s11          到 context->s11  （偏移 13）

    # ---- 恢复 to 的上下文 ----
    ld ra,   0*REGBYTES(a1)        # 从 context->ra 恢复 ra（ret 将跳到该地址）
    ld sp,   1*REGBYTES(a1)        # 恢复新进程的栈指针 sp（此后再用栈都基于新进程内核栈）
    ld s0,   2*REGBYTES(a1)        # 恢复 s0/fp
    ld s1,   3*REGBYTES(a1)        # 恢复 s1
    ld s2,   4*REGBYTES(a1)        # 恢复 s2
    ld s3,   5*REGBYTES(a1)        # 恢复 s3
    ld s4,   6*REGBYTES(a1)        # 恢复 s4
    ld s5,   7*REGBYTES(a1)        # 恢复 s5
    ld s6,   8*REGBYTES(a1)        # 恢复 s6
    ld s7,   9*REGBYTES(a1)        # 恢复 s7
    ld s8,  10*REGBYTES(a1)        # 恢复 s8
    ld s9,  11*REGBYTES(a1)        # 恢复 s9
    ld s10, 12*REGBYTES(a1)        # 恢复 s10
    ld s11, 13*REGBYTES(a1)        # 恢复 s11

    ret                            # 跳转到恢复出来的 ra：旧进程继续 proc_run 后续代码，新进程进入 forkret
    .size switch_to, .-switch_to   # 记录函数大小（当前位置 - 函数起点）
