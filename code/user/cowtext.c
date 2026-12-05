#include <ulib.h>
#include <stdio.h>

/*
 * 只读代码页保护测试：
 *   子进程向自己 text 段的页写入，应触发 store page fault。
 *   该页在 fork 时只读共享（没有 PTE_COW），因此不能被 COW 放行；
 *   内核应终止子进程（do_exit(-E_FAULT)），父进程 waitpid 能拿到负的退出码。
 */

int
text_marker(void)
{
    return 0x1234;
}

int
main(void)
{
    int pid, code = 0;

    cprintf("cowtext: begin\n");

    if ((pid = fork()) == 0)
    {
        volatile unsigned int *p =
            (volatile unsigned int *)((uintptr_t)text_marker & ~0xFFFUL);
        *p = 0xdeadbeef; /* 写 text 页，必须失败 */
        cprintf("cowtext: FAIL: child survived text write\n");
        exit(0);
    }
    if (pid < 0)
    {
        cprintf("cowtext: fork failed\n");
        return -1;
    }

    int ret = waitpid(pid, &code);
    cprintf("cowtext: child wait ret=%d code=%d\n", ret, code);
    if (ret == 0 && code == -6 /* -E_FAULT */)
    {
        cprintf("cowtext pass (text write denied).\n");
    }
    else
    {
        cprintf("cowtext FAIL: expected child exit code -E_FAULT.\n");
    }
    return 0;
}
