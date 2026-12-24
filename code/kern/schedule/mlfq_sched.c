//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// MLFQ: three priority levels with time slices 2, 4, 8 ticks.
// New processes start at level 0, a process that exhausts its slice is demoted,
// and every MLFQ_PROMOTE_PERIOD ticks all processes are boosted back to level 0.
#define MLFQ_PROMOTE_PERIOD 100

static const int mlfq_quota[MLFQ_LEVELS] = {2, 4, 8};

static void mlfq_init(struct run_queue *rq)
{
    int i;
    for (i = 0; i < MLFQ_LEVELS; i++)
    {
        list_init(&rq->mlfq_queue[i]);
    }
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void mlfq_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != NULL)
    {
        return;
    }
    if (proc->sched_level >= MLFQ_LEVELS)
    {
        proc->sched_level = MLFQ_LEVELS - 1;
    }
    if (proc->time_slice <= 0 || proc->time_slice > mlfq_quota[proc->sched_level])
    {
        proc->time_slice = mlfq_quota[proc->sched_level];
    }
    sched_ready_start(proc, rq->sched_clock);
    list_add_before(&rq->mlfq_queue[proc->sched_level], &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;

    // A process in a higher-priority queue preempts the current process.
    if (current != NULL && current != idleproc && current != proc &&
        proc->sched_level < current->sched_level)
    {
        current->need_resched = 1;
    }
}

static void mlfq_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *mlfq_pick_next(struct run_queue *rq)
{
    int i;
    for (i = 0; i < MLFQ_LEVELS; i++)
    {
        if (!list_empty(&rq->mlfq_queue[i]))
        {
            return le2proc(list_next(&rq->mlfq_queue[i]), run_link);
        }
    }
    return NULL;
}

static void mlfq_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    if (proc == idleproc)
    {
        return;
    }
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    proc->sched_slice_used++;
    if (proc->time_slice <= 0)
    {
        proc->time_slice = 0;
        if (proc->sched_level < MLFQ_LEVELS - 1)
        {
            proc->sched_level++;
        }
        proc->sched_slice_used = 0;
        proc->need_resched = 1;
    }
}

static void mlfq_on_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)proc;
    if (rq->sched_clock == 0 ||
        rq->sched_clock % MLFQ_PROMOTE_PERIOD != 0)
    {
        return;
    }

    // Periodic priority boost: move all queued processes to the top level.
    int i;
    for (i = 1; i < MLFQ_LEVELS; i++)
    {
        while (!list_empty(&rq->mlfq_queue[i]))
        {
            list_entry_t *it = list_next(&rq->mlfq_queue[i]);
            list_del_init(it);
            struct proc_struct *p = le2proc(it, run_link);
            p->sched_level = 0;
            p->sched_slice_used = 0;
            p->time_slice = mlfq_quota[0];
            list_add_before(&rq->mlfq_queue[0], it);
        }
    }

    // Boost the currently running process as well if it was in a lower level.
    if (current != NULL && current != idleproc && current->sched_level > 0)
    {
        current->sched_level = 0;
        current->sched_slice_used = 0;
        current->time_slice = mlfq_quota[0];
    }
}

struct sched_class mlfq_sched_class = {
    .name = "MLFQ",
    .init = mlfq_init,
    .enqueue = mlfq_enqueue,
    .dequeue = mlfq_dequeue,
    .pick_next = mlfq_pick_next,
    .proc_tick = mlfq_proc_tick,
    .on_tick = mlfq_on_tick,
};
