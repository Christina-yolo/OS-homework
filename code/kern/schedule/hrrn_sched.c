//lab6 challenge1 2510725
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <sched.h>
#include <default_sched.h>

// HRRN (highest response ratio next): non-preemptive.
// R = (waiting_time + estimated_service_time) / estimated_service_time.
// Ratios are compared by integer cross multiplication to avoid floating point.
static void hrrn_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
}

static void hrrn_enqueue(struct run_queue *rq, struct proc_struct *proc)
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

static void hrrn_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
    sched_ready_finish(proc, rq->sched_clock);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static uint64_t hrrn_wait_ticks(struct run_queue *rq, struct proc_struct *proc)
{
    uint64_t now = rq->sched_clock;
    uint64_t wait = proc->sched_wait_total;
    if (now >= proc->sched_ready_since)
    {
        wait += now - proc->sched_ready_since;
    }
    return wait;
}

static struct proc_struct *hrrn_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *it;
    for (it = list_next(&rq->run_list); it != &rq->run_list; it = list_next(it))
    {
        struct proc_struct *p = le2proc(it, run_link);
        if (best == NULL)
        {
            best = p;
            continue;
        }
        uint64_t p_wait = hrrn_wait_ticks(rq, p);
        uint64_t b_wait = hrrn_wait_ticks(rq, best);
        uint64_t p_service = p->sched_estimate > 0 ? p->sched_estimate : 1;
        uint64_t b_service = best->sched_estimate > 0 ? best->sched_estimate : 1;
        // (p_wait + p_service) / p_service > (b_wait + b_service) / b_service
        // <=> (p_wait + p_service) * b_service > (b_wait + b_service) * p_service
        if ((p_wait + p_service) * b_service > (b_wait + b_service) * p_service)
        {
            best = p;
        }
    }
    return best;
}

static void hrrn_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // Non-preemptive scheduler.
    (void)rq;
    (void)proc;
}

struct sched_class hrrn_sched_class = {
    .name = "HRRN",
    .init = hrrn_init,
    .enqueue = hrrn_enqueue,
    .dequeue = hrrn_dequeue,
    .pick_next = hrrn_pick_next,
    .proc_tick = hrrn_proc_tick,
    .on_tick = NULL,
};
