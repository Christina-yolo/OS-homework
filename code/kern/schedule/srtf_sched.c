//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// SRTF (shortest remaining time first): preemptive, ordered by remaining time.
static void srtf_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void srtf_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != NULL)
    {
        return;
    }
    sched_ready_start(proc, rq->sched_clock);

    list_entry_t *it;
    for (it = list_next(&rq->run_list); it != &rq->run_list; it = list_next(it))
    {
        struct proc_struct *q = le2proc(it, run_link);
        if (proc->sched_remaining < q->sched_remaining)
        {
            break;
        }
    }
    list_add_before(it, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;

    // A newly ready process with less remaining work preempts the current one.
    if (current != NULL && current != idleproc && current != proc &&
        proc->sched_remaining < current->sched_remaining)
    {
        current->need_resched = 1;
    }
}

static void srtf_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *srtf_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void srtf_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc == idleproc)
    {
        return;
    }
    if (proc->sched_remaining > 0)
    {
        proc->sched_remaining--;
    }
    if (!list_empty(&rq->run_list))
    {
        struct proc_struct *q = le2proc(list_next(&rq->run_list), run_link);
        if (q->sched_remaining < proc->sched_remaining)
        {
            proc->need_resched = 1;
        }
    }
}

struct sched_class srtf_sched_class = {
    .name = "SRTF",
    .init = srtf_init,
    .enqueue = srtf_enqueue,
    .dequeue = srtf_dequeue,
    .pick_next = srtf_pick_next,
    .proc_tick = srtf_proc_tick,
    .on_tick = NULL,
};
