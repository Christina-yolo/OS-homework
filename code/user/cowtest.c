#include <ulib.h>
#include <stdio.h>

/*
 * COW 正确性测试：
 *   1. 父子各写同一全局变量，互不影响；
 *   2. 多个子进程并发写同一初始共享页；
 *   3. 多级 fork（子进程再 fork）后各自写；
 *   4. 所有子进程退出后，父进程独占该页（refcount == 1）再写。
 * 默认（正确 COW）构建下应全部通过。
 */

volatile int cow_global = 0x11111111;
static int base = 0x11111111;

static void
check(int cond, const char *msg)
{
    if (!cond)
    {
        cprintf("cowtest: FAIL: %s (global=%08x)\n", msg, cow_global);
        exit(-1);
    }
}

int
main(void)
{
    int pid, code, i;

    cprintf("cowtest: begin, global=%08x\n", cow_global);

    /* 1. 基本 COW：子进程写，父进程应看到原值 */
    if ((pid = fork()) == 0)
    {
        cow_global = 0x22222222;
        cprintf("cowtest: child wrote, child sees %08x\n", cow_global);
        yield();
        exit(0);
    }
    check(pid > 0, "fork basic");
    yield(); /* 让子进程先写 */
    cprintf("cowtest: parent after child write sees %08x\n", cow_global);
    check(cow_global == base, "parent must not see child's write");
    check(waitpid(pid, &code) == 0 && code == 0, "wait basic");
    cprintf("cowtest: basic pass\n");

    /* 2. 多个子进程写同一初始共享页，每个进程独立 */
    int pids[4];
    for (i = 0; i < 4; i++)
    {
        if ((pid = fork()) == 0)
        {
            cow_global = 0x30000000 + i;
            yield();
            exit(i);
        }
        check(pid > 0, "fork multi");
        pids[i] = pid;
    }
    for (i = 0; i < 4; i++)
    {
        check(waitpid(pids[i], &code) == 0 && code == i, "wait multi");
        check(cow_global == base, "multi child must not affect parent");
    }
    cprintf("cowtest: multi-child pass\n");

    /* 3. 多级 fork：子进程再 fork，孙进程写不应影响子/父 */
    if ((pid = fork()) == 0)
    {
        int gpid;
        if ((gpid = fork()) == 0)
        {
            cow_global = 0x44444444;
            exit(0);
        }
        check(gpid > 0, "fork grandchild");
        check(waitpid(gpid, &code) == 0 && code == 0, "wait grandchild");
        check(cow_global == base, "grandchild write leaked to child");
        cow_global = 0x33333333;
        exit(0);
    }
    check(pid > 0, "fork multi-level");
    check(waitpid(pid, &code) == 0 && code == 0, "wait multi-level");
    check(cow_global == base, "child write leaked to parent");
    cprintf("cowtest: multi-level pass\n");

    /* 4. 所有子进程已退出，refcount 回到 1，此时写应原地升级不复制 */
    cow_global = 0x55555555;
    check(cow_global == 0x55555555, "refcount==1 write");
    cprintf("cowtest: refcount1 pass\n");

    cprintf("cowtest pass.\n");
    return 0;
}
