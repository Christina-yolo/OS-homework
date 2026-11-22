# Lab4 提示词

---

# 第一部分：Lab4 功能模块一「虚拟内存页操作」

## [PROMPT]

任务
在当前打开的Lab4工程根目录中完成Lab4功能模块一「虚拟内存页操作」。在 `kern/mm/pmm.c` 的 `//LAB4 function1 YOUR CODE` 处实现 `page_insert()` 和 `page_remove()`两个核心函数。
直接编辑项目文件。先检查 Lab4 已有实现和前置依赖，补齐仍为空的 `lab2`、`lab3` 标记处所需的旧实验代码，再实现模块一。用 `refs/` 下的源文件作参考，迁移到 Lab4 对应位置。模块二、三的进程创建、调度和切换由其他任务完成。保留课程测试与断言。

输出要求
运行已有工具链下可执行的验证。回复列出实际修改、命令、关键输出和失败原因。说明已观察到的结果，未运行的项目注明原因。

## [RELY]

工程和前置代码
- 这部分主要在kern/mm/pmm.c中完成，页表和物理页相关的定义可以查看同目录下的头文件。
- 工程中还留有Lab2、Lab3的空缺，需要先补齐。"refs/"中提供了内存初始化、Best-Fit分配器和Trap的参考代码，迁入时注意与Lab4的内存布局、头文件和接口对应。参考文件不用修改，原有的测试和断言也要保留。
- 内核启动时会在pmm_init()中初始化物理内存，并检查分配器和页表操作是否正确，可以根据这些检查的输出判断前置代码是否接好。

页表接口
- lab4使用Sv39三级页表。可以通过get_pte()查找某个虚拟地址对应的页表项：最后一个参数为0时只查找，为 1时会在需要时分配页表。虚拟地址可能带有页内偏移，不一定按页对齐。
- 建立映射时，可以用pte_create()生成页表项，用pte2page()找到原来映射的物理页。修改映射时要维护好引用计数：同一页重复映射不能多算引用，旧页也只有在没有其他映射使用时才能释放。权限按本次传入的perm更新，修改页表后记得刷新对应的TLB。
- 另外要注意内存不足的情况。如果创建页表进行到一半失败，需要回收这次已经申请的页，不能留下未完成的页表，也不能影响原有映射。

## [GUARANTEE]

首先注意保持`kern/mm/pmm.h`的公开接口，然后再在`kern/mm/pmm.c`中实现以下两个函数。确有必要时可以增加文件内`static`辅助函数。

```c
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);
void page_remove(pde_t *pgdir, uintptr_t la);
```

## [SPECIFICATION]

1.page_insert

Pre-Condition：`pgdir` 指向有效的 Sv39 页表根，`page` 是已由物理页管理器分配且仍可用的 `Page`，`la` 位于本实验用普通 4 KiB 页管理的地址范围内。
Post-Condition：成功返回`0`。`la`所在虚拟页映射到 `page`，PTE 使用本次`perm`和`PTE_V`，引用计数与实际映射一致。失败返回`-E_NO_MEM`，原有映射、数据页引用和空闲页数保持原值。
Case 1 新建映射：末级项无效时，目标页引用加一，写入新 PTE 并使该地址的旧翻译失效。
Case 2 同页重映射：原 PTE 已指向同一 `Page` 时，引用计数和空闲页数保持不变。按本次权限重写 PTE 并刷新 TLB，避免旧权限位残留。
Case 3 换页映射：目标页引用加一。安装新 PTE 并刷新 TLB，旧页的引用减一，减到零才释放。旧页若仍有其他地址引用，其他映射继续有效。
Case 4 内存不足：先取得 PTE 地址，再调整数据页引用。若缺两级页表且只能分配一级，归还本次临时申请的页表页，保留已有中间页表和其他映射。

2.page_remove

Pre-Condition：`pgdir` 有效，`la` 可以没有映射。有效映射的页来自模块所管理的普通4KB数据页。
Post-Condition：`la` 所在虚拟页无有效映射。删除仅消耗一次对应数据页的映射引用。
Case 1 有映射：通过 `get_pte(pgdir, la, 0)` 找到末级项，取得旧 `Page`，清空整个 PTE 并使对应 TLB 项失效。旧页引用减一，减到零才调用 `free_page()`。中间页表由框架的相应路径管理。
Case 2 无映射或重复删除：PTE 地址为 `NULL` 或 `PTE_V` 未置位时直接返回。查找不分配页表页，空闲页数和其他引用保持不变。

---

# 第二部分：Lab4 功能模块二：进程创建及初始化功能实现提示词

我正在完成操作系统实验 Lab4，当前需要实现功能模块二：进程创建及初始化功能。

你必须在项目文件中实际修改代码，而不是只展示代码

请严格按照以下顺序执行：
1. 首先读取并分析所有相关源文件。
2. 梳理六个函数之间的调用关系。
3. 理解项目已有的数据结构、宏、全局变量和接口。
4. 确认所有预留位置以及 lab4 注释。
5. 制定实现方案。
6. 只修改 kern/process/proc.c 中允许修改的代码。
7. 检查所有修改是否符合项目现有设计。
8. 使用 Makefile 执行编译。
9. 如果可以运行，执行相关测试。
10. 根据实际编译和测试结果修复本模块引入的问题。
11. 最后按照指定格式汇报。

禁止事项：
不允许未阅读源码就直接生成代码。
不允许只给出代码而不实际修改项目文件。
不允许修改其他模块来绕过错误。
不允许编造编译成功或测试通过的结果。
不允许擅自改变已有接口和数据结构。
不允许删除原有实验注释。
不允许把尚未验证的实现描述为已经验证成功。

如果发现某个函数已经实现，请先检查其正确性，不要无意义地覆盖。如果发现实验文档和实际代码不一致，请优先以实际项目源码为依据，并向我说明原因。

最终目标是：在不破坏 Lab2、Lab3 已有功能的前提下，正确完成 Lab4 功能模块二，使系统能够初始化进程管理结构，创建 idleproc 和 initproc，并为后续进程调度和上下文切换提供正确的线程控制块、内核栈和首次运行上下文。

## 一、需要读取的文件

优先阅读以下文件，不要在不了解现有代码的情况下直接编写实现：
1. kern/process/proc.c
 重点阅读已经实现的函数和标有 lab4、YOUR CODE 的预留位置。
 查看 alloc_proc、proc_init、kernel_thread、do_fork、copy_thread、copy_mm 的现有实现情况。
  理解各函数之间的调用关系和进程创建流程。
2. kern/process/proc.h
 阅读 struct proc_struct、struct context 和进程状态枚举的定义。
 明确进程控制块中各成员的作用。
 理解内核栈、Trapframe、Context、页目录等成员之间的关系。
3. kern/trap/trap.h
 阅读 struct trapframe 和 struct pushregs 的定义。
 明确 Trapframe 的内存布局以及各寄存器的排列顺序。
4. kern/trap/trapentry.S
 阅读 SAVE_ALL、RESTORE_ALL、__trapret 和 forkrets 等已有汇编实现。
 理解新线程首次运行时如何通过 Trapframe 恢复执行现场。
5. kern/process/entry.S
 阅读 kernel_thread_entry 的实现。
 理解新建内核线程如何获得函数入口和参数，并执行指定函数。
6. kern/mm/vmm.h、kern/mm/vmm.c
 阅读 mm_struct 的定义以及相关地址空间管理接口。
 理解本实验阶段内核线程的地址空间处理方式。
7. kern/mm/pmm.h、kern/mm/pmm.c
 阅读物理页分配、释放以及内核页表相关接口。
 理解内核栈分配和释放所需的接口。
8. libs/list.h
 阅读双向链表的定义和操作函数。
 理解进程链表的初始化、插入和遍历方式。
9. Makefile 和 tools/function.mk
 了解项目使用的交叉编译工具链以及 C、汇编文件的编译方式。
如果上述文件中存在其他与进程创建、内核栈、PID 分配或线程首次运行直接相关的定义，可以进一步阅读，但不要修改无关文件。

## 二、需要实现的函数

本模块需要实现 kern/process/proc.c 中以下六个函数：
1. static struct proc_struct *alloc_proc(void);
2. void proc_init(void);
3. int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
4. int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
5. static void copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf);
6. static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);

### 1. alloc_proc 函数
功能：
负责分配并初始化一个新的进程控制块 proc_struct，从而得到一个干净的进程控制块。
具体要求：
使用项目已有的内存分配接口分配 proc_struct。
正确初始化进程状态。
初始化PID。
初始化运行次数。
初始化内核栈地址。
初始化调度标志need_resched。
初始化父进程指针。
初始化内存管理结构指针 mm。
初始化进程上下文 context。
初始化Trapframe指针。
初始化页目录地址pgdir。
初始化进程标志flags。
初始化进程名称。
正确初始化进程链表节点和哈希链表节点。
特别注意：
1. 必须保证所有成员变量均被正确初始化，不能遗留未定义的字段。
2. 内核线程的 mm 与 pgdir 不能混淆。
3. proc_struct 的内存分配必须使用项目现有接口。
4. 不允许修改 proc_struct 的结构体定义。

### 2. proc_init 函数
功能：
初始化整个进程管理子系统，并负责把当前执行现场包装成 idleproc 并创建第一个真正的内核线程 initproc

具体要求：
初始化全局进程链表 proc_list。
初始化进程哈希表 hash_list。
使用 alloc_proc() 创建 idleproc。
正确设置 idleproc 的 PID。
正确设置 idleproc 的运行状态。
将 idleproc 的内核栈设置为启动阶段已有的 bootstack。
正确设置 current。
更新进程数量统计变量 nr_process。
为 idleproc 设置合适的进程名称。
使用 kernel_thread() 创建第一个真正执行任务的内核线程 initproc。
特别注意：
1. idleproc 是通过当前执行现场初始化的，不是普通的 fork 创建过程。
2. idleproc 与 initproc 的初始化方式不同。
3. current 必须正确指向当前正在运行的进程。
4. 进程链表、哈希表和进程数量必须保持一致。
5. 不要擅自修改现有 PID 分配逻辑。

### 3. kernel_thread 函数
功能：
将普通 C 函数包装成一个可以由操作系统调度执行的内核线程。 负责把函数入口和参数整理成线程首次运行所需的临时上下文
函数接口：
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
具体要求：
定义并初始化临时 Trapframe。
对 Trapframe 进行清零初始化。
设置新线程首次执行时的寄存器状态。
将函数入口地址 fn 保存到合适的寄存器中。
将函数参数 arg 保存到合适的寄存器中。
正确设置 sstatus 对应的状态位。
设置 SPP、SPIE、SIE 等相关状态。
设置 epc，使新线程首次运行时进入 kernel_thread_entry。
调用 do_fork() 完成线程创建。
返回新线程的 PID 或错误码。
特别注意：
1. 必须结合 kernel_thread_entry 的实际汇编实现确定函数入口和参数保存位置。
2. 不能随意改变 Trapframe 的寄存器布局。
3. sstatus 的设置必须符合 RISC-V 特权级切换要求。
4. 必须保证新线程第一次运行时能够正确执行 fn(arg)。

### 4. do_fork 函数
功能：
负责完成新线程的创建，将进程控制块、内核栈、Trapframe、上下文信息等资源组织起来，使新线程成为系统中可以被调度的执行实体。
函数接口：
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
具体要求：
按照正确的资源分配和初始化顺序完成以下工作：
1. 调用 alloc_proc() 分配新的进程控制块。
2. 设置新进程的父进程指针。
3. 为新进程分配内核栈。
4. 调用 copy_mm() 处理地址空间。
5. 调用 copy_thread() 初始化新进程的 Trapframe 和 Context。
6. 为新进程分配唯一 PID。
7. 将新进程加入进程链表和哈希表。
8. 设置进程状态为 PROC_RUNNABLE。
9. 更新进程数量。
10. 返回新进程 PID。
错误处理要求：
如果进程控制块分配失败，应返回 -E_NO_MEM。
如果内核栈分配失败，应释放已经分配的进程控制块。
如果地址空间处理失败，应释放已经分配的资源。
其他初始化步骤失败时，也必须进行相应资源清理。
不能留下未挂接或部分挂接的进程控制块。
不能造成内核栈、PCB 或其他资源泄漏。
特别注意：
1. 资源分配和链表挂接的顺序必须正确。
2. 不应在资源初始化完成之前将进程加入全局链表。
3. PID 必须保证唯一。
4. 新线程创建成功后必须处于 PROC_RUNNABLE 状态。
5. 必须结合项目现有的 get_pid()、wakeup_proc() 等接口理解其实际用途，不能擅自改变现有设计。

### 5. copy_thread 函数
功能：
负责将父线程提供的 Trapframe 复制到新线程自己的内核栈中，并构造新线程首次运行所需的 Context。
函数接口：
static void copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf);
具体要求：
根据新进程的内核栈地址计算 Trapframe 的存放位置。
将传入的 Trapframe 完整复制到新线程的内核栈中。
将新线程的 Trapframe 指针保存到 proc->tf。
根据实验要求正确设置子线程的返回值寄存器 a0。
正确设置新线程的 Context。
将 context.ra 设置为 forkret。
将 context.sp 设置为新线程 Trapframe 对应的栈位置。

特别注意：
1. 必须理解 proc->kstack、proc->tf 和 proc->context.sp 三者之间的关系。
2. Trapframe 必须位于新线程自己的内核栈中，不能直接使用父线程的 Trapframe 地址。
3. 必须保证首次运行时能够通过 forkret、forkrets 和 __trapret 正确恢复 Trapframe。
4. 不能随意修改 Context 的结构体布局。
5. 必须结合现有汇编代码确认 Context 的栈指针和返回地址设置方式。

### 6. copy_mm 函数
功能：
在当前实验阶段承担地址空间处理接口的占位作用
具体要求：
根据当前实验阶段的线程创建方式处理地址空间。
理解 clone_flags 的作用。
正确处理 proc->mm。
对于当前创建的内核线程，不进行真正的用户地址空间复制。
正确处理内核线程共享内核地址空间的情况。
保持函数接口完整，为后续用户进程实验保留扩展能力。
特别注意：
1. 当前 Lab4 阶段主要创建内核线程。
2. 内核线程共享内核地址空间。
3. proc->mm 与 proc->pgdir 的含义不同。
4. 不能因为当前不进行用户地址空间复制，就删除或绕过该函数。

## 三、函数接口声明

本模块必须遵循以下已有接口：

1. 进程控制块：
struct proc_struct

2. 进程上下文：
struct context

3. Trapframe：
struct trapframe

4. 线程创建接口：
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);

5. 进程创建接口：
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);

6. 线程入口：
kernel_thread_entry

7. 首次运行恢复函数：
forkret
forkrets
__trapret

## 四、实现约束和可用接口

实现时必须遵循以下约束：
1. 必须使用项目当前的 RISC-V64 位 C 语言和汇编环境。
2. 必须遵循现有 proc_struct 和 context 的实际内存布局。
3. 必须使用项目现有的内存分配、释放接口。
4. 必须使用项目现有的进程链表和哈希表管理机制。
5. 必须使用现有 PID 分配机制，不能自行设计新的 PID 管理方式。
6. 必须保证进程创建过程中资源分配与释放正确配对。
7. 必须保证新线程的 Trapframe 位于其自身内核栈中。
8. 必须保证新线程首次运行能够正确进入 kernel_thread_entry。
9. 必须保证新线程的函数参数能够正确传递。
10. 必须保证进程状态、进程数量、链表信息保持一致。
11. 不允许自行引入新的全局变量或数据结构。
12. 不允许修改已有函数签名。
13. 不允许修改 proc_struct、context、trapframe 的结构体定义。
14. 不允许通过删除原有功能、绕过初始化流程或修改其他模块来规避问题。

可使用的已有接口包括但不限于：
内存管理：kmalloc()、kfree()、memset()、memcpy()。
物理页管理：alloc_pages()、free_pages()、page2kva()、kva2page()。
进程管理：set_proc_name()、find_proc()、get_pid()、wakeup_proc()。
链表管理：list_init()、list_add()、list_next()。
状态和寄存器：read_csr(sstatus)、SSTATUS_SPP、SSTATUS_SPIE、SSTATUS_SIE。
内核线程入口：kernel_thread_entry、forkret、forkrets、__trapret。
页表管理：boot_pgdir_pa、bootstack。
及struct proc_struct、struct context、struct trapframe、list_entry_t、proc_list、hash_list、idleproc、initproc、current、nr_process等已有接口与符号。
必须先阅读这些接口的具体实现和定义，确认实际参数、返回值及使用方式后再进行调用，不允许凭经验猜测。

## 五、修改过程中必须满足的要求和限制

1. 只允许修改 kern/process/proc.c 中与本功能模块相关的预留实现位置。
2. 不允许修改 kern/process/proc.h 中的结构体定义和其他接口。
3. 不允许修改 kern/trap/trap.h 中的 Trapframe 定义。
4. 不允许修改 kern/trap/trapentry.S 中已有的上下文保存和恢复逻辑。
5. 不允许修改 kern/process/entry.S 中的 kernel_thread_entry。
6. 不允许修改 kern/process/switch.S 中的上下文切换逻辑。
7. 不允许修改其他模块的函数来规避当前模块的问题。
8. 不允许擅自引入新的全局变量、数据结构或额外的上下文保存机制。
9. 不允许改变已有进程控制块和 Trapframe 的内存布局。
10. 尽量保持原有代码结构、宏定义和注释，不许修改任何无关代码。
11. 必须保留原有 lab4 注释，并将对应的模块2的YOUR CODE 按项目要求替换为2510820。
12. 如果发现项目已有实现与实验文档描述存在差异，必须先说明差异，再结合实际源码决定实现方式，不能直接覆盖原有设计。

## 六、完成后的检查要求

完成代码后，请执行以下检查：
1. 检查 alloc_proc() 是否初始化了全部必要成员。
2. 检查 proc_init() 是否正确初始化进程链表和哈希表。
3. 检查 idleproc 是否正确继承当前执行现场。
4. 检查 initproc 是否通过 kernel_thread() 正确创建。
5. 检查 kernel_thread() 是否正确构造临时 Trapframe。
6. 检查 sstatus、epc、a0、s0、s1 等寄存器设置是否正确。
7. 检查 do_fork() 是否按照正确顺序分配和初始化资源。
8. 检查所有失败路径是否正确释放已分配资源。
9. 检查 PID 是否唯一。
10. 检查新进程是否正确加入进程链表和哈希表。
11. 检查新进程是否被正确设置为 PROC_RUNNABLE。
12. 检查 copy_thread() 是否将 Trapframe 复制到新线程自己的内核栈。
13. 检查 proc->tf 和 proc->context.sp 是否指向正确位置。
14. 检查 context.ra 是否正确指向 forkret。
15. 检查首次运行时是否能够沿着 forkret -> forkrets -> __trapret -> kernel_thread_entry 的路径执行。
16. 检查 copy_mm() 是否符合当前内核线程共享地址空间的实验要求。
17. 检查是否存在内存泄漏、重复释放、链表错误和状态不一致问题。
18. 使用项目现有 Makefile 执行编译检查。
19. 如果项目提供运行测试，尽可能执行相关测试。

如果编译失败，请根据实际报错分析原因，只修复本模块引入的问题，不允许通过修改其他任何模块和函数来规避错误。
如果无法运行测试，必须明确说明具体原因，并提供可以手动验证的步骤。

## 七、最终回答格式

完成后，按照以下格式向我汇报：

### 1. 读取的文件
列出实际阅读的文件及其作用。

### 2. 实现的功能
分别说明以下六个函数的最终实现思路：
alloc_proc()
proc_init()
kernel_thread()
do_fork()
copy_thread()
copy_mm()

### 3. 修改的代码
给出 kern/process/proc.c 中实际修改后的完整相关代码。

### 4. 关键实现分析
重点解释：
进程控制块初始化过程。
idleproc 和 initproc 的创建过程。
Trapframe 的构造与复制过程。
内核栈的分配和使用。
Context 的初始化方式。
kernel_thread_entry 如何获得函数入口和参数。
forkret、forkrets 和 __trapret 之间的首次运行调用关系。
进程创建失败时的资源清理过程。
mm 和 pgdir 的区别及当前实验阶段的处理方式。

### 5. 编译检查结果
说明：
是否编译成功。
使用了什么编译命令。
是否出现警告或错误。
如果失败，列出具体错误及原因；如果因为模块三的未完整部分导致未成功，可以在不改变现有的代码的情况下创建测试副本，并在其中实现必要函数和接口，不要影响现有代码也不要把测试用的代码加进现有代码里，确保最后任务模块三的内容还是原样。
对本模块引入的问题进行了哪些修复。

### 6. 修改范围确认
明确列出实际修改过的文件，并确认没有修改以下内容：
proc.h
trap.h
trapentry.S
entry.S
switch.S
等其他任何不属于本模块的文件。

### 7. 总结
本次实现了哪些功能。
每个功能的主要作用。
编译是否通过。
运行测试是否通过。

### 8. 实际修改的地方
最后单独列出所有实际修改的位置、对应函数和实现内容，方便我检查代码。

---

# 第三部分：Lab4 功能模块三「进程调度」

请在现有 Lab4 工程中实现
“功能模块三：进程调度”的 4 个函数，代码必须能直接用项目内的 Makefile 交叉编译通过。

【实验背景】
- 架构：RISC-V 64，Sv39 分页，satp 采用 SATP_MODE_SV39 编码。
- 前置：Lab2/Lab3 已完成；Lab4 模块一（page_insert/page_remove）与模块二
  （alloc_proc/proc_init/kernel_thread/do_fork/copy_thread/copy_mm）已完成。
- 现状：idleproc（pid=0）已创建并作为 current，need_resched=1；initproc（pid=1，
  PROC_RUNNABLE）已挂入 proc_list；idleproc 本身不在 proc_list 中。
- 首次运行链路：新线程 context.ra = forkret → forkrets → __trapret → kernel_thread_entry。
- 调度策略：本阶段采用最简单的 FIFO/RR，只选择 PROC_RUNNABLE。

【要实现的位置与函数】
1. void cpu_idle(void)                                     // kern/process/proc.c
2. void schedule(void)                                     // kern/schedule/sched.c
3. void proc_run(struct proc_struct *proc)                 // kern/process/proc.c
4. void switch_to(struct context *from, struct context *to) // kern/process/switch.S（汇编）

【必须依赖的符号与接口】
- 全局变量：current、idleproc、proc_list
- 状态宏：PROC_RUNNABLE、PROC_UNINIT、PROC_SLEEPING、PROC_ZOMBIE
- 字段：proc->need_resched、proc->state、proc->pid、proc->pgdir、proc->context
- 中断：local_intr_save(intr_flag)、local_intr_restore(intr_flag)
- 页表：boot_pgdir_pa、flush_tlb()；satp 的构造必须与 kern/mm/pmm.c 中 enable_paging()
  一致：0x8000000000000000 | (pgdir >> RISCV_PGSHIFT)；禁止使用 libs/riscv.h 中
  Sv32 遗留的 lsatp()。
- 链表：list_next()、le2proc()
- 汇编约定：a0=from、a1=to；只保存/恢复 ra、sp、s0-s11
- 首次运行：forkret、forkrets、__trapret

【功能与语义要求】
1. cpu_idle：
   - 作为 idleproc 的执行主体，无限循环；
   - 若 current->need_resched != 0，调用 schedule()；
   - 否则空转（可用 wfi 或忙等，逻辑等价即可）。
2. schedule：
   - 用 local_intr_save 进入临界区；
   - 将 current->need_resched 清零；
   - 在 proc_list 中查找下一个 PROC_RUNNABLE：current 不是 idleproc 时从 current 节点的
     下一个节点开始扫描（RR），current 是 idleproc 时从链表头开始扫描；
   - 找不到就绪进程时 next = idleproc；
   - 若 next != current，调用 proc_run(next)；
   - 用 local_intr_restore 退出临界区。
3. proc_run：
   - 断言 proc != NULL 且 proc->state == PROC_RUNNABLE；
   - 进入临界区；保存 prev = current，再设置 current = proc；
   - 按 Sv39 格式将 satp 写为 proc->pgdir，并调用 flush_tlb()；
   - 调用 switch_to(&prev->context, &proc->context)；
   - 退出临界区（注意 switch_to 正常不会返回原线程的普通路径）。
4. switch_to（汇编）：
   - 按 struct context 布局（ra, sp, s0-s11，偏移 0、8、16…104）保存 from；
   - 从 to 恢复同名寄存器；
   - ret 跳到 to->context.ra（即 forkret）；
   - 不修改调度策略、不碰页表。

【约束与易错点】
- 切换全过程必须关中断，防止 current / 页表 / 现场不一致；
- satp 必须使用 Sv39 构造，不能使用 lsatp；
- switch_to 只做上下文保存恢复，不做任何调度判断；
- 新线程第一次运行依赖 copy_thread 预设的 ra=forkret + trapframe 恢复，不要额外处理；
- 找不到就绪进程必须保底 idleproc，避免死循环/空指针；
- 所有页表更新后必须 flush_tlb。

【输出要求】
- 分别给出 4 个函数的完整可编译代码（C 与汇编），标明所在文件；
- 每个函数后附 3-5 行设计说明；
- 最后列出调试常见崩溃点（satp 写错、未关中断、switch_to 寄存器漏存、idleproc 未保底）
  及对应排查方法；
- 严格贴合 uCore step-by-step RISC-V 实验代码风格，不要编造不存在的接口。

【验收标准】
- make 交叉编译通过，无新增错误；
- QEMU 中能完成 idleproc → initproc 的首次切换并正确打印 init 线程输出；
- initproc 返回后进入 do_exit（当前实验未实现，panic 属预期）。
