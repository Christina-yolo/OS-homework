# lab6实验报告

# 实验报告

## 实验基本信息

|项目|内容|
|---|---|
|**实验名称**|Lab 6:进程调度|
|**小组成员**|2510820\-侯思佳、2510725\-杨欣媛、2514207\-姜雨涵|
|**完成日期**|2026\-12\-24|

### 小组分工

练习分工

|成员|负责的练习/模块|
|---|---|
|2510820\-侯思佳|功能模块一：调度器框架准备、代码更新与理解<br>任务一：更新进程控制块初始化<br>任务二：更新时钟中断处理<br>任务三：理解调度器框架的实现|
|2510725\-杨欣媛|功能模块三：Stride Scheduling 调度算法<br>Challenge 1：实现其他基本调度算法|
|2514207\-姜雨涵|功能模块二：Round Robin 调度算法|

实验报告分工

|成员|负责的练习/模块|
|---|---|
|2510820\-侯思佳|实验目的<br>功能模块一：调度器框架准备、代码更新与理解<br>任务一：更新进程控制块初始化<br>任务二：更新时钟中断处理<br>任务三：理解调度器框架的实现|
|2510725\-杨欣媛|功能模块三：Stride Scheduling 调度算法<br>Challenge 1：实现其他基本调度算法<br>实验整体逻辑分析|
|2514207\-姜雨涵|功能模块二：Round Robin 调度算法<br>实验收获与总结|



---

## 一、实验目的

本实验的主要目的是：

1. 理解操作系统的调度管理机制

2. 熟悉 ucore 的系统调度器框架，实现缺省的Round\-Robin 调度算法

3. 基于调度器框架实现一个\(Stride Scheduling\)调度算法来替换缺省的调度算法

---

## 二、实验环境

你们使用的 AI 工具

|成员|AI 编程工具|底层模型|备注|
|---|---|---|---|
|2510820\-侯思佳|Claude Code（VS Code）|DeepSeek\-V4\-Flash||
|2510725\-杨欣媛|Codex（VS Code插件）|GPT\-6\.3 Astra||
|2514207\-姜雨涵|Codex|GPT\-6\.3 Astra||

---

## 三、实验整体逻辑分析

### 2\.1 本章节的逻辑主线

本章实验围绕 “操作系统进程调度” 这一核心主题展开。在 Lab4 和 Lab5 中，ucore 已经初步实现了进程控制块、内核线程创建、用户进程、系统调用、进程退出与等待等基础能力，但此时系统只是让唯一可运行的进程运行，还没有解决“当多个进程同时处于可运行状态时，CPU 应该分配给谁”的问题。

因此，Lab6 要解决的核心问题是：在内核已有进程管理机制的基础上，建立统一的调度器框架，让内核能够按照不同的调度策略选择就绪进程、分配 CPU 时间，并借助时钟中断实现抢占与时间片轮转。

整个章节的逻辑主线可以概括为：

1. 先分析进程状态变化和进程切换过程，明确调度发生的时机；

2. 设计调度器框架，将“什么时候调度”的通用机制与“选择哪个进程”的具体策略分离；

3. 扩展进程控制块和运行队列，为调度算法保存必要状态；

4. 在时钟中断中接入调度器的 tick 处理，使时间片和抢占机制能够工作；

5. 先实现基础的 RR（Round\-Robin）调度器，验证整个调度框架；

6. 再实现基于优先级的 Stride 调度器，通过优先队列实现按优先级比例分配 CPU 时间；

7. 在此基础上进一步完成 Challenge1，实现 FIFO、SJF、SRTF、Priority、HRRN、MLFQ 等调度算法，并通过统一统计接口和自动化测试比较不同调度策略的性能。

在实现过程中，RR 和 Stride 调度器均通过 `struct sched_class` 的 `init`、`enqueue`、`dequeue`、`pick_next`、`proc_tick` 五个接口接入内核调度框架，通用调度流程不需要为每种算法重复修改。Stride 调度器使用斜堆（skew heap）作为优先队列，并通过带符号差值比较处理 `uint32_t` stride 溢出的问题。

本章最终形成的是一个可扩展的调度系统：既实现了实验要求的基础 RR 与 Stride 调度算法，也通过 `sched_class` 框架扩展实现了六种 Challenge1 调度算法，并加入统一的调度统计机制，能够对不同算法的平均等待时间、平均周转时间、平均响应时间、CPU 利用率、吞吐量、上下文切换次数和公平性进行定量比较。

### 2\.2 功能的逐步实现

1. **梳理进程状态与调度时机**
    本章从进程状态转换入手，分析 `PROC_UNINIT`、`PROC_RUNNABLE`、`PROC_SLEEPING`、`PROC_ZOMBIE` 之间的关系，明确进程何时进入或离开就绪队列，以及主动让出 CPU 和被时钟中断、系统调用打断这两类调度触发方式。调度器的所有操作都建立在对这些状态和时机理解的基础上。

2. **扩展进程控制块与运行队列**
    在 `proc_struct` 中增加 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority` 等调度字段，并在 `alloc_proc()` 中初始化；在 `run_queue` 中维护就绪链表、进程数和最大时间片。只有先准备好这些保存调度状态的数据结构，后面的时间片管理和各类调度算法才有操作对象。

3. **在时钟中断中接入调度 tick**
    在 `trap.c` 的时钟中断处理中调用 `sched_class_proc_tick(current)`，由调度器递减当前进程时间片并在时间片耗尽时设置 `need_resched`，同时保留每 100 ticks 输出 `100 ticks`。有了数据结构和时钟驱动，调度器才能在进程不主动让出 CPU 的情况下实现被动抢占。

4. **实现 RR 调度器**
    在 `default_sched.c` 中实现 `RR_init/enqueue/dequeue/pick_next/proc_tick`，完成队尾入队、队首选取和时间片耗尽的重新调度。RR 逻辑最简洁，适合作为第一个实现的调度器，用来验证 `sched_class` 五个接口与 `schedule()`、`wakeup_proc()` 和时钟中断的协作是否正确，也为后续调度器提供接口参考。

5. **实现 Stride 调度器**
    在 `default_sched_stride.c` 中使用 `skew_heap` 优先队列组织就绪进程，选择 stride 最小的进程执行，并按 `BIG_STRIDE / lab6_priority` 增加其 stride；比较 stride 时使用带符号差值处理 32 位溢出，取 `BIG_STRIDE = 0x7FFFFFFF`。Stride 与 RR 使用同一套调度器接口，在 RR 的流程已经验证之后再实现，可以把重点放在优先级比例分配和斜堆操作上。

6. **接入优先级设置与用户测试**
    实现 `lab6_set_priority()` 并通过 `SYS_lab6_set_priority` 向用户态提供设置优先级的接口，结合 `user/priority.c` 创建不同优先级的进程，验证 Stride 调度器是否按优先级比例分配 CPU 时间。优先级只有在用户进程实际设置并运行后才能体现出来，这一步同时检验了之前初始化的优先级字段和 stride 计算是否正确。

7. **完成 Challenge1 扩展算法与性能测试**
    在 `kern/schedule/` 下分别实现 FIFO、SJF、SRTF、Priority、HRRN、MLFQ 六个独立的调度类，通过 `Makefile` 的 `SCHED` 参数切换算法，默认保持 Stride；同时增加统一调度统计系统调用、`user/schedbench.c` 测试程序和 `tools/sched_bench.sh` 自动化脚本，采集并比较各算法的等待时间、周转时间、响应时间、CPU 利用率、吞吐量、上下文切换次数和公平性。由于前面已经抽象出了 `sched_class` 框架，新增算法只需要实现对应接口，不会影响已有的 RR 和 Stride 功能。

8. **修复内核结束流程并回归验证**
    修复 `init_main()` 末尾无限循环导致内核无法正常结束的问题，使评分流程能够自动完成；最后在默认 Stride 配置下执行 `make clean && make && make grade`，验证原有 Lab6 功能全部正常，回归得分为 `50/50`。

---

## 四、实验内容与实现

### 功能模块一：调度器框架准备、代码更新与理解

**负责人：2510820\-侯思佳**

#### 模块功能描述

##### 任务一：更新进程控制块初始化

**需要实现/修改的函数：**

```Markdown
static struct proc_struct *alloc_proc(void); (kern/process/proc.c)
```

**功能说明：**

- 该模块负责完成 Lab6 新增调度相关字段的初始化，为进程接入调度器框架做好准备。

- 主要处理新建进程控制块时调度字段尚未初始化的问题，包括运行队列指针、运行队列链表节点、时间片、Stride 调度节点、Stride 值以及进程优先级等字段。

- 该模块与进程管理和调度器框架密切相关。进程创建时由 `alloc_proc()` 完成相关字段初始化，后续进程进入运行队列时，调度器可以使用这些字段维护进程状态，避免因未初始化的数据导致链表或斜堆操作异常。

##### 任务二：更新时钟中断处理

**需要实现/修改的函数：**

```C
void interrupt_handler(struct trapframe *tf); (kern/trap/trap.c)
```

**功能说明：**

- 该模块负责将时钟中断与 Lab6 调度器框架连接起来，使调度器能够通过时钟节拍管理进程时间片，实现后续的时间片轮转和抢占式调度。

- 主要处理时钟中断发生后的下一次时钟事件设置、全局时钟计数更新，以及当前进程的调度节拍处理。

- 该模块通过调用 `sched_class_proc_tick(current)` 将时钟节拍交给当前调度类处理，使具体调度算法能够根据时间片情况更新进程的调度状态，并在必要时设置 `need_resched` 标志。

##### 任务三：理解调度器框架的实现

###### 1\.调度类结构体分析

Lab6 在 sched\.h:17 定义了调度类：

```C
struct sched_class {const char *name;                                                  // 调度类名称void (*init)(struct run_queue *rq);                                // 初始化运行队列void (*enqueue)(struct run_queue *rq, struct proc_struct *proc);   // 进程入队void (*dequeue)(struct run_queue *rq, struct proc_struct *proc);   // 进程出队struct proc_struct *(*pick_next)(struct run_queue *rq);            // 选择下一个进程void (*proc_tick)(struct run_queue *rq, struct proc_struct *proc); // 时钟节拍处理};
```

各函数指针的作用与调用时机：

**解耦思想**：通用调度框架（`sched.c`）只负责“何时入队、何时出队、何时选择、何时切换”，具体“按什么规则选择”由 `sched_class` 的函数指针决定。框架通过指针间接调用，不关心 RR 用链表还是 Stride 用斜堆；新增算法只需提供一个新的 `struct sched_class` 实例，无需改动框架和中断处理代码。

###### 2\.运行队列结构体分析

**Lab5**：sched\.h 中只有 `schedule()`、`wakeup_proc()` 的声明，**没有 ****`struct run_queue`**。调度器直接扫描全局进程链表 `proc_list`，找到后面的第一个 `PROC_RUNNABLE` 进程运行，属于简单的 FIFO 轮转，没有显式运行队列、进程计数和时间片管理。

**Lab6**：sched\.h:40 新增：

```C
struct run_queue {
    list_entry_t run_list;             // RR：就绪进程双向链表unsigned int proc_num;             // 队列中进程数int max_time_slice;                // 最大时间片（MAX_TIME_SLICE = 5）
    skew_heap_entry_t *lab6_run_pool;  // Stride：斜堆根节点};
```

两类算法共用同一个 `run_queue`，但只使用各自需要的字段；任一时刻只有一个调度类处于激活状态，因此不会冲突。

###### 3\.调度器框架函数分析

- sched\_init\(\)：初始化内部链表，绑定具体算法 `sched_class = &default_sched_class`，令全局 `rq = &__rq`，设置 `rq->max_time_slice = MAX_TIME_SLICE`，最后调用 `sched_class->init(rq)` 初始化算法内部结构，并打印调度类名。

- wakeup\_proc\(\)：在关中断保护下唤醒进程。若进程状态不是 `PROC_RUNNABLE`，则置为 `PROC_RUNNABLE`、清 `wait_state`，且当 `proc != current` 时调用 `sched_class_enqueue(proc)` 入队；若已是 RUNNABLE 则警告。调用来源包括 `do_fork()` 创建子进程、`do_wait()`/`do_kill()` 唤醒父进程等。

- schedule\(\)：关中断后完成一次调度：

    1. 清 `current->need_resched`；

    2. 若当前进程仍为 RUNNABLE，先 `sched_class_enqueue(current)` 放回队列；

    3. `next = sched_class_pick_next()` 选进程；

    4. 选中后 `sched_class_dequeue(next)` 出队；

    5. 无就绪进程则选 `idleproc`；

    6. `next->runs++`；

    7. `next != current` 时调用 `proc_run(next)` 真正切换。

- proc\_run\(\)：断言目标进程 RUNNABLE，关中断后 `current = next`，切换页表根 `lsatp(next->pgdir)` 并 `flush_tlb()`，再用 `switch_to(&prev->context, &next->context)` 保存旧现场、恢复新现场。首次运行的进程从 `forkret` 进入，最终 `sret` 返回用户态。

###### 4\.调度类初始化流程

内核启动路径（init\.c）：

```Plain Text
entry.S → kern_init()
  → cons_init / dtb_init / pmm_init / pic_init / idt_init / vmm_init
  → sched_init()      // 绑定并初始化调度类
  → proc_init()       // 创建 idleproc 和 initproc
  → clock_init() / intr_enable()
  → cpu_idle()
```

关联建立过程：

1. `default_sched.c` 中定义 `struct sched_class default_sched_class`，其成员指向 RR 算法的 `init/enqueue/dequeue/pick_next/proc_tick`；`stride_sched_class` 在 default\_sched\.h 中声明。

2. `sched_init()` 执行 `sched_class = &default_sched_class`，把通用框架的全局指针指向具体算法，随后 `sched_class->init(rq)` 完成算法侧初始化。

3. `proc_init()` 中 `kernel_thread()` 创建 initproc 后调用 `wakeup_proc()`，后者通过 `sched_class_enqueue()` 使用同一个调度类，框架与算法由此贯通。

###### 5\.进程调度流程

```Plain Text
[时钟中断 IRQ_S_TIMER]
        │
        ▼
trapentry.S: SAVE_ALL 构造 trapframe
        │
        ▼
trap(tf) → trap_dispatch() → interrupt_handler(tf)
        │
        ├─ clock_set_next_event()      // 保证时钟中断持续
        ├─ ticks++                     // 更新系统时钟计数
        └─ sched_class_proc_tick(current)
                │
                ▼
     default_sched_class->proc_tick(rq, current)
                │  time_slice--；减到 0 则 need_resched = 1
                ▼
trap() 返回前：if (!in_kernel && current->need_resched)
        │
        ▼
schedule()
  ├─ current->need_resched = 0
  ├─ if (current->state == PROC_RUNNABLE) sched_class_enqueue(current)
  ├─ next = sched_class_pick_next()
  ├─ if (next != NULL) sched_class_dequeue(next)
  ├─ if (next == NULL) next = idleproc
  ├─ next->runs++
  └─ if (next != current) proc_run(next)
            │
            ▼
     current = next; lsatp(next->pgdir); flush_tlb()
     switch_to(&prev->context, &next->context)
            │
            ▼
     旧进程在 switch_to 之后继续执行；
     新进程首次运行从 forkret → sret 进入用户态
```

关系说明：

- `proc_tick` 只负责“记账”（递减时间片并置 `need_resched`），**不切换进程**；

- `need_resched` 是中断处理与调度器之间的标志：中断处理只置位，真正的选择与切换推迟到 `trap()` 返回用户态前；

- 只有 `!in_kernel`（返回用户态）时才检查 `need_resched`，内核态时钟中断不会在此处抢占；

- 就绪进程通过 `wakeup_proc()` 入队；`do_wait()` 主动睡眠、`do_exit()` 变为僵尸时状态已不是 RUNNABLE，`schedule()` 不会再把它们放回队列。

###### 6\.调度算法切换机制

以新增 Stride 调度为例，需要实现/修改的内容：

1. **实现五个接口**（`default_sched_stride.c`）：`stride_init`、`stride_enqueue`、`stride_dequeue`、`stride_pick_next`、`stride_proc_tick`；

2. **导出调度类实例**：

```C
struct sched_class stride_sched_class = {.name = "stride_scheduler",.init = stride_init, .enqueue = stride_enqueue,.dequeue = stride_dequeue, .pick_next = stride_pick_next,.proc_tick = stride_proc_tick,};
```

1. **使用斜堆**：`enqueue` 用 `skew_heap_insert(&rq->lab6_run_pool, &proc->lab6_run_pool, cmp)`（`cmp` 比较 `lab6_stride`），`dequeue` 用 `skew_heap_remove`，`pick_next` 取堆顶并更新 `lab6_stride += BIG_STRIDE / lab6_priority`；

2. **共用字段**：`proc->lab6_run_pool/lab6_stride/lab6_priority` 已在 `alloc_proc()` 中初始化，无需改 `proc.c`；

3. **切换调度类**：把 `sched_init()` 中 `sched_class = &default_sched_class;` 改为 `&stride_sched_class`（或按编译/运行配置选择）即可。

切换时**不需要**修改 `wakeup_proc()`、`schedule()`、`proc_run()`、`interrupt_handler()` 等框架代码：它们只通过 `sched_class` 的函数指针工作。这正是调度框架解耦设计的意义——机制（入队/出队/选择/切换流程）固定，策略（RR 或 Stride）可替换。

#### 最终spec

以下是经过迭代优化后，最终成功实现该功能的spec：

```C++
一、任务目标
在已有 Lab2–Lab5 实验基础上，进一步完善进程控制块初始化和时钟中断处理，为后续进程调度功能提供支持。
二、具体要求
1. 更新进程控制块初始化函数：
   static struct proc_struct *alloc_proc(void);（kern/process/proc.c）
   完成 Lab6 新增调度相关字段的初始化，保证进程控制块各字段处于正确的初始状态。
2. 更新时钟中断处理函数：
   void interrupt_handler(struct trapframe *tf);（kern/trap/trap.c）
   完成时钟中断处理，包括设置下一次时钟事件、更新时钟计数，并调用调度类接口处理当前进程的时钟节拍。
3. 理解调度器框架：
   分析 struct sched_class 和 struct run_queue 的结构与作用，理解 sched_init()、wakeup_proc()、schedule() 等函数的功能及调用关系。
4. 理解进程调度流程：
   分析时钟中断、proc_tick、need_resched 与 schedule() 之间的关系，理解 RR 和 Stride 调度算法的基本原理及切换机制。
三、实现限制
1. 基于当前项目代码进行修改，保留 Lab2–Lab5 已有功能。
2. 仅修改 proc.c 中的 alloc_proc() 和 trap.c 中的 interrupt_handler()。
3. 不修改进程控制块结构定义、调度器框架及其他已有模块。
4. 本模块不实现 RR 和 Stride 调度算法。
四、验证要求
完成代码更新后，按照项目现有构建方式进行编译，并在条件允许时通过 QEMU 进行运行测试，检查进程初始化、时钟中断及调度器相关功能，记录实际测试结果。
```

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

```C++
Lab6 功能模块一：调度器框架准备、代码更新与理解
一、任务目标
基于当前 ucore RISC-V 操作系统实验项目，完成 Lab6 功能模块一：调度器框架准备、代码更新与理解。
本次任务的核心是完成以下两个函数的 Lab6 更新：
static struct proc_struct *alloc_proc(void);  // kern/process/proc.c
 
void interrupt_handler(struct trapframe *tf); // kern/trap/trap.c
本次任务主要包括两个部分：
更新 alloc_proc()，初始化 Lab6 新增的调度相关进程控制块字段。
更新 interrupt_handler()，使时钟中断能够通过统一调度接口向当前调度类传递时钟节拍。
本次只实现功能模块一，不实现功能模块二的 Round Robin 调度算法，不实现功能模块三的 Stride Scheduling 调度算法，也不提前修改调度算法的具体实现。
特别注意：本次实验建立在 Lab2、Lab3、Lab4 和 Lab5 已经完成的基础上。必须保留此前实验的所有功能，不允许为了完成 Lab6 而删除或重写前序实验代码。
二、检查项目并阅读源代码
修改代码之前，必须先检查项目目录、Git 修改状态，并阅读当前项目的实际源代码。不能直接套用其他版本 ucore 的实现。
1. 进程管理相关
重点阅读：
kern/process/proc.h
kern/process/proc.c
确认：
struct proc_struct 的完整定义。
alloc_proc() 当前的完整实现。
Lab6 新增的进程控制块字段及其实际类型。
run_queue 结构体的定义及其声明位置。
list_entry_t 和 skew_heap_entry_t 的实际定义。
proc_init()、do_fork()、wakeup_proc() 等函数如何创建和唤醒进程。
前序实验中 alloc_proc() 已经完成了哪些字段的初始化。
重点确认以下 Lab6 新增字段：
struct run_queue *rq;
list_entry_t run_link;
int time_slice;
 
skew_heap_entry_t lab6_run_pool;
uint32_t lab6_stride;
uint32_t lab6_priority;
同时确认 need_resched 等原有调度相关字段的初始化方式。
不要自行猜测字段类型、函数接口或宏定义，必须以当前项目实际代码为准。
2. 时钟中断相关
重点阅读：
kern/trap/trap.c
kern/trap/trap.h
kern/driver/clock.c
kern/driver/clock.h
kern/driver/intr.c
确认：
interrupt_handler() 当前的完整实现。
IRQ_S_TIMER 的定义。
clock_set_next_event() 的实际实现及调用方式。
ticks 时钟计数变量的定义和更新方式。
current 当前进程指针的定义及使用方式。
sched_class_proc_tick() 的函数声明和实际实现。
Lab3 中其他中断原因的处理逻辑。
时钟中断返回前是否存在统一的调度检查机制。
特别注意：不能只阅读实验手册中的示例代码，必须确认当前项目中相关函数的真实定义和调用关系。
注意：
如果发现前序实验代码缺失或存在明显问题，先指出具体文件和位置，不要擅自大范围修改。
三、实现函数
1. 更新 alloc_proc()
修改 kern/process/proc.c 中的：
static struct proc_struct *alloc_proc(void);
在保留前序实验初始化代码的基础上，完成 Lab6 新增调度字段的初始化。
实现要求：
将进程的运行队列指针 rq 初始化为 NULL。
使用 list_init() 初始化进程的运行队列链表节点 run_link。
将进程的时间片 time_slice 初始化为 0。
使用 skew_heap_init() 初始化进程的斜堆节点 lab6_run_pool。
将进程的 Stride 值 lab6_stride 初始化为 0。
将进程的优先级 lab6_priority 初始化为合适的默认值，通常为 1，但必须结合当前项目的 lab6_set_priority() 和 Stride 调度实现确认。
保留 need_resched 等原有字段的正确初始化。
不影响前序实验已经完成的其他进程控制块字段初始化。
注意事项：
必须按照当前项目 struct proc_struct 的实际字段定义进行初始化。
不允许遗漏任何 Lab6 新增的调度字段。
链表节点和斜堆节点必须使用对应的初始化函数，不能简单地依靠未定义的内存状态。
初始化时不能提前将进程加入运行队列。
不允许在 alloc_proc() 中直接初始化全局运行队列。
不允许修改进程控制块结构体来绕过初始化问题。
不允许删除或改写 Lab2、Lab3、Lab4、Lab5 已经完成的初始化代码。
2. 更新 interrupt_handler()
修改 kern/trap/trap.c 中的：
void interrupt_handler(struct trapframe *tf);
在保留 Lab3 原有中断处理逻辑的基础上，完成 Lab6 时钟中断处理更新。
实现要求：
保留原有中断原因的判断和处理逻辑。
在 IRQ_S_TIMER 分支中正确处理时钟中断。
调用 clock_set_next_event() 设置下一次时钟事件，保证时钟中断能够持续发生。
正确更新全局时钟计数变量 ticks。
在 current 有效时调用：
sched_class_proc_tick(current);
通过统一调度框架将时钟节拍交给当前调度类处理。
不在 interrupt_handler() 中直接实现 RR 或 Stride 的时间片处理逻辑。
不直接在时钟中断处理函数中实现具体的进程切换。
保留 Lab3 已有的其他异常和中断处理功能。
注意事项：
必须先确认 sched_class_proc_tick() 的实际函数声明和参数类型。
必须确认 current 在当前中断上下文中的有效性。
只有在当前进程有效时才调用调度类的节拍处理接口。
不能因为更新时钟中断而删除原有的 clock_set_next_event()。
不能遗漏时钟计数的更新。
不要在中断处理函数中直接操作 RR 或 Stride 的内部数据结构。
不要擅自修改 trapentry.S、SAVE_ALL、RESTORE_ALL 等已有汇编机制。
四、修改范围严格限制
只允许修改以下两个文件：
kern/process/proc.c
kern/trap/trap.c
其中：
kern/process/proc.c：只修改 alloc_proc() 中标有 //lab6 function1-1 YOUR CODE update alloc_proc 的位置。
kern/trap/trap.c：只修改 interrupt_handler() 中标有 //lab6 function1-2 YOUR CODE update interrupt_handler 的位置。
其他文件原则上只读检查，不主动修改。
特别注意：
不修改 kern/process/proc.h 中的结构体定义。
不修改 kern/schedule/sched.h 中的调度框架定义。
不修改 kern/schedule/sched.c 中的通用调度器实现。
不修改 kern/schedule/default_sched.c 中的 RR 算法实现。
不修改 kern/schedule/default_sched_stride.c 中的 Stride 算法实现。
不修改 kern/trap/trapentry.S。
不修改 Lab2、Lab3、Lab4、Lab5 已经完成的代码。
不修改 Makefile 和构建系统来绕过错误。
不删除原有代码和注释。
不进行与本任务无关的大范围重构。
如果检查后发现必须修改其他文件，应先说明具体原因、修改位置和必要性，不要擅自扩大修改范围。
五、编译与运行测试
1. 编译检查
先查看项目 Makefile 和当前项目的编译环境，确认正确的编译命令。
使用项目原有编译方式进行完整编译，例如：
make clean
make
具体命令以项目实际 Makefile 为准。
重点检查：
alloc_proc() 是否存在编译错误。
interrupt_handler() 是否存在编译错误。
调度相关字段是否与结构体定义一致。
list_init() 和 skew_heap_init() 是否正确使用。
sched_class_proc_tick() 是否正确声明和调用。
是否存在函数声明和定义不一致。
是否存在未定义符号。
是否存在前序实验代码引入的兼容性问题。
如果编译失败：
提供实际错误信息。
指出具体文件和行号。
分析错误原因。
在本任务允许的修改范围内修复。
修复后重新编译。
不允许虚构编译成功的结果。
2. QEMU 运行测试
如果编译成功，使用项目现有 QEMU 运行方式启动系统。
重点检查：
内核是否能够正常启动。
内存管理初始化是否正常。
进程管理初始化是否正常。
调度器是否能够正常初始化。
是否能够成功创建内核进程。
是否能够正常进入用户态。
时钟中断是否能够持续触发。
时钟计数是否正常更新。
sched_class_proc_tick() 是否能够正常调用。
是否能够正常执行进程切换。
原有 Lab5 用户程序是否仍然能够正常运行。
特别注意：
本次任务只更新调度器框架准备部分。如果 RR 或 Stride 算法尚未实现，不能将其运行问题归咎于 alloc_proc() 或 interrupt_handler()。
如果发现运行失败，应区分：
本次修改引入的问题。
前序实验遗留的问题。
RR 调度模块尚未完成造成的问题。
Stride 调度模块尚未完成造成的问题。
如果当前项目无法完整运行，可以先通过编译、启动日志和相关代码分析确认本模块的正确性，但不能虚构 QEMU 运行结果。
六、最终交付内容
完成后按照以下格式输出实验结果。
1. 实现的功能
分别说明：
alloc_proc()：实现思路、初始化字段及关键操作。
interrupt_handler()：实现思路、时钟中断处理流程及调度接口调用。
2. 修改的代码
必须实际修改代码文件，而不只是在聊天框中输出代码。
按照文件分别给出实际修改后的完整相关代码。
要求：
不要只提供伪代码。
不要只提供修改片段。
代码必须来自当前实际项目。
保留原有代码风格。
不得省略必要的函数声明、宏定义和相关上下文。
明确标注修改的位置。
不要修改本次任务范围以外的代码。
3. 编译检查结果
明确给出：
执行的编译命令。
是否编译成功。
如果失败，实际错误信息。
错误原因。
是否进行了修复。
修复后是否重新编译成功。
4. 运行测试结果
明确说明：
是否成功启动 QEMU。
是否成功完成内核初始化。
是否成功初始化调度器。
时钟中断是否正常触发。
ticks 是否正常更新。
是否成功调用 sched_class_proc_tick()。
是否能够正常进行进程切换。
是否存在前序实验或其他调度模块的依赖问题。
七、执行要求
必须先检查当前项目的实际代码，再开始修改。
必须保留 Lab2、Lab3、Lab4、Lab5 已完成的功能。
必须只修改本次任务要求的两个函数。
必须根据当前项目的真实结构体和函数接口编写代码。
必须实际修改项目中的代码文件。
必须进行完整编译检查。
条件允许时必须启动 QEMU 进行运行测试。
不允许编造编译结果、运行结果或测试结果。
对于不确定的实现细节，先阅读源代码并说明依据，不要凭空猜测。
本次只完成 Lab6 功能模块一，不提前实现 RR 和 Stride 调度算法。
最终目标是：在不破坏前序实验的基础上，正确完成 Lab6 进程控制块初始化和时钟中断处理更新，并能够准确理解 ucore 调度器框架的整体设计与运行机制。
```

---

### 功能模块二：Round Robin 调度算法

**负责人：2514207\-姜雨涵**

#### 模块功能描述

##### **需要实现/修改的函数：**

```C
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

##### 功能说明

1. 本模块主要负责实现 Round Robin（RR）时间片轮转调度算法，使多个可运行的进程能够轮流使用 CPU，避免某个进程长时间占用 CPU，导致其他进程无法获得运行机会。

2. 在具体实现中，使用双向循环链表维护运行队列。当新进程创建或睡眠进程被唤醒时，将其加入队尾。当正在运行的进程时间片耗尽时，如果该进程仍然处于可运行状态，就将其重新加入队尾，并选择队首进程运行。如果当前没有其他可运行进程，则由调度框架选择空闲进程运行。

3. 本模块与功能模块一提供的调度器框架相配合。模块一负责初始化进程的调度相关字段，并在时钟中断到来时调用调度接口。本模块则通过实现 `RR_init`、`RR_enqueue`、`RR_dequeue`、`RR_pick_next` 和 `RR_proc_tick` 五个函数，完成运行队列管理、进程选择和时间片更新，最后通过 `default_sched_class` 将 RR 调度算法接入统一的调度框架。

---

##### **操作手册中问题回答**

1. **比较一个在Lab5和Lab6中均存在但实现不同的函数，说明为什么需要这一改动，以及不修改可能产生的问题。**

这里选择比较两个实验中 `kern/schedule/sched.c` 文件里的 `schedule()` 函数。在 Lab5 中，`schedule()` 主要通过遍历全局进程链表 `proc_list` 来寻找下一个可以运行的进程，其核心代码如下。

```C
while ((le = list_next(le)) != &proc_list)
{
    struct proc_struct *p = le2proc(le, list_link);

    if (p->state == PROC_RUNNABLE)
    {
        next = p;
        break;
    }
}
```

由于全局进程链表中还包含处于睡眠等状态的进程，因此调度器需要逐个检查进程状态。例如，当前进程 A 后面依次是 B、C、D，其中 B 和 C 都处于睡眠状态，只有 D 可以运行，那么调度器就需要先检查 B 和 C，才能找到 D。

而在 Lab6 中，系统引入了独立的运行队列和调度类，`schedule()` 的主要逻辑变为：

```C
if (current->state == PROC_RUNNABLE)
{
    sched_class_enqueue(current);
}

if ((next = sched_class_pick_next()) != NULL)
{
    sched_class_dequeue(next);
}
```

在这种实现下，可以运行的进程会被单独组织在运行队列中。对于 RR 调度算法，只需要将当前仍然可以运行的进程加入队尾，再从队首取出下一个进程即可，选择进程的时间复杂度也从原来最坏情况下的 O\(n\) 降低到了 O\(1\)。

我认为这一改动更重要的意义在于实现了调度机制与调度策略的分离。Lab5 将进程选择逻辑直接写在 `schedule()` 中，而 Lab6 通过统一的调度接口调用具体的调度算法，使得后续切换到 Stride 等其他算法时，可以保留原有的调度框架。

如果不进行这一修改，即使已经实现了 RR 和 Stride 调度算法，`schedule()` 仍然会按照原来的方式遍历全局进程链表，导致新实现的调度算法无法真正参与进程选择，也就无法实现预期的调度效果。

---

2. **描述RR 调度模块如何实现各项调度接口，解释关键链表操作和边界情况的处理方式。**

- （1）RR\_init——运行队列初始化

该函数首先调用 `list_init()` 初始化运行队列，使链表头节点的前驱和后继都指向自身，表示当前队列为空，然后将 `proc_num` 设置为 0。

```Plain Text
list_init(&rq->run_list);
rq->proc_num = 0;

if (rq->max_time_slice <= 0)
{
    rq->max_time_slice = MAX_TIME_SLICE;
}
```

由于调度框架在初始化时已经设置了时间片上限，因此这里会保留已有的有效值。如果传入的运行队列尚未设置时间片上限，或者上限小于等于 0，则使用系统默认的 `MAX_TIME_SLICE`，即 5 个时钟节拍。

这样既能够配合原有调度框架，也能够处理测试程序直接传入一个刚清零的运行队列的情况。

- （2）RR\_enqueue——进程入队

该函数负责将进程加入运行队列的末尾。

```Plain Text
assert(list_empty(&proc->run_link) &&
       proc->rq == NULL);

list_add_before(&rq->run_list, &proc->run_link);

proc->rq = rq;
rq->proc_num++;
```

在插入之前，首先通过断言检查进程的链表节点是否处于独立状态，以及该进程是否已经属于某个运行队列，避免同一个进程被重复插入，破坏原有的链表结构。

这里使用 `list_add_before()` 实现尾插。因为 uCore 使用的是双向循环链表，头节点的前一个位置恰好就是整个队列的末尾。

例如，原来的运行队列为：

```Plain Text
HEAD → A → B → HEAD
```

将进程 C 插入头节点之前，就会变为：

```Plain Text
HEAD → A → B → C → HEAD
```

因此可以保证后加入的进程排在已有进程的后面，符合 RR 的轮转顺序。

除此之外，入队时还需要处理时间片。

```Plain Text
if (proc->time_slice <= 0 ||
    proc->time_slice > rq->max_time_slice)
{
    proc->time_slice = rq->max_time_slice;
}
```

对于新创建的进程、时间片已经耗尽的进程，或者时间片超过上限的进程，都会重新分配一个完整时间片。

而对于主动让出 CPU、仍然存在剩余时间片的进程，则保留原来的时间片。例如，一个进程获得了 5 个时钟节拍，但只运行了 3 个节拍就主动让出 CPU，那么它重新入队时仍然保留剩下的 2 个节拍。

- （3）RR\_dequeue——进程出队

该函数负责将指定进程从运行队列中移除。

```Plain Text
assert(!list_empty(&proc->run_link) &&
       proc->rq == rq);

assert(rq->proc_num > 0);

list_del_init(&proc->run_link);

proc->rq = NULL;
rq->proc_num--;
```

出队之前，需要确认该进程确实属于当前运行队列，并且队列中的进程数量大于 0，避免重复出队或者错误地操作其他队列中的进程。

这里使用 `list_del_init()`，它在删除链表节点之后还会重新初始化该节点，使其前驱和后继重新指向自己。

这样做是因为进程在运行完一个时间片后，可能还需要再次入队。如果只调用 `list_del()` 删除节点，节点自身仍可能保留之前的指针信息，导致下一次入队时无法通过 `list_empty()` 的检查。

最后将进程所属队列指针置空，并将队列中的进程数量减一，保证链表结构和相关字段保持一致。

- （4）RR\_pick\_next——选择下一个运行进程

```Plain Text
if (list_empty(&rq->run_list))
{
    return NULL;
}

return le2proc(list_next(&rq->run_list), run_link);
```

该函数首先判断运行队列是否为空。如果为空，则返回 `NULL`，由外部的 `schedule()` 函数选择空闲进程 `idleproc` 运行。

如果队列非空，则通过 `list_next()` 获取队首进程的链表节点。由于链表中存储的是进程控制块中的 `run_link` 节点，因此还需要使用 `le2proc()`，根据该节点在进程控制块中的偏移量找到对应的进程控制块地址。

这里有一个需要注意的地方，`RR_pick_next()` 只负责选择进程，不会直接将其从队列中删除。因为调度框架在选出下一个进程之后，还会单独调用 `RR_dequeue()` 完成出队操作，如果提前删除就会造成重复出队。

- （5）RR\_proc\_tick——处理时钟节拍

```Plain Text
if (proc->time_slice > 0)
{
    proc->time_slice--;
}

if (proc->time_slice <= 0)
{
    proc->time_slice = 0;
    proc->need_resched = 1;
}
```

每次时钟中断到来时，当前普通进程的剩余时间片都会减一。当时间片耗尽时，将时间片保持为 0，并将 `need_resched` 设置为 1，表示该进程需要重新参与调度。

这里没有直接调用 `schedule()`，因为当前还处于时钟中断处理过程中。对于用户态被中断的情况，系统会在准备返回用户态之前检查 `need_resched` 标志，再根据标志决定是否进行调度。

这样可以将时间片管理和实际的进程切换分开处理。

- （6）调度类的注册

完成上述五个函数后，通过以下代码将其接入调度框架。

```Plain Text
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
```

在系统初始化时，`sched_init()` 会将当前调度类指向 `default_sched_class`。之后调度框架通过函数指针调用相应的 RR 函数，从而完成整个调度过程。

---

3. **展示 make grade 的输出结果，并描述在 QEMU 中观察到的调度现象。**

- （1）make grade 测试结果

![插入\.png](images/插入.png)

- （2）QEMU 运行结果

![image\.png](images/image%201.png)

![image\.png](images/image.png)

**简要描述：**

在 QEMU 中运行priority\.c测试程序，可以观察到，虽然五个子进程的优先级不同，但它们完成的计算次数十分接近，最终调度结果为11111。

这是因为 RR 调度算法按照就绪队列的顺序轮流调度进程，每个进程获得相同长度的时间片，时间片耗尽后重新回到队尾等待调度。进程的优先级不会影响 CPU 时间的分配，体现了 RR 调度算法的公平性。

---

4. **分析 Round Robin 调度算法的优缺点，并讨论时间片大小对系统性能的影响。**

    1. 优点

RR 调度算法的主要优点是实现简单，并且具有较好的公平性。每个持续处于就绪状态的进程都有机会获得 CPU，即使某个进程一直执行计算任务，也不会因为它一直不主动退出，就导致其他进程长期得不到运行机会。

同时，由于本次实验采用双向循环链表维护运行队列，因此进程入队、出队以及选择下一个进程的操作都可以在 O\(1\) 时间内完成，调度算法本身的开销较小。

2. 缺点

RR 调度算法对所有普通进程采用相同的时间片，无法很好地体现不同进程之间的优先级差异。这一点也可以从本次实验结果中看出来。即使将五个进程的优先级分别设置为 1 到 5，它们最终获得的 CPU 时间仍然基本相同。如果系统中存在一些需要优先处理的任务，普通 RR 调度算法就难以满足这种需求。

此外，当系统中可运行的进程数量较多时，每个进程等待下一轮调度的时间也会相应增加。

3. 时间片大小对系统性能的影响

时间片的大小直接影响系统的响应速度和进程切换开销。

如果时间片设置得过小，进程之间就会频繁发生切换。虽然每个进程都能较快地获得下一次运行机会，但每次切换都需要保存和恢复寄存器、切换页表以及刷新 TLB 等，会使 CPU 花费更多时间在调度和上下文切换上。

如果时间片设置得过大，虽然减少了进程切换的次数，但其他进程需要等待更长时间才能获得 CPU。当时间片大到大部分进程都能够在一个时间片内执行完成时，RR 调度算法就会逐渐接近先来先服务调度算法。

以本次实验的五个子进程为例，系统每次时钟中断的间隔约为 10ms，默认时间片为 5 个时钟节拍，即约 50ms。假设五个进程均持续运行，并且每次都用完整个时间片，忽略进程切换开销，可以得到以下结果。

因此，在实际设置时间片时，需要综合考虑系统的响应速度和上下文切换开销，时间片过大或过小都可能影响系统性能。

---

5. **拓展思考**

- （1）如果要让 AI 生成支持优先级的 RR 调度器，你会如何修改提示词？

目前实现的 RR 调度器为所有进程分配相同长度的时间片。如果希望加入优先级机制，我会考虑保留原来的轮转顺序，同时根据进程的优先级分配不同长度的时间片，使优先级较高的进程在每轮调度中获得更多的 CPU 时间。

例如，将进程的优先级作为时间片的权重，按照以下方式计算时间片：

时间片长度=基础时间片长度/times进程权重

假设基础时间片为 5 个时钟节拍，则可以得到：

三个进程仍然按照 A、B、C 的顺序轮流运行，但在持续计算的情况下，获得的 CPU 时间比例将接近 1∶2∶3。

我会在原有提示词中增加以下内容：

> 在现有 RR 调度算法的基础上增加对进程优先级的支持。保留原来的双向循环链表和轮转顺序，使用进程控制块中的 `lab6_priority` 字段作为权重，根据基础时间片和进程权重计算每个进程应该获得的时间片长度。进程提前让出 CPU 时保留剩余时间片，时间片耗尽后再按照对应权重重新分配。需要合理限制优先级的范围，避免时间片过长或为零。请使用不同优先级的进程进行测试，观察各进程获得的 CPU 时间是否符合预期比例。
> 
> 

同时，也需要修改原有 `RR_enqueue()` 中判断时间片是否超过上限的逻辑。因为支持优先级后，每个进程允许拥有的最大时间片已经不同，如果仍然统一使用原来的 `max_time_slice` 进行判断，就可能把高优先级进程合法的剩余时间片当作异常值重新设置。

- （2）当前生成的实现是否支持多核调度？如果不支持，提示词还需要增加哪些要求？

当前实现无法直接安全地用于多核调度。

首先，目前的调度框架只维护了一个全局运行队列，并且通过 `local_intr_save()` 关闭本地中断来保护调度过程。这种方式在当前单核实验环境下可以避免中断对运行队列操作造成干扰，但是在多核环境下，即使当前 CPU 关闭了中断，其他 CPU 仍然可以同时访问这个运行队列。

例如，当两个 CPU 同时执行 `RR_pick_next()` 时，都有可能选择到同一个队首进程。如果随后两个 CPU 又分别执行出队操作，就可能导致重复出队、链表损坏，甚至出现同一个进程被两个 CPU 同时执行的问题。

此外，目前的实现也没有为每个 CPU 单独维护当前运行进程和空闲进程，缺少进程迁移以及负载均衡机制。

因此，如果需要让 AI 生成支持多核调度的 RR 调度器，我会在提示词中增加以下要求：

> 为每个 CPU 分别维护独立的运行队列、当前运行进程和空闲进程。使用自旋锁保护运行队列，保证进程入队、出队以及选择进程等操作在多核环境下能够安全执行，避免同一个进程被多个 CPU 同时选中。进程被唤醒时，需要选择合适的 CPU 将其加入运行队列。当不同 CPU 之间的负载差距较大时，允许进行进程迁移和负载均衡，并规定多个运行队列之间的加锁顺序，避免产生死锁。最后通过多核环境下的并发测试，检查是否存在重复调度、进程丢失以及队列状态异常等问题。
> 
> 

实现上述功能还需要对 `sched.c` 中的公共调度框架以及进程管理相关代码进行修改，仅修改当前的 `default_sched.c` 无法完成完整的多核调度支持。

#### 最终spec

以下是经过迭代优化后，最终成功实现该功能的spec：

```C++
一、任务目标
在已有 Lab2–Lab5 实验及功能模块一的基础上，在 kern/schedule/default_sched.c 中实现 Round Robin（RR）时间片轮转调度算法，通过 struct sched_class 接入统一调度框架，使多个就绪进程按运行队列顺序轮流使用 CPU。
二、具体要求
1. 实现 RR 调度的五个接口函数：
   static void RR_init(struct run_queue *rq);
   static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
   static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
   static struct proc_struct *RR_pick_next(struct run_queue *rq);
   static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
   - RR_init：初始化 run_list 为空链表，proc_num 置 0；若 max_time_slice 未设置或非正，使用 MAX_TIME_SLICE。
   - RR_enqueue：检查进程未在队列中，将进程插入队尾，设置 proc->rq 和 proc_num；时间片无效或超限时重置为 max_time_slice，否则保留剩余时间片。
   - RR_dequeue：确认进程属于当前队列，将其摘除并恢复 run_link 空链表状态，清空 proc->rq，proc_num 减一。
   - RR_pick_next：队列为空返回 NULL，否则取队首节点对应的进程返回，不在此处出队。
   - RR_proc_tick：递减 time_slice，耗尽时置 0 并设置 need_resched = 1，不直接切换进程。
2. 定义并导出全局调度类 default_sched_class：
   .name = "RR_scheduler"，五个接口分别绑定到上述函数。
3. 理解调度器框架：
   分析 sched_init()、wakeup_proc()、schedule() 与 sched_class 函数指针的协作流程，以及运行队列、进程状态和时间片之间的关系。
三、实现限制
1. 仅修改 kern/schedule/default_sched.c，保留 Lab2–Lab5 及功能模块一已有的代码与功能。
2. 不修改 sched.h、sched.c、proc.h、proc.c、trap.c 等通用调度框架和进程管理代码。
3. 不实现 Stride Scheduling 调度算法，不修改 Makefile 和评分脚本。
4. 进程入队、出队和选择操作需正确处理空队列、重复入队、剩余时间片和时间片上限等边界情况。
四、验证要求
完成实现后进行完整编译（make clean && make），在 QEMU 中运行 priority 等用户测试程序，观察多个子进程是否能够按时间片轮流运行并被父进程正常回收；模块三完成后执行 make grade，验证 RR 与 Stride 测试全部通过。
```

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

````Markdown
[PROMPT]

**任务**  
我负责 ucore Lab6 的功能模块二。请在当前lab6文件夹的 kern/schedule/default_sched.c 里实现 Round Robin 时间片轮转调度，让就绪进程按排队顺序轮流使用 CPU。

**操作要求**  
请直接修改项目里的实际文件，在 `//lab6 function2 YOUR CODE` 那一行下面补全代码，这一行不要动。保留已有的调度框架和模块一的实现，这次只写 RR，Stride留给下一位同学。

**输出要求**  
结合下面的要求和项目里的实际代码完成实现，简单说说进程是怎么轮转的。先用 `make clean` 清理旧构建，再用 `make run-nox-priority` 在 QEMU 里观察 5 个子进程能否都运行完、父进程能否回收它们，并说明实际运行结果。等模块三完成后我们再统一跑 `make grade`，这次先不跑。

[RELY]

- kern/schedule/sched.h 里定义了调度类和运行队列。队列用 run_list 串起就绪进程，proc_num 记录数量，max_time_slice 表示一个完整时间片，默认值用 MAX_TIME_SLICE。
- kern/process/proc.h 里的 proc_struct 用 run_link 挂入队列，rq 记录所属队列，time_slice 表示剩余时间片，need_resched 表示是否需要重新调度。
- 可以用 list_init、list_empty、list_add_before、list_del_init、list_next、le2proc 和 assert。注意 run_link 和全局进程链表里的 list_link 用途不同。
- 看一下 kern/schedule/sched.c 里的 schedule()。它会把仍可运行的当前进程重新入队，选出下一个进程后再单独调用出队函数。空闲进程 idleproc 的入队过滤、时钟处理和空队列回退都由框架负责。
- tools/test_lab6.c 会直接用清零的队列和模拟进程测试 RR。模拟进程初始化了 run_link，但没有设置 PROC_RUNNABLE，入队时不用额外检查这个状态。

[GUARANTEE]

实现下面五个函数，并按 default_sched.h 的声明定义全局调度类。名称用测试要求的 "RR_scheduler"，把 init、enqueue、dequeue、pick_next、proc_tick 分别绑定到对应函数。

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

struct sched_class default_sched_class;
```

[SPECIFICATION]

**RR_init**

- Pre-Condition — 传入要初始化的运行队列，可能是刚清零的队列。
- Post-Condition — run_list 初始化为空链表，proc_num 为 0。已有的有效时间片上限保留，未设置或非正时用 MAX_TIME_SLICE 补上。

**RR_enqueue**

- Pre-Condition — 进程还没挂到任何运行队列上，用断言检查 run_link 和所属队列，避免重复入队。
- Post-Condition — 把进程加到队尾，proc->rq 指向这个队列，proc_num 加一。时间片用完、为负或超过上限时才重新给一个完整时间片。比如上限是 5，进程还剩 2 个 tick 就继续用这 2 个。

**RR_dequeue**

- Pre-Condition — 进程确实挂在这个队列里，队列计数大于 0。
- Post-Condition — 摘下指定进程，恢复 run_link 的空链表状态，清空 proc->rq，proc_num 减一。保留剩余时间片，进程下次还能正常入队。

**RR_pick_next**

- Pre-Condition — 运行队列已初始化。
- Post-Condition — 队列为空时返回 NULL，否则通过队首节点和 le2proc 找到对应进程并返回。这里只选进程，链表和计数都保持不变，出队交给 schedule()。

**RR_proc_tick**

- Pre-Condition — 调度框架把这次时钟节拍交给当前普通进程。正在运行的进程通常已经出队，不要求它仍挂在队列里。
- Post-Condition — 剩余时间片为正时减一，减到 0 或原本已耗尽时保持为 0，并将 need_resched 置为 1。还有时间时保留原有的调度请求。这里不直接切换进程，也不立即补满时间片。\
````

---

### 功能模块三：Stride Scheduling 调度算法

**负责人：** 2510725\-杨欣媛

#### 模块功能描述

**需要实现/修改的函数：**

```C
static int proc_stride_comp_f(void *a, void *b);

static void stride_init(struct run_queue *rq);

static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);

static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);

static struct proc_struct *stride_pick_next(struct run_queue *rq);

static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

void lab6_set_priority(uint32_t priority);

static int sys_lab6_set_priority(uint64_t arg[]);
```

**功能说明：**

Stride Scheduling 是 Lab6 的第二个核心调度算法，在调度框架中作为 `stride_sched_class` 接入 `sched_class` 体系，负责按照进程优先级比例分配 CPU 时间。

该模块主要处理以下场景：

- 进程被唤醒或时间片耗尽后重新进入运行队列；

- 调度器每次从就绪队列中选择 `lab6_stride` 最小的进程执行；

- 进程被选中后按照 `BIG_STRIDE / lab6_priority` 增加自身的 stride，从而让高优先级进程获得更多的执行机会；

- 利用 `skew_heap` 优先队列提高选择最小 stride 进程的效率；

- 通过带符号差值比较处理 `uint32_t` 类型 stride 在长期运行后的溢出问题。

该模块与以下部分交互：

- 与 `sched.c` 的 `schedule()`、`wakeup_proc()` 配合，通过 `enqueue/dequeue/pick_next` 管理就绪进程；

- 与 `trap.c` 的时钟中断配合，通过 `proc_tick` 递减时间片并设置 `need_resched`；

- 与 `proc.h` 中的 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority` 字段以及 `skew_heap.h` 的斜堆操作配合；

- 与 `lab6_set_priority()`、`sys_lab6_set_priority()` 以及用户程序 `user/priority.c` 配合，完成不同优先级下的调度验证；

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的spec：

```Markdown
**目标**
在 kern/schedule/default_sched_stride.c 中基于 skew_heap 实现 Stride Scheduling，定义 stride_sched_class，通过 init/enqueue/dequeue/pick_next/proc_tick 接入 struct sched_class 调度框架，使进程获得的 CPU 时间与其 lab6_priority 成正比。
**接口要求**
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
proc_stride_comp_f：使用 int32_t 差值比较两个 uint32_t stride，返回 -1/0/1，正确处理溢出。
stride_init：初始化 run_list，将 lab6_run_pool = NULL、proc_num = 0。
stride_enqueue：若 proc->rq != NULL 则直接返回；将 lab6_run_pool 插入斜堆，设置 proc->rq = rq 并维护 proc_num；必要时把 time_slice 重置为 max_time_slice。
stride_dequeue：断言进程属于当前队列，从斜堆移除节点，调用 skew_heap_init 重置节点，清空 proc->rq 并减少 proc_num。
stride_pick_next：堆空返回 NULL；取堆顶进程，按 BIG_STRIDE / lab6_priority 增加其 lab6_stride 后返回。
stride_proc_tick：递减 time_slice，耗尽时置零并设置 need_resched = 1。
**关键约束**
BIG_STRIDE = 0x7FFFFFFFU；
lab6_priority == 0 时按 BIG_STRIDE 计算步长，避免除零；
步长至少为 1，避免 stride 不增长；
不使用浮点运算和动态内存分配；
内部辅助函数使用 static；
保留 //lab6 function3 2510725 注释；
不修改通用调度框架、评分脚本和其他调度算法。
**验证标准**
stride_sched_class.name 为 "stride_scheduler"；
五个调度接口行为符合上述要求；
make grade 中 RR 与 Stride 测试均通过，总分 50/50；
user/priority.c 在 Stride 调度器下按优先级比例分配 CPU 时间；
默认调度器保持 Stride，原有 Lab6 功能不受影响。
```

以下是经过迭代优化后，最终成功实现该功能的提示词：

```Markdown
[ROLE]
你是一名操作系统内核开发工程师，熟悉 ucore 的调度器框架、C 语言内核编程和优先队列数据结构。

[BACKGROUND]
当前 ucore Lab6 已经提供统一的调度框架：
- struct sched_class 定义了 init、enqueue、dequeue、pick_next、proc_tick 五个接口；
- struct run_queue 中提供了 lab6_run_pool 指针；
- struct proc_struct 中提供了 rq、run_link、time_slice、lab6_run_pool、lab6_stride、lab6_priority 字段；
- libs/skew_heap.h 提供了 skew_heap_init、skew_heap_insert、skew_heap_remove 优先队列操作。
现在需要在 kern/schedule/default_sched_stride.c 中实现 Stride Scheduling 调度算法，并通过 stride_sched_class 接入调度框架。

[RELY]
以下接口和数据结构已经存在，可以直接使用：
- skew_heap_entry_t；
- skew_heap_init(skew_heap_entry_t *a)；
- skew_heap_insert(skew_heap_entry_t *a, skew_heap_entry_t *b, compare_f comp)；
- skew_heap_remove(skew_heap_entry_t *a, skew_heap_entry_t *b, compare_f comp)；
- le2proc(le, member)；
- struct proc_struct 中的 lab6_run_pool、lab6_stride、lab6_priority、time_slice、rq、run_link；
- struct run_queue 中的 lab6_run_pool、proc_num、max_time_slice；
- lab6_set_priority(uint32_t priority)。

[SPECIFICATION]
请在 kern/schedule/default_sched_stride.c 中实现以下内容：

1. 定义 BIG_STRIDE 为 0x7FFFFFFFU。

2. 实现 proc_stride_comp_f(void *a, void *b)：
   - 通过 le2proc 获得两个进程指针；
   - 使用 int32_t 差值比较两个 uint32_t 类型的 lab6_stride，正确处理 stride 溢出；
   - 返回 -1、0、1，分别表示 a 小于、等于、大于 b。

3. 实现 stride_init(struct run_queue *rq)：
   - 初始化 rq->run_list；
   - 将 rq->lab6_run_pool 置为 NULL；
   - 将 rq->proc_num 置为 0。

4. 实现 stride_enqueue(struct run_queue *rq, struct proc_struct *proc)：
   - 如果 proc->rq != NULL，说明进程已经在队列中，直接返回，避免重复插入破坏斜堆；
   - 将 proc->lab6_run_pool 插入 rq->lab6_run_pool；
   - 设置 proc->rq = rq，并增加 rq->proc_num；
   - 如果 proc->time_slice 无效（<=0 或大于 max_time_slice），将其重置为 rq->max_time_slice。

5. 实现 stride_dequeue(struct run_queue *rq, struct proc_struct *proc)：
   - 断言 proc->rq == rq 且 rq->proc_num > 0；
   - 从 rq->lab6_run_pool 中移除 proc->lab6_run_pool；
   - 调用 skew_heap_init(&proc->lab6_run_pool) 重置节点；
   - 设置 proc->rq = NULL，并减少 rq->proc_num。

6. 实现 stride_pick_next(struct run_queue *rq)：
   - 如果 rq->lab6_run_pool == NULL，返回 NULL；
   - 取堆顶元素对应的进程；
   - 计算 step：
       priority = proc->lab6_priority；
       step = priority > 0 ? BIG_STRIDE / priority : BIG_STRIDE；
       如果 step == 0，则至少取 1；
   - 将 step 加到 proc->lab6_stride 上；
   - 返回该进程。

7. 实现 stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)：
   - 如果 proc->time_slice > 0，则递减；
   - 当 time_slice <= 0 时，将其置为 0，并设置 proc->need_resched = 1。

8. 定义 struct sched_class stride_sched_class：
   - name 为 "stride_scheduler"；
   - 五个接口分别指向上述函数；
   - 不要修改这五个函数的接口签名。

[CONSTRAINTS]
- 只修改必要文件，尽量不修改通用调度框架；
- 所有内部辅助函数使用 static；
- 不要使用浮点数；
- 不要硬编码测试结果或修改评分脚本；
- 保留 lab6 function3 2510725 注释；
- 处理 priority 为 0、stride 溢出、重复入队和斜堆节点未重置等边界情况；
- 确保与 RR 调度器接口完全兼容；
- 不改变 schedule()、wakeup_proc() 的既有行为。

[OUTPUT]
输出完整的 kern/schedule/default_sched_stride.c 实现代码，并简要说明关键设计点和边界处理方式。
```

#### 实现迭代过程

本模块的实现经历了 1 次迭代，过程如下：

---

##### 第一次迭代

**遇到的问题：**

- 问题1：接入 Challenge1 的统一调度统计机制后，运行 `tools/sched_bench.sh` 得到的结果中，RR 和 Stride 的所有场景 `wait_sum` 都为 0，即平均等待时间为 0，而 FIFO、SJF 等新增调度算法的统计结果正常。

**问题解决策略：**

- 针对问题1：

在提示词的 `[SPECIFICATION]` 中补充统计接口要求，明确规定： 

1. `stride_enqueue` 将进程加入就绪队列时，必须调用 `sched_ready_start(proc, rq->sched_clock)` 记录进入就绪队列的时刻；

2. `stride_dequeue` 将进程移出就绪队列时，必须先调用 `sched_ready_finish(proc, rq->sched_clock)` 累计等待时间，再执行斜堆删除和状态更新。

在 `[CONSTRAINTS]` 中补充： 

1. 统计钩子只能用于记录等待时间，不能改变 Stride 的调度顺序、时间片和 stride 更新逻辑；

2. `stride_sched_class.on_tick` 保持为 `NULL`；

3. 保证在 `test_lab6` 的 mock 测试中，运行队列和进程字段被清零时不会产生错误统计或断言失败；

4. 保留原有的 `lab6 function3 2510725` 注释和所有边界保护逻辑。

**最终结果：**

经过 1 次迭代，该模块最终：

- ✅ 编译通过

- ✅ 所有相关测试通过

- ✅ 功能符合预期

**关键改进点总结（如有）：**

1. 在 `[SPECIFICATION]` 中明确使用 `int32_t` 差值比较 stride，并规定 `BIG_STRIDE = 0x7FFFFFFFU`，正确处理 32 位无符号 stride 的溢出问题。

2. 在 `[SPECIFICATION]` 中补充斜堆操作的边界条件：`enqueue` 防止重复入队，`dequeue` 移除节点后调用 `skew_heap_init` 重置，同时处理优先级为 0 和步长至少为 1 的情况。

3. 在 `[SPECIFICATION]` 中补充统一等待时间统计的接入要求：在 `stride_enqueue/dequeue` 中分别调用 `sched_ready_start/sched_ready_finish`，且不改变原有 Stride 调度策略。

## **提示词的描述方式与生成结果分析**

### **提示词对 Stride 调度规则的描述**

提示词明确要求：

- 每次调度从就绪队列中选择 `lab6_stride` 最小的进程执行；

- 进程被选中后，按照

```Plain Text
pass = BIG_STRIDE / lab6_priority;
lab6_stride += pass;
```

更新其 stride；

- stride 的更新放在 `stride_pick_next` 中完成，进程从斜堆中移除由 `stride_dequeue` 负责；

- `proc_tick` 只负责递减时间片，时间片耗尽时设置 `need_resched = 1`；

- 当 `lab6_priority == 0` 时使用 `BIG_STRIDE` 作为步长，并保证步长至少为 1，避免除零和 stride 不增长。

### **提示词对运行队列数据结构的描述**

提示词要求使用框架已有的数据结构：

- `run_queue.lab6_run_pool` 表示斜堆根节点；

- `proc_struct.lab6_run_pool` 表示进程在斜堆中的节点；

- `proc_struct.lab6_stride` 保存当前 stride，`lab6_priority` 保存优先级；

- `proc_struct.rq` 标记进程所属运行队列，`proc_num` 记录就绪进程数；

- 使用 `skew_heap_init`、`skew_heap_insert`、`skew_heap_remove` 和 `le2proc`；

- `enqueue` 需要防止重复插入，`dequeue` 移除节点后需要用 `skew_heap_init` 重置节点。

### **提示词对 stride 溢出处理的描述**

提示词明确要求：

- 取 `BIG_STRIDE = 0x7FFFFFFFU`；

- 比较 stride 时不能直接比较两个 `uint32_t`，而要使用带符号差值：

```Plain Text
int32_t diff = (int32_t)(proc_a->lab6_stride - proc_b->lab6_stride);
return (diff > 0) - (diff < 0);
```

这样即使 stride 发生无符号回绕，仍然能够判断两个 stride 的正确先后关系。

### **提示词对调度框架接口的描述**

提示词要求实现并导出：

```Plain Text
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

并通过 `stride_sched_class` 将五个接口注册到 `struct sched_class`，名称设为 `"stride_scheduler"`，不修改通用调度流程。

### **AI 生成结果是否满足要求**

对照代码实现，AI 生成结果基本满足上述要求：

- `proc_stride_comp_f` 使用了 `int32_t` 差值比较，满足溢出处理要求；

- `stride_init` 正确初始化 `run_list`、`lab6_run_pool` 和 `proc_num`；

- `stride_enqueue` 检查了重复入队，插入斜堆，设置 `proc->rq`、维护 `proc_num`，并在需要时重置 `time_slice`；

- `stride_dequeue` 从斜堆中移除节点，调用 `skew_heap_init` 重置节点，并清空 `proc->rq`、减少 `proc_num`；

- `stride_pick_next` 在堆为空时返回 `NULL`，否则取堆顶进程，按 `BIG_STRIDE / lab6_priority` 增加 stride 后返回；

- `stride_proc_tick` 正确递减时间片并在耗尽时设置 `need_resched`；

- `stride_sched_class` 的名称和五个接口正确注册。

## 为什么 Stride 调度能按优先级比例分配时间片

设进程 $i$ 的优先级为 $p_i$，步长为：

$pass_i = \frac{BIG\_STRIDE}{p_i}$

每次进程 $i$ 被调度执行时，它的 stride 增加 \(pass\_i\)。经过足够多次调度后，进程 $i$ 被选中的次数记为 $N_i$，则其 stride 近似为：

$S_i = S_i(0) + N_i \cdot pass_i$

Stride 调度器每次都选择当前 stride 最小的进程。由于每次只给最小 stride 的进程增加一个不超过最大步长的值，可以保证任意时刻所有进程的 stride 差值不会超过当前最大步长：

$\max S_i - \min S_i \le \max pass_i$

因此经过足够长时间后，各进程的 stride 都会维持在一个相对接近的范围内，近似有：

$N_i \cdot pass_i \approx N_j \cdot pass_j$

即：

$\frac{N_i}{N_j} \approx \frac{pass_j}{pass_i} = \frac{BIG\_STRIDE / p_j}{BIG\_STRIDE / p_i} = \frac{p_i}{p_j}$

所以：

$\frac{N_i}{N_j} \approx \frac{p_i}{p_j}$

也就是说，经过足够多的时间片后，优先级越高的进程被调度的次数越多，各进程获得的 CPU 时间片数目近似与其优先级成正比。由于每个时间片的长度相同，进程实际获得的 CPU 时间也就与优先级成正比。`BIG_STRIDE` 取 `0x7FFFFFFF` 既保证步长足够大，又结合 `int32_t` 差值比较避免了 stride 溢出导致的比较错误。

---

### Challenge1：实现其他基本调度算法

**负责人：** 2510725\-杨欣媛

### **实现的调度算法**

在原有 RR 和 Stride 基础上，基于 `struct sched_class` 框架新增了六种独立调度算法：

- **FIFO**：使用双向链表，队尾入队、队首取出，非抢占式调度；

- **SJF**：按预计执行时间从小到大调度，相同时间遵循 FIFO，非抢占；

- **SRTF**：维护剩余执行时间，选择剩余时间最短的进程，支持抢占；

- **Priority**：复用 `lab6_priority`，数值越大越优先，相同优先级 RR 轮转，支持抢占；

- **HRRN**：依据响应比 `(等待时间 + 预计服务时间) / 预计服务时间` 选择进程，使用整数交叉相乘比较，非抢占；

- **MLFQ**：三级反馈队列，时间片为 2、4、8 ticks，支持用完时间片后降级、高优先级抢占以及每 100 ticks 的周期性优先级提升。

通过 `Makefile` 的 `SCHED` 参数可以切换 FIFO、SJF、SRTF、PRIORITY、HRRN、MLFQ、RR、STRIDE 八种调度算法，默认保持 Stride。

### **设计的测试用例**

编写 `user/schedbench.c`，使用 `fork()` 创建真实进程，共设计六个场景：

1. **equal\_cpu**：多个计算量相同的 CPU 密集型进程，比较公平性和上下文切换次数；

2. **long\_short**：长短作业混合，比较平均等待时间和周转时间；

3. **arrival\_times**：不同时间到达的进程，比较调度顺序和等待时间；

4. **priority**：优先级为 1\~5 的进程，观察优先级调度效果；

5. **mixed\_io**：CPU 密集型进程与反复 `yield()` 的交互型进程混合，比较响应时间；

6. **starvation**：低优先级长作业与多个高优先级短作业混合，观察低优先级进程完成情况。

内核通过系统调用提供统一统计数据，包括总 tick、忙 tick、上下文切换次数、完成进程数、累计等待/周转/响应时间以及各进程 CPU 时间。编写 `tools/sched_bench.sh` 自动切换算法、编译并运行 QEMU，解析真实日志后计算平均等待时间、平均周转时间、平均响应时间、CPU 利用率、吞吐量、上下文切换次数和 Jain 公平性，汇总为 `tools/sched_results.csv`，共 48 条真实数据。

### **定量分析过程与结果**

脚本在每个算法下运行相同六个场景，从日志中提取 `RESULT` 行，再按公式计算指标。例如：

- 平均等待时间 = 等待时间总和 / 完成进程数；

- 平均周转时间 = 周转时间总和 / 完成进程数；

- 平均响应时间 = 响应时间总和 / 完成进程数；

- CPU 利用率 = 忙 tick / 总 tick；

- 吞吐量 = 完成进程数 / 总运行秒数；

- 公平性采用 Jain 指数：`(sum_cpu)^2 / (n * sum_sq_cpu)`。

实测结果中：

- `long_short` 场景：SJF、SRTF、HRRN 的平均等待时间约为 14\.5\~15\.25 ticks，明显低于 FIFO 的 27\.25 ticks；

- `mixed_io` 场景：MLFQ、Priority、RR、Stride 的平均响应时间较短，而 FIFO、SJF、HRRN 等非抢占算法响应时间较长；

- 上下文切换次数：FIFO、SJF、HRRN 在 `equal_cpu` 中约 5 次，MLFQ 约 18 次，抢占式和时间片轮转算法切换开销更大；

- 公平性：`equal_cpu` 场景下各算法 Jain 指数均在 0\.99 以上；

- CPU 利用率：各场景均接近 100%，因为始终有可运行的 CPU 密集型进程。

### **各算法适用范围**

- **FIFO**：实现简单、切换少，适合任务长度较均匀的批处理场景，但长作业会阻塞短作业；

- **SJF**：适合已知执行时间且长短作业混合的批处理场景，可降低平均等待时间，但需要预知执行时间；

- **SRTF**：适合短作业较多且可估计执行时间的场景，响应和等待优于 SJF，但切换开销较大；

- **Priority**：适合任务重要性差异明显的场景，高优先级响应快，但需要防止低优先级饥饿；

- **HRRN**：兼顾短作业和长作业等待时间，适合批处理，但需要预计服务时间且非抢占；

- **MLFQ**：适合交互型与 CPU 密集型混合场景，交互响应快且能通过优先级提升避免饥饿，但切换次数较多；

- **RR**：适合分时交互场景，公平且响应较快，但不区分优先级和作业长度；

- **Stride**：适合需要按优先级比例分配 CPU 的场景，调度可控且确定性强。

---

## 五、测试与验证

**测试截图：**

1. RR\_scheduler测试图：

![image\.png](images/image%203.png)

![image\.png](images/image%206.png)

2. stride\_scheduler测试结果

![image\.png](images/image%202.png)

![image\.png](images/image%204.png)

![image\.png](images/image%205.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 列出你们认为本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异

    1. 调度器框架与调度机制、调度策略的分离

    在 OS 原理中，调度机制主要解决如何进行进程调度和切换的问题，调度策略则决定应该选择哪个进程运行。本次实验通过 sched\_class 结构体定义统一的调度接口，由 schedule\(\) 负责组织调度过程，RR 和 Stride 分别实现具体的调度策略。实验将理论中的机制与策略分离思想落实到了代码中，使得更换调度算法时不需要重新编写整个调度过程。

    2. 运行队列与进程状态管理

    在 OS 原理中，进程主要分为就绪态、运行态和阻塞态等不同状态，操作系统通过就绪队列管理等待使用 CPU 的进程。本次实验通过 run\_queue 管理可运行进程，并通过入队和出队操作维护队列。与理论中的状态划分稍有不同，uCore 使用 PROC\_RUNNABLE 同时表示就绪和正在运行的状态，通过 current 指针以及进程是否处于运行队列中进一步区分二者。

    3. 时钟中断与抢占式调度

    在 OS 原理中，抢占式调度允许操作系统在进程没有主动让出 CPU 的情况下，暂停其运行并选择其他进程执行。本次实验通过周期性的时钟中断更新进程的剩余时间片，当时间片耗尽时，将 need\_resched 设置为 1。实验中还进一步体现了抢占式调度的实现细节，即先设置重新调度标志，再由内核在合适的时机执行调度，避免在中断处理过程中直接切换进程。

    4. Round Robin 调度算法与时间片轮转调度

    在 OS 原理中，时间片轮转算法为每个就绪进程分配相同长度的时间片，使各个进程轮流使用 CPU。本次实验使用双向循环链表实现运行队列，通过队尾插入、队首选择的方式完成进程轮转。理论上主要关注轮转顺序和时间片大小对系统性能的影响，而实验中还需要考虑剩余时间片的保留、重复入队、空队列以及空闲进程等具体问题。

    5. Stride 调度算法与优先级调度

    在 OS 原理中，优先级调度通过进程的优先级决定其获得 CPU 的机会。本次实验中的 Stride 调度算法为每个进程维护一个累计的 stride 值，每次选择该值最小的进程运行，并根据进程优先级更新其累计值。优先级越高，每次增加的步长越小，因此能够获得更多的调度机会。与传统的严格优先级调度相比，Stride 更强调按照优先级的比例分配 CPU 时间，使低优先级进程也能够获得运行机会。

    6. 进程切换与上下文切换

    在 OS 原理中，进程切换需要保存当前进程的执行现场，并恢复下一个进程的执行现场。本次实验中，调度器选出下一个进程后，通过 proc\_run\(\) 和 switch\_to\(\) 完成页表切换、寄存器保存与恢复等操作。理论中通常将上下文切换作为一个整体进行介绍，而实验进一步区分了调度决策和实际切换。例如，当调度器选出的进程仍然是当前进程时，就可以省去实际的上下文切换，从而减少不必要的系统开销。

    

2. 列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点：

- 1\. **多处理器调度与负载均衡。** 本实验中的 ucore 仅支持单 CPU 核心，所有可运行进程由一个全局运行队列管理，没有涉及多处理器环境下的任务分配、进程迁移以及不同 CPU 核心之间的负载均衡问题。

- 2\. **实时调度算法。** 本实验实现的 RR 和 Stride 主要关注进程之间 CPU 使用时间的分配，没有考虑任务的截止时间、响应时间和实时性要求，也没有实现 EDF（最早截止时间优先）或 RMS（速率单调调度）等实时调度算法。

- 3\. **死锁的预防、避免与检测。** 实验中提到了进程获取锁失败后进入等待状态等情况，但没有进一步实现死锁预防、银行家算法、死锁检测及恢复等机制。

- 4\. **进程间通信机制。** 本实验主要关注进程的创建、运行和调度，没有深入实现管道、消息队列和共享内存等进程间通信机制，也没有系统分析不同 IPC 方式的适用场景及性能差异。

- 5\. **优先级反转及其处理。** 本实验通过 Stride 算法实现了根据进程优先级分配 CPU 时间，但没有涉及多个进程竞争共享资源时可能出现的优先级反转问题，也没有实现优先级继承、优先级天花板等解决机制。

### AI 协作开发的经验

1. **结合真实代码和日志定位问题。** 排查 `make grade` 卡住时，提供 `proc.c`、`trap.c`、`grade.sh`、`inject.py` 和实际串口日志，最终定位到 `init_main()` 末尾的无限循环阻止了内核结束流程，修复后评分正常完成。

2. **提示词中明确接口和约束。** 实现 Challenge1 六种调度算法时，明确要求基于 `sched_class` 五个接口、遵守抢占和时间片规则、保留原有 RR/Stride、不修改评分脚本，并指定 `Makefile` 的 `SCHED` 切换方式，使生成的代码能直接接入框架。

3. **用真实测试发现问题。** 编写 `schedbench` 和自动化脚本运行后，发现 RR/Stride 的等待时间统计一直为 0，追踪到 `enqueue/dequeue` 没有调用统计钩子，补上后重新运行验证；还发现串口 `100 ticks` 输出会打断 `RESULT` 行，在脚本中做了过滤处理。

---

