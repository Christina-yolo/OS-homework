//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// SJF (shortest job first): non-preemptive, ordered by estimated service time.
// Processes with equal estimates are kept in FIFO arrival order.
static void sjf_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void sjf_enqueue(struct run_queue *rq, struct proc_struct *proc)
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
        // Strictly shorter jobs go ahead; equal jobs go behind existing ones.
        if (proc->sched_estimate < q->sched_estimate)
        {
            break;
        }
    }
    list_add_before(it, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void sjf_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *sjf_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void sjf_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // Non-preemptive scheduler.
    (void)rq;
    (void)proc;
}

struct sched_class sjf_sched_class = {
    .name = "SJF",
    .init = sjf_init,
    .enqueue = sjf_enqueue,
    .dequeue = sjf_dequeue,
    .pick_next = sjf_pick_next,
    .proc_tick = sjf_proc_tick,
    .on_tick = NULL,
};
