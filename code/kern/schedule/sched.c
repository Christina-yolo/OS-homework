#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <assert.h>

void wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE)
        {
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}

//LAB4 function3: schedule

// schedule - 选择下一个可运行进程并切换（FIFO/RR 轮转）
void schedule(void)
{
    bool intr_flag;                                     // 保存中断状态
    struct proc_struct *next = NULL;                    // 下一个要运行的进程

    local_intr_save(intr_flag);                         // 关中断，保证链表遍历与切换的原子性
    {
        // 本次调度请求已处理
        current->need_resched = 0;                      // 清除“需要重新调度”标志

        // 从 current 之后开始环形扫描，绕回 current 之前，覆盖整条链表；
        // idleproc 不在 proc_list 中，从表头开始。
        list_entry_t *last = (current == idleproc) ? &proc_list : &(current->list_link);
        list_entry_t *le = last;
        do
        {
            if ((le = list_next(le)) != &proc_list)     // 跳过链表头哨兵
            {
                struct proc_struct *p = le2proc(le, list_link); // 由链表节点取得 PCB
                if (p->state == PROC_RUNNABLE)          // 找到第一个就绪进程
                {
                    next = p;                           // 选为下一个运行者
                    break;                              // 跳出循环
                }
            }
        } while (le != last);                           // 绕回起点，覆盖 current 之前的节点

        // 保底：找不到就绪进程时回到 idleproc，避免调度器死循环
        if (next == NULL)                               // 没有就绪进程
        {
            next = idleproc;                            // 运行 idle，执行 wfi 等待中断
        }

        if (next != current)                            // 目标不是当前进程才真正切换
        {
            proc_run(next);                             // 保存旧现场、恢复新现场（含页表切换）
        }
    }
    local_intr_restore(intr_flag);                      // 恢复中断状态
}
