#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <stdio.h>
#include <assert.h>
#include <default_sched.h>
#include <clock.h>

#ifndef SCHED
#define SCHED 8
#endif

#if SCHED == 1
#define SELECTED_SCHED (&fifo_sched_class)
#elif SCHED == 2
#define SELECTED_SCHED (&sjf_sched_class)
#elif SCHED == 3
#define SELECTED_SCHED (&srtf_sched_class)
#elif SCHED == 4
#define SELECTED_SCHED (&priority_sched_class)
#elif SCHED == 5
#define SELECTED_SCHED (&hrrn_sched_class)
#elif SCHED == 6
#define SELECTED_SCHED (&mlfq_sched_class)
#elif SCHED == 7
#define SELECTED_SCHED (&default_sched_class)
#else
#define SELECTED_SCHED (&stride_sched_class)
#endif

// the list of timer
static list_entry_t timer_list;

static struct sched_class *sched_class;

static struct run_queue *rq;

//lab6 challenge1 2510725: unified scheduler statistics (reset by test programs)
struct sched_stats
{
    uint64_t total_ticks;
    uint64_t busy_ticks;
    uint64_t context_switches;
    uint64_t completed;
    uint64_t wait_sum;
    uint64_t turnaround_sum;
    uint64_t response_sum;
    uint64_t cpu_sum;
    uint64_t cpu_sq_sum;
    uint64_t cpu_min;
    uint64_t cpu_max;
};

static struct sched_stats stats;

uint64_t sched_now(void)
{
    return rq != NULL ? rq->sched_clock : 0;
}

void sched_stats_reset(void)
{
    stats.total_ticks = 0;
    stats.busy_ticks = 0;
    stats.context_switches = 0;
    stats.completed = 0;
    stats.wait_sum = 0;
    stats.turnaround_sum = 0;
    stats.response_sum = 0;
    stats.cpu_sum = 0;
    stats.cpu_sq_sum = 0;
    stats.cpu_min = ~(uint64_t)0;
    stats.cpu_max = 0;
}

int sched_get_stat(int which)
{
    uint64_t value = 0;
    switch (which)
    {
        case SCHED_STAT_TICKS:       value = stats.total_ticks; break;
        case SCHED_STAT_BUSY_TICKS:  value = stats.busy_ticks; break;
        case SCHED_STAT_CONTEXT_SW:  value = stats.context_switches; break;
        case SCHED_STAT_COMPLETED:   value = stats.completed; break;
        case SCHED_STAT_WAIT_SUM:    value = stats.wait_sum; break;
        case SCHED_STAT_TURNAROUND:  value = stats.turnaround_sum; break;
        case SCHED_STAT_RESPONSE:    value = stats.response_sum; break;
        case SCHED_STAT_CPU_SUM:     value = stats.cpu_sum; break;
        case SCHED_STAT_CPU_SQ_SUM:  value = stats.cpu_sq_sum; break;
        case SCHED_STAT_CPU_MIN:
            value = stats.completed > 0 ? stats.cpu_min : 0;
            break;
        case SCHED_STAT_CPU_MAX:
            value = stats.completed > 0 ? stats.cpu_max : 0;
            break;
        default: break;
    }
    return (int)value;
}

void sched_set_estimate(uint32_t estimate)
{
    if (current == NULL)
    {
        return;
    }
    if (estimate == 0)
    {
        estimate = 1;
    }
    current->sched_estimate = estimate;
    current->sched_remaining = estimate;
}

void sched_ready_start(struct proc_struct *proc, uint64_t now)
{
    proc->sched_ready_since = now;
}

void sched_ready_finish(struct proc_struct *proc, uint64_t now)
{
    if (now >= proc->sched_ready_since)
    {
        proc->sched_wait_total += now - proc->sched_ready_since;
    }
}

void sched_note_switch(void)
{
    stats.context_switches++;
}

void sched_note_pick(struct proc_struct *proc)
{
    if (proc == NULL || proc->pid <= 1 || proc->mm == NULL || proc->sched_started)
    {
        return;
    }
    proc->sched_started = 1;
    uint64_t now = sched_now();
    proc->sched_response_time = now >= proc->sched_arrival ? now - proc->sched_arrival : 0;
}

void sched_note_exit(struct proc_struct *proc)
{
    // Callers must invoke this before the process's mm is released.
    uint64_t now = sched_now();
    uint64_t turnaround = now >= proc->sched_arrival ? now - proc->sched_arrival : 0;
    if (!proc->sched_started)
    {
        proc->sched_started = 1;
        proc->sched_response_time = turnaround;
    }

    stats.completed++;
    stats.wait_sum += proc->sched_wait_total;
    stats.turnaround_sum += turnaround;
    stats.response_sum += proc->sched_response_time;
    stats.cpu_sum += proc->sched_cpu_used;
    stats.cpu_sq_sum += proc->sched_cpu_used * proc->sched_cpu_used;
    if (proc->sched_cpu_used < stats.cpu_min)
    {
        stats.cpu_min = proc->sched_cpu_used;
    }
    if (proc->sched_cpu_used > stats.cpu_max)
    {
        stats.cpu_max = proc->sched_cpu_used;
    }
}

static inline void
sched_class_enqueue(struct proc_struct *proc)
{
    if (proc != idleproc)
    {
        sched_class->enqueue(rq, proc);
    }
}

static inline void
sched_class_dequeue(struct proc_struct *proc)
{
    sched_class->dequeue(rq, proc);
}

static inline struct proc_struct *
sched_class_pick_next(void)
{
    return sched_class->pick_next(rq);
}

void sched_class_proc_tick(struct proc_struct *proc)
{
    rq->sched_clock++;

    if (proc != idleproc)
    {
        sched_class->proc_tick(rq, proc);
        //lab6 challenge1 2510725: per-process CPU utilization accounting
        if (proc->pid > 1 && proc->mm != NULL)
        {
            stats.total_ticks++;
            stats.busy_ticks++;
            proc->sched_cpu_used++;
        }
        else
        {
            stats.total_ticks++;
        }
    }
    else
    {
        proc->need_resched = 1;
        stats.total_ticks++;
    }

    if (sched_class->on_tick != NULL)
    {
        sched_class->on_tick(rq, proc);
    }
}

static struct run_queue __rq;

void sched_init(void)
{
    int i;
    list_init(&timer_list);

    sched_class = SELECTED_SCHED;

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->sched_clock = 0;
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    list_init(&rq->run_list);
    for (i = 0; i < MLFQ_LEVELS; i++)
    {
        list_init(&rq->mlfq_queue[i]);
    }
    sched_stats_reset();
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}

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
            if (proc != current)
            {
                sched_class_enqueue(proc);
            }
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}

//lab4 function3: schedule
// schedule - 从运行队列选择下一个进程并切换
void
schedule(void)
{
    bool intr_flag;
    struct proc_struct *next = NULL;
    local_intr_save(intr_flag);
    {
        current->need_resched = 0;
        if (current->state == PROC_RUNNABLE)
        {
            sched_class_enqueue(current);
        }
        if ((next = sched_class_pick_next()) != NULL)
        {
            sched_class_dequeue(next);
        }
        if (next == NULL)
        {
            next = idleproc;
        }
        sched_note_pick(next);
        next->runs++;
        if (next != current)
        {
            proc_run(next);
        }
    }
    local_intr_restore(intr_flag);
}
