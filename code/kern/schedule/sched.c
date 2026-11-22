#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <assert.h>

void
wakeup_proc(struct proc_struct *proc) {
    assert(proc->state != PROC_ZOMBIE && proc->state != PROC_RUNNABLE);
    proc->state = PROC_RUNNABLE;
}

//LAB4 function3 2510725: schedule

// schedule - 选择下一个可运行进程并切换（FIFO/RR 轮转）
void schedule(void)
{
    bool intr_flag;
    struct proc_struct *next = NULL;

    local_intr_save(intr_flag);
    {
        // 本次调度请求已处理
        current->need_resched = 0;

        // current 不是 idleproc 时从它的下一个节点开始（轮转）；
        // idleproc 不在 proc_list 中，故从链表头开始扫描
        list_entry_t *le = &proc_list;
        if (current != idleproc)
        {
            le = &(current->list_link);
        }

        while ((le = list_next(le)) != &proc_list)
        {
            struct proc_struct *p = le2proc(le, list_link);
            if (p->state == PROC_RUNNABLE)
            {
                next = p;
                break;
            }
        }

        // 保底：找不到就绪进程时回到 idleproc，避免调度器死循环
        if (next == NULL)
        {
            next = idleproc;
        }

        if (next != current)
        {
            proc_run(next);
        }
    }
    local_intr_restore(intr_flag);
}


