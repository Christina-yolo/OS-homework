# lab4 实验报告

# 实验报告

## 实验基本信息

|项目|内容|
|---|---|
|**实验名称**|Lab 4: 进程管理|
|**小组成员**|2510725\-杨欣媛、2510820\-侯思佳、2514207\-姜雨涵|
|**完成日期**|2026\-11\-20|

### 小组分工

练习分工

|成员|负责的练习/模块|
|---|---|
|2510725\-杨欣媛|功能模块三：进程调度<br>Challenge 2\-2|
|2510820\-侯思佳|功能模块二：进程创建及初始化功能<br>Challenge 1|
|2514207\-姜雨涵|功能模块一：虚拟内存页操作功能<br>Challenge 2\-1|

实验报告分工

|成员|负责的练习/模块|
|---|---|
|2510725\-杨欣媛|实验目的<br>功能模块三：进程调度<br>Challenge 2\-2<br>实验总结与收获|
|2510820\-侯思佳|功能模块二：进程创建及初始化功能<br>Challenge 1<br>实验总结与收获|
|2514207\-姜雨涵|功能模块一：虚拟内存页操作功能<br>Challenge 2\-1<br>实验整体逻辑分析|

---

## 一、实验目的

本实验的主要目的是：

1. 了解虚拟内存管理的基本结构，掌握虚拟内存的组织与管理方式

2. 了解内核线程创建/执行的管理过程

3. 了解内核线程的切换和基本调度过程

---

## 二、实验环境

你们使用的 AI 工具

|成员|AI 编程工具|底层模型|备注|
|---|---|---|---|
|2510725\-杨欣媛|Claude Code（终端 Agent）|DeepSeek\-V4\-Flash<br>||
|2510820\-侯思佳|Claude Code|DeepSeek\-V4\-Flash||
|2514207\-姜雨涵|codex|Gpt 6\.1\-sol||

---

## 三、实验整体逻辑分析

### 2\.1 本章节的逻辑主线

- 本实验主要是围绕内核线程的创建与运行展开，按照“维护内存映射 → 创建线程 → 调度并切换线程”的顺序，逐步建立基本的进程管理机制。前面的实验已经提供物理内存分配和中断处理能力，本实验进一步解决如何记录多个线程的状态、为它们准备运行现场，以及如何把 CPU 交给指定线程执行的问题。

- 本章将内核启动时的执行现场组织成空闲线程`idleproc`，再创建具有独立内核栈的`initproc`。随后，调度器选择可运行线程，通过保存旧线程、恢复新线程的寄存器现场，使`initproc` 执行指定函数。实验中的内核线程共享内核地址空间，虚拟内存相关功能为它们提供内存访问和地址空间管理基础。

### 2\.2 功能的逐步实现

1. **功能模块一：虚拟内存页操作功能。**

本模块负责建立、更新和撤销虚拟页到物理页的映射，主要实现 `kern/mm/pmm.c` 中的两个函数。

- `page_insert()` 建立或更新映射，设置访问权限，维护物理页引用计数。

- `page_remove()` 删除映射，减少引用计数，在引用归零时释放物理页。

实现时需要处理新建映射、同一物理页的权限更新、替换为其他物理页、重复删除和页表分配失败等情况，同时保持页表内容、引用计数和 TLB 状态一致。本模块通过已有的页表查找和物理页管理接口工作，为后续地址空间相关操作提供可靠基础。

2. **功能模块二：进程创建与初始化。**

    有了内存管理基础，接下来需要把一块控制结构和内核栈组织成能够参与调度的线程。本模块主要实现 `kern/process/proc.c` 中的六个函数。

    - `alloc_proc()` 分配进程控制块，初始化状态、标识和运行现场等字段。

    - `proc_init()` 初始化进程管理结构，将当前执行现场组织成 `idleproc`，并创建 `initproc`。

    - `kernel_thread()` 将线程入口函数和参数组织成初始Trap frame，再调用`do_fork()`。

    - `do_fork()` 组织控制块、内核栈和运行现场，分配 PID，将线程登记到管理结构并设为可运行状态，失败时清理已申请资源。

    - `copy_thread()` 把Trap frame 放入新线程的内核栈，并设置首次切换所需的上下文。

    - `copy_mm()` 保留地址空间处理接口，本实验的内核线程使用共享的内核地址空间。

    这个阶段完成后，调度器才能找到具有完整运行条件的线程。线程创建过程中，内存管理模块提供控制块和内核栈所需的空间，`copy_thread()` 则为后续上下文恢复准备入口。

3. **功能模块三：进程调度与上下文切换。**

线程创建并登记后，还需要通过调度和现场切换才能真正执行。本模块实现四个函数。

- `cpu_idle()` 在空闲循环中检查调度标记，需要调度时调用 `schedule()`。

- `schedule()` 从进程链表中选择下一个可运行线程，找不到时选择 `idleproc`。

- `proc_run()` 在中断保护下更新当前线程，切换页表并调用底层切换函数。

- `switch_to()` 保存旧线程、恢复新线程的ra，sp 和 s0\~s11，完成CPU执行现场的切换。

新线程首次被选中后，会沿着模块二准备的 `forkret → forkrets → __trapret` 路径恢复现场，再进入 `kernel_thread_entry`，最终调用指定的线程函数。因此，调度模块依赖线程创建模块提供完整的控制块、内核栈和初始上下文，二者共同完成从创建`initproc`到执行`init_main()`的全过程。

---

## 四、实验内容与实现

### 功能模块一：虚拟内存页操作功能

**负责人：****2514207\-姜雨涵**

#### 模块功能描述

**需要实现/修改的函数：**

```C
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);
void page_remove(pde_t *pgdir, uintptr_t la);
```

**功能说明：**

1. 本模块负责维护虚拟地址到物理页的映射，是Lab4虚拟内存管理的基础。通过建立、更新和删除页表映射，同步维护物理页引用计数，并刷新对应的TLB缓存，使CPU使用更新后的地址转换结果。

2. 需要处理的主要场景包括以下几种。

    - **建立新映射**。将指定虚拟地址所在的页映射到目标物理页，设置权限并增加物理页引用计数。

    - **更新已有映射**。原地址映射到同一物理页时更新权限，引用计数保持不变。原地址映射到其他物理页时替换映射，调整新旧物理页的引用计数。

    - **撤销映射**。清除有效页表项，减少物理页引用计数，引用归零时释放该物理页。地址未映射或重复删除时安全返回。

    - **处理内存不足**。创建中间级页表失败时返回错误，正确处理本次申请的资源，避免留下不完整映射。

本模块通过 `get_pte()` 查找或创建页表项，通过物理内存管理模块提供的分配、释放及引用计数接口管理物理页，并调用 `tlb_invalidate()` 刷新地址转换缓存。它为后续线程地址空间管理提供基础，同时由 `check_pgdir()`、\`check\_boot\_pgdir\(\)\` 等框架自检验证映射行为。

#### 最终提示词

该模块的spec：

```C++
**spec**
**1. page_insert()**
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);
在页表pgdir中，将虚拟地址la所在的页映射到物理页page，权限设为perm。
使用get_pte(pgdir, la, 1) 获取页表项，需要时创建中间页表。
如果原来没有映射，通过 page_ref_inc(page) 增加引用。
如果原来已经映射到page，只更新权限，引用计数不变。
如果原来映射到其他页，增加新页的引用，使用 pte_create(page2ppn(page), perm) 更新页表项，并调用 tlb_invalidate(pgdir, la)。随后通过 page_ref_dec() 减少旧页引用，降为零时调用 free_page()。
成功返回 0；页表分配失败时返回 -E_NO_MEM。失败时应回收本次临时申请的页表页，保持原有映射、引用计数和空闲页数不变。
**2. page_remove()**
void page_remove(pde_t *pgdir, uintptr_t la);
删除页表pgdir中虚拟地址la所在页的映射。
使用get_pte(pgdir, la, 0) 查找页表项，不创建新页表。
如果没有对应页表项，或页表项未设置 PTE_V，直接返回。
如果存在映射，通过 pte2page() 保存对应物理页，清空页表项，再调用 tlb_invalidate(pgdir, la)。
使用 page_ref_dec() 减少该页的一次引用，降为零时调用 free_page()，保留中间页表。
重复删除不影响空闲页数和其他映射。
3. 两个函数均应支持带页内偏移的la，并保持pmm.h中的接口不变。
```

以下是经过迭代优化后，最终成功实现该功能的提示词：

```Plain Text
[PROMPT]
**任务**
在当前打开的Lab4工程根目录中完成Lab4功能模块一「虚拟内存页操作」。在 `kern/mm/pmm.c` 的 `//LAB4 function1 YOUR CODE` 处实现 `page_insert()` 和 `page_remove()`两个核心函数。
直接编辑项目文件。先检查 Lab4 已有实现和前置依赖，补齐仍为空的 `lab2`、`lab3` 标记处所需的旧实验代码，再实现模块一。用 `refs/` 下的源文件作参考，迁移到 Lab4 对应位置。模块二、三的进程创建、调度和切换由其他任务完成。保留课程测试与断言。

**输出要求**
运行已有工具链下可执行的验证。回复列出实际修改、命令、关键输出和失败原因。说明已观察到的结果，未运行的项目注明原因。

[RELY]
**工程和前置代码**
- 这部分主要在kern/mm/pmm.c中完成，页表和物理页相关的定义可以查看同目录下的头文件。
- 工程中还留有Lab2、Lab3的空缺，需要先补齐。"refs/"中提供了内存初始化、Best-Fit分配器和Trap的参考代码，迁入时注意与Lab4的内存布局、头文件和接口对应。参考文件不用修改，原有的测试和断言也要保留。
- 内核启动时会在pmm_init()中初始化物理内存，并检查分配器和页表操作是否正确，可以根据这些检查的输出判断前置代码是否接好。
**页表接口**
- lab4使用Sv39三级页表。可以通过get_pte()查找某个虚拟地址对应的页表项：最后一个参数为0时只查找，为 1时会在需要时分配页表。虚拟地址可能带有页内偏移，不一定按页对齐。
- 建立映射时，可以用pte_create()生成页表项，用pte2page()找到原来映射的物理页。修改映射时要维护好引用计数：同一页重复映射不能多算引用，旧页也只有在没有其他映射使用时才能释放。权限按本次传入的perm更新，修改页表后记得刷新对应的TLB。
- 另外要注意内存不足的情况。如果创建页表进行到一半失败，需要回收这次已经申请的页，不能留下未完成的页表，也不能影响原有映射。
    
[GUARANTEE]
     首先注意保持`kern/mm/pmm.h`的公开接口，然后再在`kern/mm/pmm.c`中实现以下两个函数。确有必要时可以增加文件内`static`辅助函数。

```c
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);
void page_remove(pde_t *pgdir, uintptr_t la);
```

[SPECIFICATION]

**1.page_insert**

**Pre-Condition**：`pgdir` 指向有效的 Sv39 页表根，`page` 是已由物理页管理器分配且仍可用的 `Page`，`la` 位于本实验用普通 4 KiB 页管理的地址范围内。
**Post-Condition**：成功返回`0`。`la`所在虚拟页映射到 `page`，PTE 使用本次`perm`和`PTE_V`，引用计数与实际映射一致。失败返回`-E_NO_MEM`，原有映射、数据页引用和空闲页数保持原值。
**Case 1 新建映射**：末级项无效时，目标页引用加一，写入新 PTE 并使该地址的旧翻译失效。
**Case 2 同页重映射**：原 PTE 已指向同一 `Page` 时，引用计数和空闲页数保持不变。按本次权限重写 PTE 并刷新 TLB，避免旧权限位残留。
**Case 3 换页映射**：目标页引用加一。安装新 PTE 并刷新 TLB，旧页的引用减一，减到零才释放。旧页若仍有其他地址引用，其他映射继续有效。
**Case 4 内存不足**：先取得 PTE 地址，再调整数据页引用。若缺两级页表且只能分配一级，归还本次临时申请的页表页，保留已有中间页表和其他映射。

**2.page_remove**

**Pre-Condition**：`pgdir` 有效，`la` 可以没有映射。有效映射的页来自模块所管理的普通4KB数据页。
**Post-Condition**：`la` 所在虚拟页无有效映射。删除仅消耗一次对应数据页的映射引用。
**Case 1 有映射**：通过 `get_pte(pgdir, la, 0)` 找到末级项，取得旧 `Page`，清空整个 PTE 并使对应 TLB 项失效。旧页引用减一，减到零才调用 `free_page()`。中间页表由框架的相应路径管理。
**Case 2 无映射或重复删除**：PTE 地址为 `NULL` 或 `PTE_V` 未置位时直接返回。查找不分配页表页，空闲页数和其他引用保持不变。

```

---

### 功能模块二：进程创建及初始化功能

**负责人：2510820\-侯思佳**

#### 模块功能描述

**需要实现/修改的函数：**

```C
// 列出本模块涉及的所有函数签名
void example_function(void);
int another_function(int arg);
```

**功能说明：**

本模块在整个系统中的作用：

本模块主要负责 uCore 操作系统中的进程创建与初始化，是连接进程管理和后续进程调度的重要部分。通过本模块，需要使操作系统从原本的单一执行流发展为能够创建、管理多个内核线程的系统。

主要需要处理以下几个场景：

1. **进程控制块的创建与初始化：** 通过 `alloc_proc()` 分配并初始化进程控制块 `proc_struct`，为新进程提供独立的管理信息，确保各成员变量具有合理的初始值。

2. **进程管理环境的初始化：** 通过 `proc_init()` 初始化进程链表、哈希表等全局管理结构，并将系统启动时的当前执行上下文包装为第 0 个内核线程 `idleproc`，同时创建第一个真正的内核线程 `initproc`。

3. **内核线程的创建：** 通过 `kernel_thread()` 构造临时的 Trapframe，保存内核线程的函数入口、参数和必要的状态信息，再调用 `do_fork()` 完成线程创建。

4. **进程资源的分配与管理：** 通过 `do_fork()` 完成 PCB 分配、内核栈分配、地址空间处理、线程上下文初始化、PID 分配以及进程链表挂接等操作，使新线程成为可以参与调度的进程。

5. **线程首次运行现场的构造：** 通过 `copy_thread()` 将 Trapframe 放置在新线程自己的内核栈中，并初始化 `context`，使线程第一次被调度时能够沿着正确的执行路径启动。

6. **地址空间处理：** 通过 `copy_mm()` 处理新线程的内存管理信息。由于当前实验主要创建共享内核地址空间的内核线程，因此暂时不需要真正复制用户地址空间，但需要按照实验要求完成相应处理。

本模块与其他模块的交互关系：

- **与内存管理模块交互：** 使用 `kmalloc()`、`kfree()`、`alloc_pages()`、`free_pages()` 等接口分配和释放 PCB 及内核栈资源。

- **与 Trap 模块交互：** 使用 `struct trapframe` 保存线程首次运行所需的寄存器状态，并通过 `forkret`、`forkrets`、`__trapret` 等已有执行路径完成首次运行现场的恢复。

- **与进程调度模块交互：** 创建完成的线程需要正确设置状态并加入进程链表，供后续 `schedule()`、`proc_run()` 等函数选择和切换。

- **与上下文切换模块交互：** 通过 `struct context` 保存线程切换所需的寄存器信息，为后续 `switch_to()` 提供正确的上下文。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的SPEC：

```Markdown
**一、功能目标**
实现 uCore Lab4 中的进程创建及初始化功能，使操作系统具备基本的内核线程创建和管理能力，为后续进程调度与上下文切换提供基础。
**二、实现内容**
在 kern/process/proc.c 中完成以下六个函数：
alloc_proc()：分配并初始化进程控制块 PCB。
proc_init()：初始化进程管理结构，创建并初始化 idleproc 和 initproc。
kernel_thread()：构造临时 Trapframe，将指定函数及参数包装为内核线程。
do_fork()：完成新线程的 PCB、内核栈、PID、上下文及进程链表等初始化。
copy_thread()：将 Trapframe 复制到新线程内核栈，并初始化首次运行所需的 Context。
copy_mm()：处理新线程的地址空间信息，满足当前内核线程共享地址空间的要求。
**三、实现要求**
正确初始化 PCB 的各项成员及进程管理全局数据结构。
正确创建 idleproc 和 initproc。
保证新线程的内核栈、Trapframe 和 Context 初始化正确。
保证新线程能够通过 forkret、forkrets 和 __trapret 完成首次运行。
正确处理 PID 分配、进程状态、链表挂接及进程数量统计。
对资源分配失败的情况进行正确处理，避免内存泄漏和状态不一致。
遵循现有数据结构、接口和 RISC-V 调用约定。
**四、实现限制**
只允许修改 kern/process/proc.c 中模块二对应的预留位置。
不修改已有结构体定义、函数接口及其他模块代码。
不破坏 Lab2、Lab3 已有功能。
**五、验收标准**
六个函数均按照实验要求正确实现。
idleproc 和 initproc 能够正确创建和初始化。
新线程的 PCB、内核栈、Trapframe 和 Context 状态正确。
进程管理链表、PID 和进程状态保持一致。
资源分配失败时能够正确清理。
使用项目 Makefile 完成编译检查，并尽可能进行运行测试。
实际修改范围符合要求，且测试结果如实记录。
```

以下是经过迭代优化后，最终成功实现该功能的提示词：

```C++
Lab4 功能模块二：进程创建及初始化功能实现提示词
 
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
 
 一、需要读取的文件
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
 
 二、需要实现的函数
 
本模块需要实现 kern/process/proc.c 中以下六个函数：
1. static struct proc_struct *alloc_proc(void);
2. void proc_init(void);
3. int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
4. int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
5. static void copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf);
6. static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
 
1. alloc_proc 函数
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
 
2. proc_init 函数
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
 
3. kernel_thread 函数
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
 
 4. do_fork 函数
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
 
 5. copy_thread 函数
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
 
 6. copy_mm 函数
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
 
三、函数接口声明
 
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
 
 
四、实现约束和可用接口 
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
 
五、修改过程中必须满足的要求和限制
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
 
六、完成后的检查要求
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
 
 七、最终回答格式
完成后，按照以下格式向我汇报：
 1. 读取的文件
列出实际阅读的文件及其作用。
 
 2. 实现的功能
分别说明以下六个函数的最终实现思路：
alloc_proc()
proc_init()
kernel_thread()
do_fork()
copy_thread()
copy_mm()
 
 3. 修改的代码
给出 kern/process/proc.c 中实际修改后的完整相关代码。
 
 4. 关键实现分析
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
 
 5. 编译检查结果
说明：
是否编译成功。
使用了什么编译命令。
是否出现警告或错误。
如果失败，列出具体错误及原因；如果因为模块三的未完整部分导致未成功，可以在不改变现有的代码的情况下创建测试副本，并在其中实现必要函数和接口，不要影响现有代码也不要把测试用的代码加进现有代码里，确保最后任务模块三的内容还是原样。
对本模块引入的问题进行了哪些修复。
 
 6. 修改范围确认
明确列出实际修改过的文件，并确认没有修改以下内容：
proc.h
trap.h
trapentry.S
entry.S
switch.S
等其他任何不属于本模块的文件。
 
 7. 总结
本次实现了哪些功能。
每个功能的主要作用。
编译是否通过。
运行测试是否通过。
 
 8. 实际修改的地方
最后单独列出所有实际修改的位置、对应函数和实现内容，方便我检查代码。
```

---

### 功能模块三：进程调度

**负责人：** 2510725\-杨欣媛

#### 模块功能描述

**需要实现/修改的函数：**

```C
void cpu_idle(void);                                      
void schedule(void);                                   
void proc_run(struct proc_struct *proc);                 
void switch_to(struct context *from, struct context *to); 
```

**功能说明：**

- **该模块在整个系统中的作用**：进程调度模块负责把"就绪进程"与"CPU 执行权"对应起来，是内核进程管理的核心。它向上为 `do_fork`、`wakeup_proc`、线程主动让出 CPU 等行为提供统一的执行出口，向下通过 `proc_run` 完成页表（`satp`）切换、通过 `switch_to` 完成寄存器现场切换，从而在内核线程之间实现可抢占/协作式的执行流切换。没有该模块，`idleproc` 和 `initproc` 永远无法真正运行。

- **需要处理的主要场景**：

    1. **系统启动后的首次调度**：`idleproc`（pid=0，`need_resched=1`）在 `cpu_idle` 中触发 `schedule()`，选中 `initproc`（pid=1，`PROC_RUNNABLE`），经 `proc_run` → `switch_to` 从 `forkret` 首次进入内核线程入口 `kernel_thread_entry`。

    2. **多就绪线程的轮转**：`schedule` 以 `current` 在 `proc_list` 中的下一个节点为起点扫描，选择第一个 `PROC_RUNNABLE` 的进程，实现 RR 轮转。

    3. **无就绪进程**：扫描不到可运行进程时回退到 `idleproc`，`cpu_idle` 执行 `wfi` 等待中断，避免调度器空转或崩溃。

    4. **切换后恢复现场**：被切走的线程再次被选中时，`switch_to` 恢复其 `ra/sp/s0-s11`，回到原 `proc_run` 调用点继续执行并恢复中断状态。

- **与其他模块的交互关系**：

    - 与 **进程创建模块**：`proc_init`/`alloc_proc` 构造 `idleproc`、`initproc`；`copy_thread` 预置 `context.ra = forkret`、`context.sp = tf`，本模块直接复用该现场，不额外处理首次运行。

    - 与 **trap 模块**：`forkret → forkrets → __trapret` 完成新线程第一次进入内核线程入口；时钟中断可通过置 `current->need_resched` 触发抢占。

    - 与 **内存管理模块**：`proc_run` 使用 `boot_pgdir_pa` 并按 Sv39 格式写入 `satp`，随后 `flush_tlb()`；禁止使用 `libs/riscv.h` 中 Sv32 遗留的 `lsatp()`。

    - 与 **同步模块**：通过 `local_intr_save/local_intr_restore` 保证"清标志—选进程—换页表—换现场"的原子性。

    - 与 **状态管理**：`wakeup_proc` 把睡眠进程置为 `PROC_RUNNABLE`，使调度器能够选中它。

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的SPEC：

```C++
本模块在已完成的 Lab4（RISC-V 64、Sv39 分页）中实现进程调度，包含 cpu_idle、schedule、proc_run、switch_to 四个函数：cpu_idle 作为 idleproc 的执行主体无限循环，current->need_resched 非零时调用 schedule()，否则用 wfi 空转；schedule 用 local_intr_save 进入临界区并清零 current->need_resched，按 RR 在 proc_list 中查找下一个 PROC_RUNNABLE（current 不是 idleproc 时从它的下一个节点开始扫描，否则从表头开始），找不到就令 next = idleproc，next != current 时调用 proc_run(next)，最后用 local_intr_restore 退出；proc_run 断言 proc 非空且状态为 PROC_RUNNABLE，在临界区内保存 prev = current、设置 current = proc，按 0x8000000000000000 | (proc->pgdir >> RISCV_PGSHIFT) 写 satp 并调用 flush_tlb()，再调用 switch_to(&prev->context, &proc->context)；switch_to 只按 struct context 的布局（ra、sp、s0–s11，偏移 0、8、16…104）保存 from、恢复 to，最后 ret 跳到 to->context.ra，不参与调度判断、不碰页表。切换全过程必须关中断，禁止使用 Sv32 遗留的 lsatp，新线程首次运行依靠 copy_thread 预设的 ra = forkret（forkret → forkrets → __trapret）与 trapframe，不做额外处理；验收标准为 make 交叉编译通过、QEMU 中完成 idleproc → initproc 的首次切换并正确打印 init 线程输出，initproc 返回后进入尚未实现的 do_exit 而产生 panic 属预期。
```

以下是经过迭代优化后，最终成功实现该功能的提示词：

```Markdown
**请在现有 Lab4 工程中实现**
**“功能模块三：进程调度”的 4 个函数，代码必须能直接用项目内的 Makefile 交叉编译通过。**

**【实验背景】**
**- 架构：RISC-V 64，Sv39 分页，satp 采用 SATP_MODE_SV39 编码。**
**- 前置：Lab2/Lab3 已完成；Lab4 模块一（page_insert/page_remove）与模块二**
**  （alloc_proc/proc_init/kernel_thread/do_fork/copy_thread/copy_mm）已完成。**
**- 现状：idleproc（pid=0）已创建并作为 current，need_resched=1；initproc（pid=1，**
**  PROC_RUNNABLE）已挂入 proc_list；idleproc 本身不在 proc_list 中。**
**- 首次运行链路：新线程 context.ra = forkret → forkrets → __trapret → kernel_thread_entry。**
**- 调度策略：本阶段采用最简单的 FIFO/RR，只选择 PROC_RUNNABLE。**

**【要实现的位置与函数】**
**1. void cpu_idle(void)                                     // kern/process/proc.c**
**2. void schedule(void)                                     // kern/schedule/sched.c**
**3. void proc_run(struct proc_struct *proc)                 // kern/process/proc.c**
**4. void switch_to(struct context *from, struct context *to) // kern/process/switch.S（汇编）**

**【必须依赖的符号与接口】**
**- 全局变量：current、idleproc、proc_list**
**- 状态宏：PROC_RUNNABLE、PROC_UNINIT、PROC_SLEEPING、PROC_ZOMBIE**
**- 字段：proc->need_resched、proc->state、proc->pid、proc->pgdir、proc->context**
**- 中断：local_intr_save(intr_flag)、local_intr_restore(intr_flag)**
**- 页表：boot_pgdir_pa、flush_tlb()；satp 的构造必须与 kern/mm/pmm.c 中 enable_paging()**
**  一致：0x8000000000000000 | (pgdir >> RISCV_PGSHIFT)；禁止使用 libs/riscv.h 中**
**  Sv32 遗留的 lsatp()。**
**- 链表：list_next()、le2proc()**
**- 汇编约定：a0=from、a1=to；只保存/恢复 ra、sp、s0-s11**
**- 首次运行：forkret、forkrets、__trapret**

**【功能与语义要求】**
**1. cpu_idle：**
**   - 作为 idleproc 的执行主体，无限循环；**
**   - 若 current->need_resched != 0，调用 schedule()；**
**   - 否则空转（可用 wfi 或忙等，逻辑等价即可）。**
**2. schedule：**
**   - 用 local_intr_save 进入临界区；**
**   - 将 current->need_resched 清零；**
**   - 在 proc_list 中查找下一个 PROC_RUNNABLE：current 不是 idleproc 时从 current 节点的**
**     下一个节点开始扫描（RR），current 是 idleproc 时从链表头开始扫描；**
**   - 找不到就绪进程时 next = idleproc；**
**   - 若 next != current，调用 proc_run(next)；**
**   - 用 local_intr_restore 退出临界区。**
**3. proc_run：**
**   - 断言 proc != NULL 且 proc->state == PROC_RUNNABLE；**
**   - 进入临界区；保存 prev = current，再设置 current = proc；**
**   - 按 Sv39 格式将 satp 写为 proc->pgdir，并调用 flush_tlb()；**
**   - 调用 switch_to(&prev->context, &proc->context)；**
**   - 退出临界区（注意 switch_to 正常不会返回原线程的普通路径）。**
**4. switch_to（汇编）：**
**   - 按 struct context 布局（ra, sp, s0-s11，偏移 0、8、16…104）保存 from；**
**   - 从 to 恢复同名寄存器；**
**   - ret 跳到 to->context.ra（即 forkret）；**
**   - 不修改调度策略、不碰页表。**

**【约束与易错点】**
**- 切换全过程必须关中断，防止 current / 页表 / 现场不一致；**
**- satp 必须使用 Sv39 构造，不能使用 lsatp；**
**- switch_to 只做上下文保存恢复，不做任何调度判断；**
**- 新线程第一次运行依赖 copy_thread 预设的 ra=forkret + trapframe 恢复，不要额外处理；**
**- 找不到就绪进程必须保底 idleproc，避免死循环/空指针；**
**- 所有页表更新后必须 flush_tlb。**

**【输出要求】**
**- 分别给出 4 个函数的完整可编译代码（C 与汇编），标明所在文件；**
**- 每个函数后附 3-5 行设计说明；**
**- 最后列出调试常见崩溃点（satp 写错、未关中断、switch_to 寄存器漏存、idleproc 未保底）**
**  及对应排查方法；**
**- 严格贴合 uCore step-by-step RISC-V 实验代码风格，不要编造不存在的接口。**

**【验收标准】**
**- make 交叉编译通过，无新增错误；**
**- QEMU 中能完成 idleproc → initproc 的首次切换并正确打印 init 线程输出；**
**- initproc 返回后进入 do_exit（当前实验未实现，panic 属预期）。**

```

#### 实现迭代过程

**最终结果：**

经过0次迭代，该模块最终：

- ✅ 编译通过

- ✅ 所有相关测试通过

- ✅ 功能符合预期

---

### Challenge：说明语句 `local_intr_save(intr_flag); ... local_intr_restore(intr_flag);` 是如何实现开关中断的。

**负责人：** 2510820\-侯思佳

这两个宏通过调用底层函数 `__intr_save()` 和 `__intr_restore()`，实现中断状态的保存、关闭和恢复。

1\. **关闭中断：** `local_intr_save(intr_flag)` 调用 `__intr_save()`，通过读取 `sstatus` 寄存器的 `SIE` 位判断当前中断状态。如果中断开启，则调用 `intr_disable()` 关闭中断，并返回 `1`；如果原本关闭，则返回 `0`。

2\. **恢复中断：** `local_intr_restore(intr_flag)` 调用 `__intr_restore()`，根据保存的状态判断是否需要调用 `intr_enable()`。原来开启则重新开启，原来关闭则保持关闭。

---

### Challenge：深入理解不同分页模式的工作原理\-1

**负责人：** 2514207\-姜雨涵

问题中所指的两段应该是：第一段，通过 `PDX1(la)` 定位根页表项，必要时创建中间页表。第二段，通过 `PDX0(la)` 定位中间页表项，必要时创建末级页表。两段都依次完成**检查有效位 \- 判断是否允许创建\- 分配页表页\- 设置引用计数\-清零\- 将新页表挂接到当前项**。区别在于第一段操作 `pdep1`，第二段操作 `pdep0`，对应的是Sv39 页表中的两个不同层级。

**两段代码相像，是因为多级页表在每一级都重复执行相同的操作——根据索引找到当前页表项，必要时创建下一级页表，再继续向下查找。** 本实验使用Sv39三级页表，因此在定位末级页表项之前，需要执行**两次这样**的操作。

Sv32、Sv39 和 Sv48 都采用多级页表，基本页大小均为4KB，页内偏移都是12位。它们主要在页表层数、索引位数和页表项大小上有所区别。如下表所示：

结合本实验`get_pte()` 的普通4KB页映射路径，两段代码的分工如下。

- **第一段处理根页表中的项。** 通过 `PDX1(la)` 找到根页表项 `pdep1`。如果它无效且允许创建，就分配一个物理页作为下一级页表，设置引用计数、清零页表，并将新页表的物理页号填入 `pdep1`。

- **第二段处理下一级页表中的项。** 从 `pdep1` 取得下一级页表地址，再通过 `PDX0(la)` 找到 `pdep0`。如果它无效且允许创建，同样分配、初始化并挂接一张末级页表。

- **最后定位目标页表项。** 从`pdep0`取得末级页表地址，通过 `PTX(la)` 返回目标项的指针，供 `page_insert()` 等函数后续修改。

两段代码处理的层级和索引不同，但**当前页表项都保存着下一级页表的物理页号**，创建下一级页表所需的步骤也相同，因此代码结构高度相似。这体现了**多级页表逐层重复的组织方式**。按照同样的展开写法，只不过差异在于Sv32定位末级项前需要一次中间页表处理，Sv39需要两次，Sv48需要三次。

---

### Challenge：深入理解不同分页模式的工作原理\-2

**负责人：** 2510725\-杨欣媛

**在本次实验的系统规模下，将页表项查找与页表页分配合并在 ****`get_pte()`**** 中是合理的，不存在拆分的必要。**

1. 接口已经通过 `create` 参数对两类操作作出了区分：`create = false` 时函数仅执行只读查找，`create = true` 时在路径缺失的情况下分配并初始化页表页。调用方依据语义选择参数，职责边界是清晰的，因此合并并不等同于语义混淆。

2. 查找与分配共享同一套三级页表遍历过程，包括索引计算、`PTE_V` 判定、`PDE_ADDR` 与 `KADDR` 转换以及权限位构造。若拆分为两个独立函数，这部分逻辑要么被重复实现，增加维护成本与不一致风险，要么通过额外的内部接口复用，而后者并未真正降低耦合。

3. 页表页的分配与页表项的发布之间存在依赖关系，必须保证一致性。现有实现先将新分配的中间层页表保存在局部变量中，待叶子层页表页分配成功后才写入上级页表项；若叶子层分配失败，则释放已分配的中间层页表并返回 `NULL`。该策略避免了"有效位为 1 但指向全零页表"的非法状态。若将两部分拆分，该不变量将转由调用方维护，调用方在失败路径上容易遗漏回滚操作，进而破坏页表结构的一致性。

4. 只读调用路径的额外开销仅为一次布尔判断，对性能无实质影响；将遍历逻辑集中于单一函数，也有利于保持引用计数、清零和权限位设置等操作的一致性。

---

## 五、测试与验证

**测试截图：**

![image\.png](images/image%201.png)

![image\.png](images/image%202.png)

![image\.png](images/image%203.png)

![image\.png](images/image%204.png)

---

## 六、实验总结与收获

### 对操作系统的理解

#### （一）本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异

1. **进程控制块与进程上下文**

- **实验知识点**：`struct proc_struct` 记录进程状态、PID、内核栈、页表等；`struct context` 保存 `ra、sp、s0-s11`；`struct trapframe` 保存中断现场。

- **OS 原理知识点**：PCB（进程控制块）与进程上下文。

- **含义**：PCB 是操作系统用于管理进程的数据结构；进程上下文是进程恢复执行所需的寄存器状态与地址空间信息。

- **关系**：`proc_struct` 是 PCB 的精简实现，`context` 与 `trapframe` 共同构成实验中的进程上下文。

- **差异**：理论 PCB 还包含文件描述符表、信号、优先级与记账信息，实验只保留必要字段；理论通常将上下文视为整体，实验按"线程切换"与"中断陷入"拆分为 `context` 和 `tf`。

2. **空闲进程**

- **实验知识点**：`idleproc`、`cpu_idle`。

- **OS 原理知识点**：Idle 任务 / 空闲进程。

- **含义**：系统中无就绪任务时运行的最低优先级执行体，用于占用 CPU 或等待中断。

- **关系**：`schedule` 找不到 `PROC_RUNNABLE` 进程时回退到 `idleproc`，由 `cpu_idle` 执行 `wfi` 等待中断。

- **差异**：理论 idle 通常作为最低优先级任务挂在就绪队列中；实验的 `idleproc` 不挂入 `proc_list`，由调度器显式保底。

3. **调度器、调度点与进程状态**

- **实验知识点**：`schedule`、`need_resched`、`wakeup_proc` 以及 `PROC_UNINIT/RUNNABLE/SLEEPING/ZOMBIE` 状态宏。

- **OS 原理知识点**：调度器、调度点、抢占与进程状态机。

- **含义**：调度器按策略选择下一个运行的进程；调度点是触发重新选择的时机；状态机规定进程的合法状态迁移。

- **关系**：`wakeup_proc` 将进程置为 `PROC_RUNNABLE` 使其进入候选集合，`need_resched` 标记需要重新调度，`schedule` 在安全点消费该标记并完成选择。

- **差异**：理论调度器具有优先级、时间片、多级反馈队列与抢占机制；实验采用 `proc_list` 单链表与简单 RR。当前时钟中断只计数、不置 `need_resched`，调度由显式调用触发，尚未实现时间片抢占。

4. **进程切换**

- **实验知识点**：`proc_run`、`switch_to`。

- **OS 原理知识点**：上下文切换

- **含义**：保存当前进程的 CPU 现场并恢复目标进程的现场，使其从上次中断处继续执行。

- **关系**：`proc_run` 更新 `current`、切换 `satp` 并刷新 TLB，再调用 `switch_to` 保存和恢复 `ra、sp、s0-s11`。

- **差异**：理论切换还需保存浮点/向量状态并分析切换开销；实验只保存 callee\-saved 寄存器。RISC\-V 用 `satp` 表示地址空间，x86 中对应 CR3。

5. **进程创建与首次运行**

- **实验知识点**：`kernel_thread`、`do_fork`、`copy_thread`、`forkret`、`forkrets`、`__trapret`。

- **OS 原理知识点**：fork/clone、进程创建与上下文初始化。

- **含义**：为新进程分配资源、构造 PCB 与初始执行现场，使其具备被调度执行的条件。

- **关系**：`do_fork` 分配 PCB 与内核栈并复制 trapframe；`copy_thread` 设置 `context.ra = forkret`、`context.sp = tf`；首次调度时经 `forkret → forkrets → __trapret → kernel_thread_entry` 进入执行体。

- **差异**：理论 fork 涉及地址空间复制或共享（COW）及文件表继承；实验只创建内核线程，`mm = NULL` 并共享 `boot_pgdir_pa`，首次运行通过构造 trapframe 后 `sret` 完成，不经过用户态系统调用路径。

6. **内核线程与地址空间**

- **实验知识点**：`mm`、`pgdir`、`satp`、`copy_mm`。

- **OS 原理知识点**：进程与线程的区别、地址空间管理。

- **含义**：线程是调度的基本单位，共享所属进程的地址空间；进程拥有独立的地址空间。

- **关系**：Lab4 只创建内核线程，`copy_mm` 返回 `mm = NULL`，所有线程共享内核页表 `boot_pgdir_pa`；切换时 `satp` 指向 `proc->pgdir`。

- **差异**：理论线程可共享地址空间但拥有独立用户栈；实验无用户态与独立用户页表，`pgdir` 暂统一为内核页表，`mm` 字段留待后续实验使用。

7. **临界区与中断屏蔽**

- **实验知识点**：`local_intr_save` / `local_intr_restore`。

- **OS 原理知识点**：临界区、原子性与互斥。

- **含义**：临界区是必须原子执行的共享数据访问区间；互斥保证同一时刻仅有一个执行流进入。

- **关系**：调度过程修改 `current`、`proc_list` 与 `satp`，必须整体处于临界区，实验通过关闭 S 态中断实现。

- **差异**：理论使用锁、信号量与原子指令，并考虑 SMP、死锁与优先级反转；实验为单核短临界区，关中断即可，不涉及睡眠锁。

8. **页表与地址转换**

- **实验知识点**：`get_pte`、`page_insert`、`page_remove`、Sv39 与 `sfence.vma`。

- **OS 原理知识点**：多级页表、虚拟地址转换、TLB 与页面映射。

- **含义**：页表保存虚拟页到物理页框的映射；TLB 缓存近期地址转换结果；地址转换由 MMU 依据页表完成。

- **关系**：`get_pte` 完成三级页表遍历与按需建表，`page_insert` / `page_remove` 建立或撤销映射并维护页引用计数，`satp` 改变或页表更新后必须刷新 TLB。

- **差异**：理论还涉及缺页异常、页面置换、大页、权限隔离与写时复制；实验只实现静态映射与基本权限位，无按需调页与置换机制。

#### （二）列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点

1\. **进程间通信（IPC）**：操作系统需要提供进程之间交换数据和同步信息的机制，例如管道、消息队列、共享内存和信号量。本实验中的内核线程虽然能够创建和调度，但没有实现完整的进程间通信机制。

2\. **用户进程与系统调用**：本实验主要实现的是运行在内核态的内核线程，没有实现完整的用户进程创建、用户态程序加载以及系统调用机制，因此还不能支持用户程序通过系统调用请求操作系统服务。

3\. **缺页异常与按需分页**：本实验采用预映射方式建立虚拟地址与物理地址之间的映射，没有实现按需分页。当程序访问尚未建立映射的虚拟地址时，系统还不能通过缺页异常动态分配物理页并建立映射。

4\. **页面置换与交换机制**：当物理内存不足时，操作系统通常需要选择暂时不使用的页面，将其换出到外存，并在需要时重新换入。本实验没有实现页面置换算法和页交换机制。

5\. **死锁及其处理**：多线程并发执行时，可能出现多个线程互相等待对方持有的资源而无法继续运行的情况。本实验没有涉及死锁产生的必要条件、预防、避免、检测和解除等内容。

6**\.进程同步与互斥机制：**多个线程可能同时访问共享资源，需要通过互斥锁、信号量、条件变量等通用机制保证数据一致性。本实验仅采用关中断的方式保护调度相关临界区，并未实现通用的线程同步与互斥原语。

7\. **多级反馈队列等复杂调度算法**：本实验使用的是简单的 FIFO 调度策略，没有考虑进程优先级、时间片、响应时间和任务类型等因素，也没有实现时间片轮转、多级反馈队列等更加复杂的调度算法。

8\. **多处理器调度与负载均衡**：本实验主要围绕单 CPU 执行流的切换展开，没有实现多个 CPU 核心之间的任务分配、处理器间同步以及负载均衡机制。

9\. **进程资源回收与完整生命周期管理**：本实验涉及进程创建和初始化，但没有完整实现进程退出后的资源回收、父子进程管理以及僵尸进程处理等机制。

### AI 协作开发的经验

1. 需求写得越具体，首次产出越可靠。实现前我们按"实验背景—实现位置—可依赖接口—函数语义—约束与易错点—验收标准"的结构给出了完整说明，其中包括 `idleproc` 不在 `proc_list`、`copy_thread` 已预置 `context.ra` 与 `context.sp`、`satp` 必须按 Sv39 构造而禁用 `lsatp` 等细节。四个函数首次实现后即通过交叉编译，未出现接口臆造或结构体偏移错误。相反，如果只给出"实现进程调度"这类笼统要求，模型很可能按通用 uCore 模板补全，与本仓库的实际代码不一致。

2. 先让 AI 阅读现有代码、再生成代码，是避免"接口幻觉"的有效做法。协作时要求 AI 先阅读 `proc.c`、`sched.c`、`switch.S`、`proc.h` 与 `pmm.c`，确认 `struct context` 的字段顺序、`satp` 的构造方式和现有宏定义后再动手。阅读过程中还确认了一些仅凭通用知识无法得知的前提，例如 `idleproc` 未挂入 `proc_list`、当前 `trap.c` 的时钟中断只计数而不置 `need_resched`。这些细节直接影响了 `schedule` 的扫描起点和保底逻辑。

3. 代码必须经过真实编译与运行验证，不能只做静态检查。我们在 WSL 中使用课程提供的 `riscv64-unknown-elf-` 工具链执行 `make`，并在 QEMU 中观察到 `idleproc → initproc` 的首次切换以及 init 线程的输出，确认 `forkret → forkrets → __trapret → kernel_thread_entry` 首次运行链路成立。仅靠阅读代码，`satp` 编码、TLB 刷新和中断状态等运行时问题难以确认。

---

