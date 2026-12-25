# Lab6 实验报告提示词

## 一、功能模块一：调度器框架准备、代码更新与理解

```text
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

## 二、功能模块二：Round Robin 调度算法

````markdown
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

## 三、功能模块三：Stride Scheduling 调度算法

```markdown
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
