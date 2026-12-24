#include <riscv.h>

    .altmacro
    .align 2
    .macro SAVE_ALL
    LOCAL _restore_kernel_sp
    LOCAL _save_context

    # If coming from userspace, preserve the user stack pointer and load
    # the kernel stack pointer. If we came from the kernel, sscratch
    # will contain 0, and we should continue on the current stack.
    csrrw sp, sscratch, sp
    bnez sp, _save_context

_restore_kernel_sp:
    csrr sp, sscratch
_save_context:
    addi sp, sp, -36 * REGBYTES
    # save x registers
    STORE x0, 0*REGBYTES(sp)
    STORE x1, 1*REGBYTES(sp)
    STORE x3, 3*REGBYTES(sp)
    STORE x4, 4*REGBYTES(sp)
    STORE x5, 5*REGBYTES(sp)
    STORE x6, 6*REGBYTES(sp)
    STORE x7, 7*REGBYTES(sp)
    STORE x8, 8*REGBYTES(sp)
    STORE x9, 9*REGBYTES(sp)
    STORE x10, 10*REGBYTES(sp)
    STORE x11, 11*REGBYTES(sp)
    STORE x12, 12*REGBYTES(sp)
    STORE x13, 13*REGBYTES(sp)
    STORE x14, 14*REGBYTES(sp)
    STORE x15, 15*REGBYTES(sp)
    STORE x16, 16*REGBYTES(sp)
    STORE x17, 17*REGBYTES(sp)
    STORE x18, 18*REGBYTES(sp)
    STORE x19, 19*REGBYTES(sp)
    STORE x20, 20*REGBYTES(sp)
    STORE x21, 21*REGBYTES(sp)
    STORE x22, 22*REGBYTES(sp)
    STORE x23, 23*REGBYTES(sp)
    STORE x24, 24*REGBYTES(sp)
    STORE x25, 25*REGBYTES(sp)
    STORE x26, 26*REGBYTES(sp)
    STORE x27, 27*REGBYTES(sp)
    STORE x28, 28*REGBYTES(sp)
    STORE x29, 29*REGBYTES(sp)
    STORE x30, 30*REGBYTES(sp)
    STORE x31, 31*REGBYTES(sp)

    # get sr, epc, tval, cause
    # Set sscratch register to 0, so that if a recursive exception
    # occurs, the exception vector knows it came from the kernel
    csrrw s0, sscratch, x0
    csrr s1, sstatus
    csrr s2, sepc
    csrr s3, 0x143
    csrr s4, scause

    STORE s0, 2*REGBYTES(sp)
    STORE s1, 32*REGBYTES(sp)
    STORE s2, 33*REGBYTES(sp)
    STORE s3, 34*REGBYTES(sp)
    STORE s4, 35*REGBYTES(sp)
    .endm

    .macro RESTORE_ALL


    LOCAL _restore_context

    # U-mode traps must swap onto this process's kernel stack. S-mode
    # traps keep using the interrupted kernel stack (sscratch == 0).
    LOAD s0, 32*REGBYTES(sp)
    andi s0, s0, SSTATUS_SPP
    csrw sscratch, zero
    bnez s0, _restore_context
    addi s0, sp, 36*REGBYTES
    csrw sscratch, s0
_restore_context:

    #lab3 2514207
    # restore sstatus, sepc, stval (CSR 0x143), scause
    LOAD s0, 32*REGBYTES(sp)            # 取出 trapframe.status
    csrw sstatus, s0                    # 恢复 sstatus（含 SPP/SPIE 等，决定 sret 去向与中断状态）
    LOAD s0, 33*REGBYTES(sp)            # 取出 trapframe.epc
    csrw sepc, s0                       # 恢复 sepc：sret 将跳到该地址
    LOAD s0, 34*REGBYTES(sp)            # 取出 trapframe.badvaddr
    csrw 0x143, s0                      # 恢复 stval
    LOAD s0, 35*REGBYTES(sp)            # 取出 trapframe.cause
    csrw scause, s0                     # 恢复 scause

    # restore x registers (x2/sp is restored last)
    LOAD x1, 1*REGBYTES(sp)             # 恢复 ra(x1)
    LOAD x3, 3*REGBYTES(sp)             # 恢复 gp(x3)
    LOAD x4, 4*REGBYTES(sp)             # 恢复 tp(x4)
    LOAD x5, 5*REGBYTES(sp)             # 恢复 t0(x5)
    LOAD x6, 6*REGBYTES(sp)             # 恢复 t1(x6)
    LOAD x7, 7*REGBYTES(sp)             # 恢复 t2(x7)
    LOAD x8, 8*REGBYTES(sp)             # 恢复 s0/fp(x8)
    LOAD x9, 9*REGBYTES(sp)             # 恢复 s1(x9)
    LOAD x10, 10*REGBYTES(sp)           # 恢复 a0(x10)
    LOAD x11, 11*REGBYTES(sp)           # 恢复 a1(x11)
    LOAD x12, 12*REGBYTES(sp)           # 恢复 a2(x12)
    LOAD x13, 13*REGBYTES(sp)           # 恢复 a3(x13)
    LOAD x14, 14*REGBYTES(sp)           # 恢复 a4(x14)
    LOAD x15, 15*REGBYTES(sp)           # 恢复 a5(x15)
    LOAD x16, 16*REGBYTES(sp)           # 恢复 a6(x16)
    LOAD x17, 17*REGBYTES(sp)           # 恢复 a7(x17)
    LOAD x18, 18*REGBYTES(sp)           # 恢复 s2(x18)
    LOAD x19, 19*REGBYTES(sp)           # 恢复 s3(x19)
    LOAD x20, 20*REGBYTES(sp)           # 恢复 s4(x20)
    LOAD x21, 21*REGBYTES(sp)           # 恢复 s5(x21)
    LOAD x22, 22*REGBYTES(sp)           # 恢复 s6(x22)
    LOAD x23, 23*REGBYTES(sp)           # 恢复 s7(x23)
    LOAD x24, 24*REGBYTES(sp)           # 恢复 s8(x24)
    LOAD x25, 25*REGBYTES(sp)           # 恢复 s9(x25)
    LOAD x26, 26*REGBYTES(sp)           # 恢复 s10(x26)
    LOAD x27, 27*REGBYTES(sp)           # 恢复 s11(x27)
    LOAD x28, 28*REGBYTES(sp)           # 恢复 t3(x28)
    LOAD x29, 29*REGBYTES(sp)           # 恢复 t4(x29)
    LOAD x30, 30*REGBYTES(sp)           # 恢复 t5(x30)
    LOAD x31, 31*REGBYTES(sp)           # 恢复 t6(x31)

    # restore the original sp: it was saved at 2*REGBYTES(sp)
    # (ld computes the address before writing sp, so this must be last)
    LOAD x2, 2*REGBYTES(sp)             # 最后恢复 sp：ld 先算出地址再写 sp，因此必须放在最后

    .endm

    .globl __alltraps
__alltraps:
    SAVE_ALL

    #lab3 2514207
    mv a0, sp                           # 第一个参数 a0 = trapframe 指针
    jal trap                            # 调用 C 语言 trap(tf) 分发处理
    # sp should be the same as before "jal trap"

    .globl __trapret
__trapret:
    RESTORE_ALL
    # return from supervisor call
    sret
 
    .globl forkrets
forkrets:
    # set stack to this new process's trapframe
    move sp, a0
    j __trapret
