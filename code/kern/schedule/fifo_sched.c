//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// FIFO (first-come, first-served): non-preemptive, tail enqueue / head dequeue.
static void fifo_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void fifo_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != NULL)
    {
        return;
    }
    sched_ready_start(proc, rq->sched_clock);
    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void fifo_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *fifo_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
    {
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void fifo_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // Non-preemptive: the running process keeps the CPU until it exits,
    // blocks, or explicitly yields.
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO",
    .init = fifo_init,
    .enqueue = fifo_enqueue,
    .dequeue = fifo_dequeue,
    .pick_next = fifo_pick_next,
    .proc_tick = fifo_proc_tick,
    .on_tick = NULL,
};
