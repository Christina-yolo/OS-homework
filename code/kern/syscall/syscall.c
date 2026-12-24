#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <assert.h>
#include <clock.h>
#include <error.h>
#include <vmm.h>
#include <sched.h>

/* 用户态程序名的最大长度：只用于限制 sys_exec 的检查范围 */
#define MAX_EXEC_NAME_LEN   1024

/* 系统调用表引用的是 static 函数，必须先声明 */
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
static int sys_gettime(uint64_t arg[]);
static int sys_lab6_set_priority(uint64_t arg[]);
static int sys_sched_set_estimate(uint64_t arg[]);
static int sys_sched_stat(uint64_t arg[]);
static int sys_sched_reset(uint64_t arg[]);

static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]              sys_exit,
    [SYS_fork]              sys_fork,
    [SYS_wait]              sys_wait,
    [SYS_exec]              sys_exec,
    [SYS_yield]             sys_yield,
    [SYS_kill]              sys_kill,
    [SYS_getpid]            sys_getpid,
    [SYS_putc]              sys_putc,
    [SYS_pgdir]             sys_pgdir,
    [SYS_gettime]           sys_gettime,
    [SYS_lab6_set_priority] sys_lab6_set_priority,
    [SYS_sched_set_estimate] sys_sched_set_estimate,
    [SYS_sched_stat]        sys_sched_stat,
    [SYS_sched_reset]       sys_sched_reset,
};

#define NUM_SYSCALLS        ((sizeof(syscalls)) / (sizeof(syscalls[0])))

//lab5 function1: 2510820 系统调用分发与系统调用处理函数

/* syscall - 从当前进程的 trapframe 读取调用号和参数，分发到对应的 sys_* */
void syscall(void)
{
    struct trapframe *tf;

    if (current == NULL || current->tf == NULL)
    {
        return;
    }

    /* 用户态封装约定：a0 = 系统调用号，a1~a5 = 参数，a0 = 返回值 */
    tf = current->tf;
    uint64_t num = tf->gpr.a0;
    if (num > 0 && num < NUM_SYSCALLS && syscalls[num] != NULL)
    {
        tf->gpr.a0 = syscalls[num](&tf->gpr.a1);
    }
    else
    {
        /* 编号越界或表中对应项为空（未实现）时统一返回 -E_INVAL */
        tf->gpr.a0 = -E_INVAL;
    }
}

/* sys_exit - 退出当前进程，退出码来自 arg[0] */
static int sys_exit(uint64_t arg[])
{
    int ret = do_exit((int)arg[0]);

    /* do_exit 正常实现不会返回；若返回说明进程退出流程有误，不能继续回到用户态 */
    panic("sys_exit: do_exit returned %d\n", ret);
}

/* sys_fork - 复制当前进程，clone_flags 为 0 表示不共享地址空间 */
static int sys_fork(uint64_t arg[])
{
    struct trapframe *tf = current->tf;

    if (tf == NULL)
    {
        return -E_INVAL;
    }

    /* 用户栈和当前 trapframe 一并传给 do_fork，子进程被唤醒后返回 0 */
    return do_fork(0, tf->gpr.sp, tf);
}

/* sys_wait - 等待指定子进程，并把退出码安全写回用户地址 */
static int sys_wait(uint64_t arg[])
{
    int pid = (int)arg[0];
    int *store = (int *)arg[1];
    int code = 0;
    int ret;

    /* 先检查用户可写范围；store 为 NULL 表示调用者不关心退出码 */
    if (store != NULL &&
        !user_mem_check(current->mm, (uintptr_t)store, sizeof(int), 1))
    {
        return -E_FAULT;
    }

    /* 内核先写入临时变量，避免把用户指针直接当作内核指针使用 */
    ret = do_wait(pid, store != NULL ? &code : NULL);
    if (ret == 0 && store != NULL)
    {
        if (!copy_to_user(current->mm, store, &code, sizeof(int)))
        {
            return -E_FAULT;
        }
    }
    return ret;
}

/* sys_exec - 用用户程序替换当前进程的地址空间 */
static int sys_exec(uint64_t arg[])
{
    const char *name = (const char *)arg[0];
    size_t len = (size_t)arg[1];
    unsigned char *binary = (unsigned char *)arg[2];
    size_t size = (size_t)arg[3];

    if (name == NULL || binary == NULL || len == 0 ||
        len > MAX_EXEC_NAME_LEN || size == 0)
    {
        return -E_INVAL;
    }
    if (current->mm == NULL)
    {
        return -E_INVAL;
    }

    /*
     * 先按用户地址空间检查 name 和 binary 的范围/权限，再交给本项目的
     * do_execve 接口。sys_exec 自身不解引用这两个用户指针，真正的读取
     * 和 ELF 加载由 do_execve/load_icode 在已检查的地址空间内完成。
     */
    if (!user_mem_check(current->mm, (uintptr_t)name, len, 0) ||
        !user_mem_check(current->mm, (uintptr_t)binary, size, 0))
    {
        return -E_FAULT;
    }
    return do_execve(name, len, binary, size);
}

/* sys_yield - 当前进程主动让出 CPU */
static int sys_yield(uint64_t arg[])
{
    (void)arg;
    return do_yield();
}

/* sys_kill - 向指定进程发送终止请求 */
static int sys_kill(uint64_t arg[])
{
    return do_kill((int)arg[0]);
}

/* sys_getpid - 返回当前进程的 PID */
static int sys_getpid(uint64_t arg[])
{
    (void)arg;
    return current->pid;
}

/* sys_putc - 向控制台输出一个字符 */
static int sys_putc(uint64_t arg[])
{
    cputchar((int)arg[0]);
    return 0;
}

/* canonicalize_va - Sv39 只使用低 39 位，高 25 位必须由第 38 位符号扩展 */
static uintptr_t canonicalize_va(uintptr_t va)
{
    if (va & ((uintptr_t)1 << 38))
    {
        va |= ~(((uintptr_t)1 << 39) - 1);
    }
    return va;
}

/* print_map_range - 打印一段连续虚拟地址映射及其权限 */
static void print_map_range(uintptr_t start, size_t size, uintptr_t perm)
{
    cprintf("  VA 0x%016lx + 0x%08lx  %c%c%c%c\n",
            (unsigned long)start, (unsigned long)size,
            (perm & PTE_U) ? 'u' : '-',
            (perm & PTE_R) ? 'r' : '-',
            (perm & PTE_W) ? 'w' : '-',
            (perm & PTE_X) ? 'x' : '-');
}

/* print_pgdir_impl - 遍历当前进程的三级页表，按连续区间打印映射 */
static void print_pgdir_impl(void)
{
    pde_t *pgdir;
    int nr_range = 0;

    if (current == NULL)
    {
        return;
    }
    /* 用户进程使用各自页表；内核线程共享启动页表 */
    pgdir = (current->mm != NULL) ? current->mm->pgdir : boot_pgdir_va;
    cprintf("pgdir of pid %d: 0x%016lx\n", current->pid, (uintptr_t)pgdir);

    for (int i1 = 0; i1 < NPDEENTRY; i1++)
    {
        pde_t pde1 = pgdir[i1];
        uintptr_t va1;

        if (!(pde1 & PTE_V))
        {
            continue;
        }
        va1 = canonicalize_va((uintptr_t)i1 << PDX1SHIFT);
        /* R/W/X 任一置位表示叶表项（1GB 大页） */
        if (pde1 & (PTE_R | PTE_W | PTE_X))
        {
            print_map_range(va1, PDSIZE, pde1);
            nr_range++;
            continue;
        }

        pde_t *pd0 = (pde_t *)KADDR(PDE_ADDR(pde1));
        for (int i0 = 0; i0 < NPDEENTRY; i0++)
        {
            pde_t pde0 = pd0[i0];
            uintptr_t va0;

            if (!(pde0 & PTE_V))
            {
                continue;
            }
            va0 = va1 | ((uintptr_t)i0 << PDX0SHIFT);
            /* 叶表项（2MB 大页） */
            if (pde0 & (PTE_R | PTE_W | PTE_X))
            {
                print_map_range(va0, PTSIZE, pde0);
                nr_range++;
                continue;
            }

            pte_t *pt = (pte_t *)KADDR(PDE_ADDR(pde0));
            int i = 0;
            while (i < NPTEENTRY)
            {
                pte_t pte = pt[i];
                uintptr_t perm;
                int j;

                if (!(pte & PTE_V))
                {
                    i++;
                    continue;
                }
                /* 把权限相同的相邻 4KB 页合并成一个区间打印 */
                perm = pte & (PTE_R | PTE_W | PTE_X | PTE_U);
                j = i + 1;
                while (j < NPTEENTRY)
                {
                    pte_t next = pt[j];
                    if (!(next & PTE_V) ||
                        (next & (PTE_R | PTE_W | PTE_X | PTE_U)) != perm)
                    {
                        break;
                    }
                    j++;
                }
                print_map_range(va0 | ((uintptr_t)i << PGSHIFT),
                                (size_t)(j - i) << PGSHIFT, perm);
                nr_range++;
                i = j;
            }
        }
    }
    cprintf("total %d mapped ranges\n", nr_range);
}

/* sys_pgdir - 打印当前进程页表信息 */
static int sys_pgdir(uint64_t arg[])
{
    (void)arg;
    print_pgdir_impl();
    return 0;
}

static int sys_gettime(uint64_t arg[]){
    return (int)ticks*10;
}
static int sys_lab6_set_priority(uint64_t arg[]){
    uint64_t priority = (uint64_t)arg[0];
    lab6_set_priority(priority);
    return 0;
}

//lab6 challenge1 2510725: scheduler benchmark helpers
static int sys_sched_set_estimate(uint64_t arg[]){
    sched_set_estimate((uint32_t)arg[0]);
    return 0;
}

static int sys_sched_stat(uint64_t arg[]){
    return sched_get_stat((int)arg[0]);
}

static int sys_sched_reset(uint64_t arg[]){
    (void)arg;
    sched_stats_reset();
    return 0;
}
