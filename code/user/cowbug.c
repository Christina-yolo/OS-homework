#include <ulib.h>
#include <stdio.h>

/*
 * Dirty COW 模拟复现程序。
 *   - 正确 COW 构建：父进程读到的 victim 仍是原值，输出 RESULT=FIXED；
 *   - -DCOW_BUG 构建：子进程写 COW 页时直接复用共享物理页，
 *     父进程能读到子进程写入的值，输出 RESULT=BUG（写穿）。
 *
 * 同步很关键：父进程立刻 waitpid 睡眠，子进程独占 CPU 完成
 * “写共享页 + exit”，避免双方同时使用共享栈页造成与本演示无关的
 * 额外栈破坏。若漏洞版本连子进程执行都破坏了，内核会把子进程
 * 以 -E_FAULT 回收，父进程仍能读取 victim 并给出结论。
 */

volatile int victim = 0x12345678;
int child_code = 0;

int
main(void)
{
    int pid;

    cprintf("cowbug: begin, victim=%08x\n", victim);

    if ((pid = fork()) == 0)
    {
        /* 触发 COW 写故障：此时父子共享该物理页，refcount == 2 */
        victim = 0xdeadbeef;
        exit(0);
    }
    if (pid < 0)
    {
        cprintf("cowbug: fork failed\n");
        return -1;
    }

    /* 等子进程结束；父进程不运行，避免共享栈页被双方同时改写 */
    waitpid(pid, &child_code);

    /* 父进程只读；若子进程写穿共享页，这里就能看到被破坏的数据 */
    cprintf("cowbug: parent reads victim=%08x (child code=%d)\n",
            victim, child_code);

    if (victim == 0x12345678)
    {
        cprintf("cowbug: RESULT=FIXED (no write-through)\n");
    }
    else
    {
        cprintf("cowbug: RESULT=BUG (write-through visible, victim=%08x)\n",
                victim);
    }
    cprintf("cowbug done.\n");
    return 0;
}
