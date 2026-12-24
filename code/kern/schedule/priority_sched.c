//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// Priority scheduler: larger lab6_priority runs first; equal priorities use RR.
static void priority_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void priority_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != NULL)
    {
        return;
    }
    sched_ready_start(proc, rq->sched_clock);
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }

    // Descending priority, FIFO among equal priorities.
    list_entry_t *it;
    for (it = list_next(&rq->run_list); it != &rq->run_list; it = list_next(it))
    {
        struct proc_struct *q = le2proc(it, run_link);
        if (proc->lab6_priority > q->lab6_priority)
        {
            break;
        }
    }
    list_add_before(it, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;

    // A higher-priority process preempts the current lower-priority process.
    if (current != NULL && current != idleproc && current != proc &&
        proc->lab6_priority > current->lab6_priority)
    {
        current->need_resched = 1;
    }
}

static void priority_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *priority_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void priority_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc)
    {
        return;
    }
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0)
    {
        proc->time_slice = 0;
        proc->need_resched = 1;
    }
}

struct sched_class priority_sched_class = {
    .name = "PRIORITY",
    .init = priority_init,
    .enqueue = priority_enqueue,
    .dequeue = priority_dequeue,
    .pick_next = priority_pick_next,
    .proc_tick = priority_proc_tick,
    .on_tick = NULL,
};
