//lab6 challenge1 2510725
#include <ulib.h>
#include <stdio.h>
#include <string.h>

// One scheduler tick is 10 ms in this kernel.  WORK_PER_TICK is calibrated so
// that cpu_burn(ticks) keeps the CPU busy for approximately "ticks" ticks.
#ifndef WORK_PER_TICK
#define WORK_PER_TICK 6000000UL
#endif

// Keep in sync with kern/schedule/sched.h
#define STAT_TICKS        0
#define STAT_BUSY_TICKS   1
#define STAT_CONTEXT_SW   2
#define STAT_COMPLETED    3
#define STAT_WAIT_SUM     4
#define STAT_TURNAROUND   5
#define STAT_RESPONSE     6
#define STAT_CPU_SUM      7
#define STAT_CPU_SQ_SUM   8
#define STAT_CPU_MIN      9
#define STAT_CPU_MAX      10

static volatile unsigned long work_sink;

static void cpu_burn(uint32_t estimate_ticks)
{
    unsigned long total = (unsigned long)estimate_ticks * WORK_PER_TICK;
    volatile unsigned long acc = 0;
    unsigned long i;
    for (i = 0; i < total; i++)
    {
        acc += ((i ^ (i >> 3)) * 3UL) + 1;
    }
    work_sink = acc;
}

static void busy_wait_ms(unsigned int ms)
{
    unsigned int start = gettime_msec();
    volatile unsigned long acc = 0;
    while (gettime_msec() - start < ms)
    {
        unsigned long i;
        for (i = 0; i < 1000; i++)
        {
            acc += i;
        }
    }
    work_sink = acc;
}

static void child_cpu(uint32_t ticks, int priority, int set_priority)
{
    if (set_priority)
    {
        lab6_setpriority(priority);
    }
    cpu_burn(ticks);
    exit(0);
}

static void report(const char *scenario, unsigned int low_turnaround_ms)
{
    int completed = sched_stat(STAT_COMPLETED);
    int total = sched_stat(STAT_TICKS);
    int busy = sched_stat(STAT_BUSY_TICKS);
    int ctx = sched_stat(STAT_CONTEXT_SW);
    int wait_sum = sched_stat(STAT_WAIT_SUM);
    int turn_sum = sched_stat(STAT_TURNAROUND);
    int resp_sum = sched_stat(STAT_RESPONSE);
    int cpu_sum = sched_stat(STAT_CPU_SUM);
    int cpu_sq = sched_stat(STAT_CPU_SQ_SUM);
    int cpu_min = sched_stat(STAT_CPU_MIN);
    int cpu_max = sched_stat(STAT_CPU_MAX);
    cprintf("RESULT scenario=%s completed=%d total_ticks=%d busy_ticks=%d "
            "context_switches=%d wait_sum=%d turnaround_sum=%d response_sum=%d "
            "cpu_sum=%d cpu_sq_sum=%d cpu_min=%d cpu_max=%d low_turnaround_ms=%d\n",
            scenario, completed, total, busy, ctx, wait_sum, turn_sum, resp_sum,
            cpu_sum, cpu_sq, cpu_min, cpu_max, (int)low_turnaround_ms);
}

// Scenario 1: several CPU-bound processes with the same estimated workload.
static void scenario_equal_cpu(void)
{
    int i, pid[4];
    sched_stats_reset();
    for (i = 0; i < 4; i++)
    {
        sched_set_estimate(12);
        pid[i] = fork();
        if (pid[i] == 0)
        {
            child_cpu(12, 0, 0);
        }
    }
    for (i = 0; i < 4; i++)
    {
        if (pid[i] > 0)
        {
            waitpid(pid[i], NULL);
        }
    }
    report("equal_cpu", 0);
}

// Scenario 2: mixed long and short jobs.
static void scenario_long_short(void)
{
    static const uint32_t ticks[4] = {24, 6, 18, 9};
    int i, pid[4];
    sched_stats_reset();
    for (i = 0; i < 4; i++)
    {
        sched_set_estimate(ticks[i]);
        pid[i] = fork();
        if (pid[i] == 0)
        {
            child_cpu(ticks[i], 0, 0);
        }
    }
    for (i = 0; i < 4; i++)
    {
        if (pid[i] > 0)
        {
            waitpid(pid[i], NULL);
        }
    }
    report("long_short", 0);
}

// Scenario 3: processes arriving at different times.
static void scenario_arrival_times(void)
{
    static const uint32_t ticks[3] = {12, 6, 9};
    int i, pid[3];
    sched_stats_reset();
    for (i = 0; i < 3; i++)
    {
        sched_set_estimate(ticks[i]);
        pid[i] = fork();
        if (pid[i] == 0)
        {
            child_cpu(ticks[i], 0, 0);
        }
        if (i < 2)
        {
            busy_wait_ms(50);
        }
    }
    for (i = 0; i < 3; i++)
    {
        if (pid[i] > 0)
        {
            waitpid(pid[i], NULL);
        }
    }
    report("arrival_times", 0);
}

// Scenario 4: processes with priorities 1, 2, 3, 4, 5.
static void scenario_priority(void)
{
    int i, pid[5];
    sched_stats_reset();
    for (i = 0; i < 5; i++)
    {
        uint32_t pr = (uint32_t)(i + 1);
        lab6_setpriority(pr);
        sched_set_estimate(12);
        pid[i] = fork();
        if (pid[i] == 0)
        {
            child_cpu(12, (int)pr, 1);
        }
    }
    lab6_setpriority(1);
    for (i = 0; i < 5; i++)
    {
        if (pid[i] > 0)
        {
            waitpid(pid[i], NULL);
        }
    }
    report("priority", 0);
}

// Scenario 5: CPU-bound processes mixed with an interactive/yielding process.
static void scenario_mixed_io(void)
{
    int pid[3];
    int i, r;
    sched_stats_reset();

    for (i = 0; i < 2; i++)
    {
        sched_set_estimate(30);
        pid[i] = fork();
        if (pid[i] == 0)
        {
            child_cpu(30, 0, 0);
        }
    }

    sched_set_estimate(8);
    pid[2] = fork();
    if (pid[2] == 0)
    {
        for (r = 0; r < 8; r++)
        {
            cpu_burn(1);
            yield();
        }
        exit(0);
    }

    for (i = 0; i < 3; i++)
    {
        if (pid[i] > 0)
        {
            waitpid(pid[i], NULL);
        }
    }
    report("mixed_io", 0);
}

// Scenario 6: low-priority process alongside higher-priority CPU-bound jobs.
static void scenario_starvation(void)
{
    int low_pid, high_pid[3];
    int i;
    unsigned int start;
    int status = 0;
    unsigned int low_ms;

    sched_stats_reset();
    start = gettime_msec();

    lab6_setpriority(1);
    sched_set_estimate(50);
    low_pid = fork();
    if (low_pid == 0)
    {
        child_cpu(50, 1, 1);
    }

    for (i = 0; i < 3; i++)
    {
        lab6_setpriority(5);
        sched_set_estimate(12);
        high_pid[i] = fork();
        if (high_pid[i] == 0)
        {
            child_cpu(12, 5, 1);
        }
    }
    lab6_setpriority(1);

    if (low_pid > 0)
    {
        waitpid(low_pid, &status);
    }
    low_ms = gettime_msec() - start;
    for (i = 0; i < 3; i++)
    {
        if (high_pid[i] > 0)
        {
            waitpid(high_pid[i], NULL);
        }
    }
    report("starvation", low_ms);
}

int main(void)
{
    cprintf("schedbench start\n");
    scenario_equal_cpu();
    scenario_long_short();
    scenario_arrival_times();
    scenario_priority();
    scenario_mixed_io();
    scenario_starvation();
    cprintf("schedbench done\n");
    return 0;
}
