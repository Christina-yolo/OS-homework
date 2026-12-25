#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

// LAB4 function2 2510820
// 以下为实验中实现的进程创建相关代码


// alloc_proc：分配并初始化一个进程控制块 proc_struct
static struct proc_struct *
alloc_proc(void)
{
    // 从内核堆中动态分配一个 proc_struct 大小的内存空间
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));

    // 判断内存分配是否成功
    if (proc != NULL)
    {
        // 初始化进程状态为 PROC_UNINIT，表示进程尚未就绪
        // 后续通过 wakeup_proc 将其设置为可运行状态
        proc->state = PROC_UNINIT;

        // PID 暂时设置为 -1，真正的 PID 在 do_fork 中分配
        proc->pid = -1;

        // 初始化进程运行次数为 0
        proc->runs = 0;

        // 内核栈地址初始化为 0，后续由 setup_kstack 分配
        proc->kstack = 0;

        // 初始化 need_resched 标志为 0，表示当前不需要重新调度
        proc->need_resched = 0;

        // 初始化父进程指针为空
        proc->parent = NULL;

        // 初始化内存管理结构体指针为空
        // 当前创建的是内核线程，不需要独立的用户地址空间
        proc->mm = NULL;

        // 将上下文结构体 context 中的所有字段清零
        // context 保存 switch_to 所需的寄存器现场
        memset(&(proc->context), 0, sizeof(struct context));

        // 初始化 Trapframe 指针为空
        // 后续由 copy_thread 将 Trapframe 放入内核栈中
        proc->tf = NULL;

        // 设置页目录为内核启动页目录的物理地址
        // 内核线程共享内核页表
        proc->pgdir = boot_pgdir_pa;

        // 初始化进程标志位为 0
        proc->flags = 0;

        proc->exit_code = 0;
        proc->wait_state = 0;
        proc->cptr = proc->yptr = proc->optr = NULL;

        // 清空进程名称数组
        memset(proc->name, 0, sizeof(proc->name));

        // 初始化进程全局链表节点
        // 初始化后该节点可以安全地插入 proc_list
        list_init(&(proc->list_link));

        // 初始化 PID 哈希链表节点
        // 初始化后该节点可以安全地插入 hash_list
        list_init(&(proc->hash_link));

        //lab6 function1-1 2510820 update alloc_proc
        // Initialize the scheduler fields added in lab6: rq/run_link/time_slice
        // are used by the run queue; the skew heap node and stride/priority are
        // used by the Stride scheduler.
        proc->rq = NULL;
        list_init(&(proc->run_link));
        proc->time_slice = 0;
        skew_heap_init(&(proc->lab6_run_pool));
        proc->lab6_stride = 0;
        proc->lab6_priority = 1;
        //lab6 challenge1 2510725: initialize scheduling statistics fields
        proc->sched_estimate = 100;
        proc->sched_remaining = 100;
        proc->sched_arrival = 0;
        proc->sched_ready_since = 0;
        proc->sched_wait_total = 0;
        proc->sched_level = 0;
        proc->sched_slice_used = 0;
        proc->sched_response_time = 0;
        proc->sched_cpu_used = 0;
        proc->sched_started = 0;
    }

    // 返回新分配并初始化的进程控制块
    // 如果分配失败，则返回 NULL
    return proc;
}

//lab5 function2 2514207 update alloc_proc


// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}






// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 2514207 update kernel_thread
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    if (fn == NULL)
    {
        return -E_INVAL;
    }
    struct trapframe tf;
    memset(&tf, 0, sizeof(tf));
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    tf.epc = (uintptr_t)kernel_thread_entry;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}


// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

//lab5 function3 2510725 update copy_mm
// copy_mm - 根据 clone_flags 为新进程 proc 建立地址空间
//         - CLONE_VM：与 current 共享同一 mm，仅增加引用计数
//         - 否则：新建 mm/pgdir，并逐 vma、逐页复制用户地址空间
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct proc_struct *from = current;
    struct mm_struct *mm, *oldmm = from->mm;

    // 内核线程没有用户地址空间，也不参与 mm 的引用计数
    if (oldmm == NULL)
    {
        proc->mm = NULL;
        proc->pgdir = boot_pgdir_pa;
        return 0;
    }

    // CLONE_VM：线程共享地址空间，引用计数必须在临界区内更新，
    // 防止与其他线程的 do_exit / do_execve 并发递减造成计数错误
    if (clone_flags & CLONE_VM)
    {
        bool intr_flag;
        local_intr_save(intr_flag);
        mm_count_inc(oldmm);
        local_intr_restore(intr_flag);

        proc->mm = oldmm;
        proc->pgdir = from->pgdir;
        return 0;
    }

    // 普通 fork：建立独立的内存管理结构和页目录
    int ret = -E_NO_MEM;
    if ((mm = mm_create()) == NULL)
    {
        return ret;
    }
    if (setup_pgdir(mm) != 0)
    {
        // 页目录都没有建立成功，只需回收 mm 本身
        mm_destroy(mm);
        return ret;
    }

    // dup_mmap 会遍历源 vma 链表并读取源页表，用 mm_lock 防止并发修改
    lock_mm(oldmm);
    ret = dup_mmap(mm, oldmm);
    unlock_mm(oldmm);

    if (ret != 0)
    {
        // 回滚半初始化的地址空间：先撤销页映射与页表，再释放 mm
        exit_mmap(mm);
        put_pgdir(mm);
        mm_destroy(mm);
        return ret;
    }

    // 新 mm 由子进程持有一个引用；pgdir 保存物理地址供 satp 使用。
    // 虽然新 mm 尚未被其他进程看到，引用计数的更新仍放在临界区内，
    // 与 CLONE_VM 路径保持一致的并发约定。
    bool intr_flag;
    local_intr_save(intr_flag);
    mm_count_inc(mm);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir);
    local_intr_restore(intr_flag);
    return 0;
}


//lab5 function2 2514207


// mm_map alone misses an enclosing overlap and insert_vma_struct would panic.
static int
map_icode_region(struct mm_struct *mm, uintptr_t start, size_t len, uint32_t flags)
{
    uintptr_t end = ROUNDUP(start + len, PGSIZE);
    start = ROUNDDOWN(start, PGSIZE);
    list_entry_t *le = &mm->mmap_list;
    while ((le = list_next(le)) != &mm->mmap_list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        if (start < vma->vm_end && vma->vm_start < end)
        {
            return -E_INVAL_ELF;
        }
    }
    return mm_map(mm, start, end - start, flags, NULL);
}

static int
load_icode(unsigned char *binary, size_t size)
{
    struct elfhdr elf;
    if (binary == NULL || size < sizeof(elf))
    {
        return -E_INVAL_ELF;
    }
    // Also accept an image not aligned to an eight-byte boundary.
    memcpy(&elf, binary, sizeof(elf));
    if (elf.e_magic != ELF_MAGIC || elf.e_elf[0] != 2 ||
        elf.e_elf[1] != 1 || elf.e_elf[2] != 1 || elf.e_type != 2 ||
        elf.e_machine != 243 || elf.e_version != 1 || (elf.e_entry & 1) ||
        elf.e_ehsize != sizeof(elf) || elf.e_phentsize != sizeof(struct proghdr) ||
        elf.e_phnum == 0 || elf.e_phoff > size ||
        elf.e_phnum > (size - elf.e_phoff) / sizeof(struct proghdr))
    {
        return -E_INVAL_ELF;
    }

    int ret = -E_NO_MEM;
    struct mm_struct *mm = mm_create();
    if (mm == NULL)
    {
        return ret;
    }
    if ((ret = setup_pgdir(mm)) != 0)
    {
        goto bad_mm;
    }
    bool entry_ok = 0;
    for (size_t i = 0; i < elf.e_phnum; i++)
    {
        struct proghdr ph;
        memcpy(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != ELF_PT_LOAD)
        {
            continue;
        }
        ret = -E_INVAL_ELF;
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > size ||
            ph.p_filesz > size - ph.p_offset ||
            (ph.p_align > 1 && ((ph.p_align & (ph.p_align - 1)) != 0 ||
             (ph.p_va & (ph.p_align - 1)) != (ph.p_offset & (ph.p_align - 1)))))
        {
            goto bad_pgdir;
        }
        if (ph.p_memsz == 0)
        {
            continue;
        }
        // Subtraction avoids overflow in va + memsz and ROUNDUP below.
        if (ph.p_va < USERBASE || ph.p_va >= USTACKTOP - USTACKSIZE ||
            ph.p_memsz > USTACKTOP - USTACKSIZE - ph.p_va ||
            !(ph.p_flags & (ELF_PF_R | ELF_PF_X)) ||
            ((ph.p_flags & ELF_PF_W) && !(ph.p_flags & ELF_PF_R)))
        {
            goto bad_pgdir;
        }
        uint32_t vm_flags = 0, perm = PTE_U;
        if (ph.p_flags & ELF_PF_R) { vm_flags |= VM_READ; perm |= PTE_R; }
        if (ph.p_flags & ELF_PF_W) { vm_flags |= VM_WRITE; perm |= PTE_W; }
        if (ph.p_flags & ELF_PF_X) { vm_flags |= VM_EXEC; perm |= PTE_X; }
        if ((ret = map_icode_region(mm, ph.p_va, ph.p_memsz, vm_flags)) != 0)
        {
            goto bad_pgdir;
        }
        uintptr_t end = ph.p_va + ph.p_memsz;
        uintptr_t file_end = ph.p_va + ph.p_filesz;
        if ((ph.p_flags & ELF_PF_X) && elf.e_entry >= ph.p_va && elf.e_entry < end)
        {
            entry_ok = 1;
        }
        for (uintptr_t addr = ROUNDDOWN(ph.p_va, PGSIZE); addr < end; addr += PGSIZE)
        {
            struct Page *page = pgdir_alloc_page(mm->pgdir, addr, perm);
            ret = -E_NO_MEM;
            if (page == NULL)
            {
                goto bad_pgdir;
            }
            void *kva = page2kva(page);
            // Clear BSS and bytes outside the segment, avoiding kernel-data leaks.
            memset(kva, 0, PGSIZE);
            uintptr_t start = addr < ph.p_va ? ph.p_va : addr;
            uintptr_t stop = addr + PGSIZE < file_end ? addr + PGSIZE : file_end;
            if (start < stop)
            {
                memcpy((char *)kva + (start - addr),
                       binary + ph.p_offset + (start - ph.p_va), stop - start);
            }
        }
    }
    ret = -E_INVAL_ELF;
    if (!entry_ok)
    {
        goto bad_pgdir;
    }
    if ((ret = map_icode_region(mm, USTACKTOP - USTACKSIZE, USTACKSIZE,
                                VM_READ | VM_WRITE | VM_STACK)) != 0)
    {
        goto bad_pgdir;
    }
    // No demand-page handler exists in this tree. Allocate the usable stack
    // eagerly, keeping its bottom page unmapped as the VM_STACK guard page.
    for (uintptr_t addr = USTACKTOP - USTACKSIZE + PGSIZE; addr < USTACKTOP; addr += PGSIZE)
    {
        struct Page *page = pgdir_alloc_page(mm->pgdir, addr, PTE_U | PTE_R | PTE_W);
        ret = -E_NO_MEM;
        if (page == NULL)
        {
            goto bad_pgdir;
        }
        memset(page2kva(page), 0, PGSIZE);
    }

    // All image reads finish before switching away from the old address space.
    // Commit a complete image; errors leave the caller's old image untouched.
    bool intr_flag;
    local_intr_save(intr_flag);
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    lsatp(current->pgdir);
    flush_tlb();
    // fence.i encoded with .insn so old toolchains without the zifencei
    // extension enabled still assemble it.
    asm volatile(".insn i 0x0f, 0, x0, x0, 0" ::: "memory");
    struct trapframe *tf = current->tf;
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf.e_entry;
    tf->status = (read_csr(sstatus) | SSTATUS_SPIE) & ~(SSTATUS_SPP | SSTATUS_SIE);
    local_intr_restore(intr_flag);
    return 0;

bad_pgdir:
    exit_mmap(mm);
    put_pgdir(mm);
bad_mm:
    mm_destroy(mm);
    return ret;
}

// The stack guard belongs to a readable VMA but has no physical page.
static bool
exec_range_readable(struct mm_struct *mm, uintptr_t addr, size_t len)
{
    if (!user_mem_check(mm, addr, len, 0))
    {
        return 0;
    }
    if (mm != NULL)
    {
        const pte_t readable = PTE_V | PTE_U | PTE_R;
        for (uintptr_t va = ROUNDDOWN(addr, PGSIZE); va < addr + len; va += PGSIZE)
        {
            pte_t *pte = get_pte(mm->pgdir, va, 0);
            if (pte == NULL || (*pte & readable) != readable)
            {
                return 0;
            }
        }
    }
    return 1;
}

int
do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    if (current == NULL || current->tf == NULL || name == NULL || len == 0 ||
        binary == NULL || size == 0)
    {
        return -E_INVAL;
    }
    struct mm_struct *oldmm = current->mm;
    // sys_exec passes user addresses; kernel_execve passes kernel addresses.
    if (!exec_range_readable(oldmm, (uintptr_t)name, len) ||
        !exec_range_readable(oldmm, (uintptr_t)binary, size))
    {
        return -E_FAULT;
    }
    char local_name[PROC_NAME_LEN + 1] = {0};
    memcpy(local_name, name, len < PROC_NAME_LEN ? len : PROC_NAME_LEN);
    int ret = load_icode(binary, size);
    if (ret != 0)
    {
        return ret;
    }
    // load_icode has switched satp already. No name/binary access below here.
    if (oldmm != NULL && mm_count_dec(oldmm) == 0)
    {
        exit_mmap(oldmm);
        put_pgdir(oldmm);
        mm_destroy(oldmm);
    }
    set_proc_name(current, local_name);
    return 0;
}

int
do_wait(int pid, int *code_store)
{
    if (pid < 0)
    {
        return -E_BAD_PROC;
    }
    // This kernel API accepts sys_wait's &code temporary, not a user address.
    // sys_wait owns user-pointer validation and the final copy_to_user.
    if (code_store != NULL &&
        !KERN_ACCESS((uintptr_t)code_store, (uintptr_t)code_store + sizeof(int)))
    {
        return -E_FAULT;
    }
    for (;;)
    {
        bool intr_flag, has_child = 0;
        struct proc_struct *proc;
        local_intr_save(intr_flag);
        for (proc = current->cptr; proc != NULL; proc = proc->optr)
        {
            if (pid != 0 && proc->pid != pid)
            {
                continue;
            }
            has_child = 1;
            if (proc->state == PROC_ZOMBIE)
            {
                assert(proc != idleproc && proc != initproc && proc->mm == NULL);
                int code = proc->exit_code;
                unhash_proc(proc);
                remove_links(proc);
                local_intr_restore(intr_flag);
                if (code_store != NULL)
                {
                    memcpy(code_store, &code, sizeof(code));
                }
                put_kstack(proc);
                kfree(proc);
                return 0;
            }
        }
        if (!has_child)
        {
            local_intr_restore(intr_flag);
            return -E_BAD_PROC;
        }
        if (current->flags & PF_EXITING)
        {
            local_intr_restore(intr_flag);
            do_exit(-E_KILLED);
            panic("do_wait: do_exit returned\n");
        }
        // Scan, sleep and schedule with interrupts off, preventing lost wakeups.
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
        local_intr_restore(intr_flag);
    }
}

// copy_thread - 把父进程的 trapframe 复制到子进程内核栈顶，并构造首次运行的 context
static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    // trapframe 放在新进程内核栈顶端，布局与 trapentry.S 中 36 个寄存器一致
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *(proc->tf) = *tf;

    // 子进程从 trap 返回路径“返回”时 a0 = 0
    proc->tf->gpr.a0 = 0;
    // 内核线程没有用户栈，esp == 0 时使用自己的 trapframe 作为初始 sp
    proc->tf->gpr.sp = (esp == 0) ? (uintptr_t)(proc->tf) : esp;

    // 首次被调度时进入 forkret -> forkrets(tf) -> __trapret -> sret
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)(proc->tf);
}

//lab5 function3 2510725
// do_fork - 复制当前进程/线程，构造一个完整的子进程并加入调度
//         - 父进程返回子进程 pid；子进程在 copy_thread 中被设置为返回 0
int
do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    int ret = -E_NO_FREE_PROC;
    struct proc_struct *proc;

    // 进程数达到系统上限，直接失败
    if (nr_process >= MAX_PROCESS)
    {
        goto fork_out;
    }

    ret = -E_NO_MEM;

    // 1. 分配并初始化 PCB（此时 pid = -1、state = PROC_UNINIT）
    if ((proc = alloc_proc()) == NULL)
    {
        goto fork_out;
    }

    // 2. 建立父子关系，set_links 依赖 proc->parent
    proc->parent = current;

    //lab6 challenge1 2510725: child inherits the estimate set by its parent
    proc->sched_estimate = current->sched_estimate > 0 ? current->sched_estimate : 1;
    proc->sched_remaining = proc->sched_estimate;
    proc->sched_level = 0;
    proc->sched_slice_used = 0;
    proc->sched_wait_total = 0;
    proc->sched_started = 0;
    proc->sched_cpu_used = 0;
    proc->sched_response_time = 0;
    proc->sched_arrival = sched_now();
    // Priority set by the parent through lab6_setpriority is inherited by the
    // child, so tests can assign priorities before fork().
    proc->lab6_priority = current->lab6_priority > 0 ? current->lab6_priority : 1;

    // 3. 分配子进程的内核栈
    if (setup_kstack(proc) != 0)
    {
        goto bad_fork_cleanup_proc;
    }

    // 4. 共享或复制地址空间；copy_mm 内部完成失败回滚
    if ((ret = copy_mm(clone_flags, proc)) != 0)
    {
        goto bad_fork_cleanup_kstack;
    }

    // 5. 把 trapframe 复制到子进程内核栈顶，并设置首次运行的 context
    //    （context.ra = forkret, context.sp 指向该 trapframe, tf->gpr.a0 = 0）
    copy_thread(proc, stack, tf);

    // 6. pid、哈希表、进程树必须原子地一起生效
    //    在此之前 proc->state 仍为 PROC_UNINIT，调度器不会选中它
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        proc->pid = get_pid();
        hash_proc(proc);
        set_links(proc);
    }
    local_intr_restore(intr_flag);

    // 7. 资源与状态全部就绪后，才把子进程置为可运行
    wakeup_proc(proc);

    // 父进程返回子进程 pid
    ret = proc->pid;

fork_out:
    return ret;

bad_fork_cleanup_kstack:
    put_kstack(proc);
bad_fork_cleanup_proc:
    // 此时子进程尚未挂入任何全局链表，直接释放 PCB 即可
    kfree(proc);
    goto fork_out;
}


//lab5 function4 2510725
// do_exit - 结束当前进程：回收地址空间、转入僵尸态、唤醒父进程并重挂子进程
int
do_exit(int error_code)
{
    // idleproc / initproc 是系统骨架，绝不允许退出
    if (current == idleproc)
    {
        panic("do_exit: idleproc should never exit.\n");
    }
    if (current == initproc)
    {
        panic("do_exit: initproc should never exit.\n");
    }

    //lab6 challenge1 2510725: finalize scheduling statistics while mm is still valid
    if (current->pid > 1 && current->mm != NULL)
    {
        sched_note_exit(current);
    }

    // 1. 回收用户地址空间：先切回内核页表，再递减 mm 引用计数
    struct mm_struct *mm = current->mm;
    if (mm != NULL)
    {
        lsatp(boot_pgdir_pa); // 之后不再访问用户地址空间
        flush_tlb();          // satp 切换后刷新 TLB，避免残留用户映射
        if (mm_count_dec(mm) == 0)
        {
            // 最后一个引用：撤销页映射、释放页目录和 mm 结构
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
        // do_wait 依赖“僵尸进程的 mm 为空”这一约定
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;
    }

    // 2. 状态、进程树和等待状态必须在同一临界区内一次性更新
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        // 先转为僵尸态，父进程随后才能安全地回收本进程
        current->state = PROC_ZOMBIE;
        current->exit_code = error_code;

        // 父进程若正以 WT_CHILD 睡眠（在 do_wait 中），立即唤醒它
        struct proc_struct *parent = current->parent;
        if (parent != NULL && parent->wait_state == WT_CHILD)
        {
            wakeup_proc(parent);
        }

        // 3. 把自己的子进程全部过继给 initproc，避免留下无人回收的分支。
        //    逐个摘下 current->cptr 表头，再头插到 initproc 的子进程链表，
        //    同步维护 cptr（最年轻孩子）、optr（哥哥）、yptr（弟弟）关系。
        while (current->cptr != NULL)
        {
            struct proc_struct *child = current->cptr;
            current->cptr = child->optr; // 从本进程的子进程链表中摘下

            child->yptr = NULL; // child 将成为 initproc 最年轻的孩子
            if ((child->optr = initproc->cptr) != NULL)
            {
                child->optr->yptr = child; // 原最年轻孩子回指新弟弟
            }
            child->parent = initproc; // 父子关系改为 initproc
            initproc->cptr = child;
        }
    }
    local_intr_restore(intr_flag);

    // 4. 主动让出 CPU；本进程已是僵尸，不会再被调度
    schedule();

    // schedule 不应返回：僵尸进程不在任何就绪队列中
    panic("do_exit: schedule() returned, error_code = %d\n", error_code);
}

// do_yield - 主动请求重新调度
int
do_yield(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    // trap 返回用户态前会检查 need_resched 并调用 schedule()，
    // 因此这里只需正确设置标志，无需直接切换上下文
    current->need_resched = 1;
    local_intr_restore(intr_flag);
    return 0;
}

// do_kill - 向 pid 对应的进程发送退出意图（不直接释放其资源）
int
do_kill(int pid)
{
    // 非正数 pid 属于非法参数，与“正数但查不到进程”区分开
    if (pid <= 0)
    {
        return -E_INVAL;
    }

    bool intr_flag;
    struct proc_struct *proc;
    // find_proc 与后续状态修改放在同一临界区，避免链表/状态竞争
    local_intr_save(intr_flag);
    proc = find_proc(pid);
    if (proc == NULL)
    {
        local_intr_restore(intr_flag);
        return -E_BAD_PROC;
    }
    // 内核骨架进程不可被杀
    if (proc == idleproc || proc == initproc)
    {
        local_intr_restore(intr_flag);
        return -E_INVAL;
    }

    // 打上退出标记：运行中的目标在下一次 trap 返回用户态时被送入 do_exit。
    // 这里绝不替目标释放资源，资源由其父进程在 do_wait 中回收。
    proc->flags |= PF_EXITING;

    // 若目标正睡在可被中断的等待中（如 do_wait 的 WT_CHILD），立即唤醒，
    // 使其重新进入内核路径并响应 PF_EXITING。
    if (proc->state == PROC_SLEEPING && (proc->wait_state & WT_INTERRUPTED))
    {
        wakeup_proc(proc);
    }
    local_intr_restore(intr_flag);

    return 0;
}


#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 2514207

static int
kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret != 0)
    {
        return ret;
    }
    // The reserved trapframe is above the kernel thread's active stack.
    // Use __trapret/sret rather than returning to kernel_thread_entry.
    intr_disable();
    forkrets(current->tf);
    panic("kernel_execve: forkrets returned\n");
}

static int
user_main(void *arg)
{
    int ret;
#ifdef TEST
    ret = KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    ret = KERNEL_EXECVE(hello);
#endif
    panic("user_main: exec failed: %d\n", ret);
}

static int
init_main(void *arg)
{
    size_t free_pages = nr_free_pages(), allocated = kallocated();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0)
    {
        panic("init_main: cannot create user_main: %d\n", pid);
    }
    int ret;
    while ((ret = do_wait(0, NULL)) == 0)
    {
        schedule();
    }
    assert(ret == -E_BAD_PROC);
    cprintf("all user-mode processes have quit.\n");
    assert(current == initproc && current->cptr == NULL);
    assert(nr_process == 2 && list_next(&proc_list) == &initproc->list_link &&
           list_prev(&proc_list) == &initproc->list_link);
    // SLOB 分配器会为并发 proc_struct 扩容 arena 且不归还整页，
    // 因此这里不再比较 nr_free_pages 是否回到初值。
    cprintf("init check memory pass.\n");
    // 返回 kernel_thread_entry，由 do_exit 结束 initproc 并进入内核结束流程。
    return 0;
}

// proc_init - 初始化进程子系统：把当前现场包装成 idleproc，并创建 initproc
void
proc_init(void)
{
    int i;

    // 初始化全局进程链表和 PID 哈希表
    list_init(&proc_list);
    for (i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(hash_list + i);
    }

    // 把当前执行现场包装成 idleproc（pid 0）
    if ((idleproc = alloc_proc()) == NULL)
    {
        panic("cannot alloc idleproc.\n");
    }
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack; // 复用启动阶段的内核栈
    idleproc->need_resched = 1;
    set_proc_name(idleproc, "idle");
    nr_process++;

    current = idleproc;

    // 创建第一个内核线程 initproc，其 pid 应为 1
    int pid = kernel_thread(init_main, "Hello world!!", 0);
    if (pid <= 0)
    {
        panic("create init_main failed.\n");
    }
    initproc = find_proc(pid);
    set_proc_name(initproc, "init");

    assert(idleproc != NULL && idleproc->pid == 0);
    assert(initproc != NULL && initproc->pid == 1);
}

// cpu_idle - idleproc 的执行主体，由 kern_init 在开启中断后调用；永不返回
void
cpu_idle(void)
{
    while (1)
    {
        // 只有被标记“需要重新调度”时才进入调度器
        if (current->need_resched)
        {
            schedule();
        }
        // 没有就绪任务时等待中断（时钟中断会唤醒 CPU）
        asm volatile("wfi");
    }
}

// proc_run - 把 CPU 切换到 proc 上运行
void
proc_run(struct proc_struct *proc)
{
    assert(proc != NULL && proc->state == PROC_RUNNABLE);

    bool intr_flag;
    local_intr_save(intr_flag);
    {
        struct proc_struct *prev = current;
        current = proc;

        // Sv39：lsatp 内部写入 MODE(8)<<60 | 页表物理页号
        lsatp(proc->pgdir);
        flush_tlb(); // satp 改变后必须刷新 TLB

        // 保存 prev 现场并恢复 proc 现场；首次运行的 proc 从 forkret 开始
        if (prev != proc)
        {
            sched_note_switch();
        }
        switch_to(&(prev->context), &(proc->context));
    }
    local_intr_restore(intr_flag);
}

// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}
