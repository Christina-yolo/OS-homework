# lab5 提示词


## 功能模块一：用户态系统调用功能

````text
Lab5 功能模块一：用户态系统调用功能实现
一、任务目标
基于当前 ucore RISC-V 操作系统实验项目，实现 Lab5 功能模块一：用户态系统调用功能。
本次任务的核心是实现以下 10 个函数：
void exception_handler(struct trapframe *tf);  // kern/trap/trap.c
void syscall(void);                             // kern/syscall/syscall.c
 
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
建立完整的用户态到内核态系统调用链路：
用户程序调用库函数 → 将系统调用号和参数放入寄存器 → 执行 ecall → 进入异常处理入口 → 保存上下文 → exception_handler 识别系统调用 → syscall 分发 → 对应 sys_* 函数执行 → 返回值写入 trapframe → 恢复上下文 → sret 返回用户态。
本次只实现功能模块一，不实现功能模块二、三、四，也不实现 COW 扩展练习。
特别注意：本次主要任务是实现上述 10 个函数，不要求重新实现 RESTORE_ALL、SAVE_ALL 等已有汇编机制。
二、检查项目并阅读源代码
修改代码之前，必须先检查项目目录、Git 修改状态，并阅读当前项目的实际源代码。不能直接套用其他版本 ucore 的实现。
1. 异常处理相关
确认：
exception_handler() 当前的实现。
trap() 如何调用异常处理函数。
SAVE_ALL 保存了哪些寄存器。
RESTORE_ALL 当前如何恢复寄存器。
__alltraps、__trapret、forkrets 的调用关系。
struct trapframe 的具体内存布局。
CAUSE_USER_ECALL 的实际定义。
SSTATUS_SPP、SSTATUS_SPIE、SSTATUS_SIE 等常量的定义。
sscratch 的使用方式。
2. 系统调用相关
确认：
系统调用编号的定义。
用户态如何通过寄存器传递系统调用号和参数。
用户态系统调用返回值保存在哪里。
内核系统调用分发表的定义。
当前系统调用函数的参数类型和返回值类型。
3. 进程管理及内存管理相关
重点确认以下函数是否已经实现，以及实际函数签名：
do_exit()、do_fork()、do_wait()、do_execve()、do_yield()、do_kill()、user_mem_check()、cputchar()。
不要自行猜测函数签名，也不要重复实现已有函数。
三、实现函数
1.exception_handler()
修改 kern/trap/trap.c 中的：
void exception_handler(struct trapframe *tf);
实现要求：
1.获取当前异常原因。
2.判断是否为 CAUSE_USER_ECALL。
3.如果是用户态系统调用，调用 syscall()。
4.系统调用返回地址前移 4 字节，避免返回用户态后重复执行同一条 ecall。
5.对其他异常类型保留原有处理逻辑。
6.不破坏 Lab3 已有的异常处理功能。
注意：RISC-V 的 ecall 执行后，sepc 通常仍指向 ecall 指令本身，因此需要正确调整返回地址。不要无条件修改其他异常的 epc。
2.实现 syscall()
修改 kern/syscall/syscall.c 中的：
void syscall(void);
按照用户态封装约定读取系统调用参数：
实现要求：
1.获取当前进程的 trapframe。
2.读取系统调用号。
3.读取 a1 到 a5 参数。
4.根据系统调用号进行分发。
5.调用对应的 sys_* 函数。
6.将系统调用返回值写入 trapframe 中用户可见的返回寄存器 a0。
7.对非法系统调用号进行安全处理。
8.检查系统调用表大小和编号边界，避免数组越界。
9.未实现的系统调用不能被误认为有效系统调用。
注意：进入内核后，必须从 current->tf 或实际传入的 trapframe 中读取用户态参数，不能假定当前 CPU 寄存器仍然保存着用户态原始参数。
 
在 kern/syscall/syscall.c 中实现或完善以下函数。
3. sys_exit
static int sys_exit(uint64_t arg[]);
从参数数组中获取退出码。
调用 do_exit()。
进程退出后不能继续执行正常返回逻辑。
注意 do_exit() 通常不会正常返回。
4. sys_fork
static int sys_fork(uint64_t arg[]);
调用 do_fork()。
传递正确的 clone_flags。
正确传递用户栈和当前 trapframe。
返回子进程 PID。
父进程得到子进程 PID，子进程返回 0 的语义由进程复制和上下文初始化共同保证。
5. sys_wait
static int sys_wait(uint64_t arg[]);
获取等待的 PID。
获取用户传入的退出码存储地址。
调用 do_wait()。
对用户指针进行合法性检查。
结合项目已有的 user_mem_check() 和安全拷贝机制处理用户地址。
确保等待结果能够正确返回用户态。
6. sys_exec
static int sys_exec(uint64_t arg[]);
检查用户传入的程序名称、长度及二进制数据指针。
检查用户地址是否合法。
结合项目现有的 do_execve() 接口实现程序替换。
不要直接将用户空间指针当作内核空间指针使用。
如果当前用户库没有提供对应 exec 封装，不要擅自修改用户接口，应先说明现有接口限制。
7. sys_yield
static int sys_yield(uint64_t arg[]);
调用 do_yield()，让当前进程主动让出 CPU。
8. sys_kill
static int sys_kill(uint64_t arg[]);
获取目标 PID，调用 do_kill()，返回执行结果。
9. sys_getpid
static int sys_getpid(uint64_t arg[]);
获取并返回当前进程 PID。
10. sys_putc
static int sys_putc(uint64_t arg[]);
获取需要输出的字符，调用 cputchar()，返回符合用户态封装约定的结果。
11. sys_pgdir
static int sys_pgdir(uint64_t arg[]);
结合项目中已有的页表查看接口，实现当前进程页表信息查看。
不允许用户态直接访问内核页表结构。如果项目没有提供对应底层接口，先分析实际代码，再实现最小必要功能，不要凭空创造接口。
七、系统调用编号及用户态接口检查
阅读 libs/unistd.h，确认系统调用编号：
#define SYS_exit       1
#define SYS_fork       2
#define SYS_wait       3
#define SYS_exec       4
#define SYS_clone      5
#define SYS_yield      10
#define SYS_sleep      11
#define SYS_kill       12
#define SYS_gettime    17
#define SYS_getpid     18
#define SYS_brk        19
#define SYS_mmap       20
#define SYS_munmap     21
#define SYS_shmem      22
#define SYS_putc       30
#define SYS_pgdir      31
阅读 user/libs/syscall.c，确认用户态通过寄存器传递系统调用号和参数，并通过 ecall 进入内核。
必须保证：
用户态与内核态系统调用编号一致。
参数传递位置一致。
返回值位置一致。
系统调用编号边界正确。
不随意更改用户态已经实现好的封装代码。
对于 SYS_clone、SYS_sleep、SYS_gettime、SYS_brk、SYS_mmap、SYS_munmap、SYS_shmem 等本模块未要求实现的调用，不要擅自编造功能实现，应根据当前项目原有分发表和实验要求处理。
八、修改范围严格限制
原则上只允许修改以下文件：
kern/trap/trap.c
kern/syscall/syscall.c
kern/syscall/syscall.h（确实需要时）
如果检查后发现必须修改其他文件，应先说明原因，等待确认。
kern/trap/trapentry.S 原则上只读检查，不主动修改。
kern/trap/trap.h 原则上只读检查，不主动修改。
libs/unistd.h 只读检查，不主动修改。
user/libs/syscall.c 只读检查，不主动修改。
不修改 Lab2 已经完成的内存初始化代码。
不修改 Lab3 中与本任务无关的异常处理代码。
不修改 Lab4 中已经完成的进程管理代码。
不擅自修改用户态系统调用封装。
不修改 Makefile 和构建系统来绕过错误。
不删除原有代码或注释。
不进行大范围重构。
九、编译与运行测试
1. 编译检查
先查看项目 Makefile，确认正确的编译命令。
使用项目原有编译方式进行完整编译，例如：
make clean
make
具体命令以项目实际 Makefile 为准。
重点检查：
C 代码是否存在编译错误。
是否存在函数声明和定义不一致。
是否存在未定义符号。
系统调用表是否存在越界问题。
是否存在汇编接口兼容性问题。
如果编译失败，提供实际错误信息，并说明文件、行号和具体原因。修复后重新编译。
2. 运行测试
如果编译成功，使用项目现有 QEMU 运行方式启动系统。
重点检查：
内核能否正常启动。
是否能够从 S 态进入 U 态。
用户程序能否正常输出。
getpid() 是否正常。
yield() 是否正常。
fork() 是否正常。
wait() 是否正常。
exit() 是否正常。
系统调用完成后能否正确返回用户态。
某些测试如果依赖 Lab5 其他模块，应区分依赖问题与本模块自身问题。不要随便修改，可以直接说明是因为缺少模块而无法运行，这种情况可以创建测试副本，并在测试副本中补全所必需的功能和模块以确保这个模块正确且能完成测试副本的运行，注意不允许虚构结果。
十、最终交付内容
完成后按照以下格式输出实验结果。
1. 实现的功能
分别说明以下函数的实现思路、调用关系和关键处理过程：
exception_handler()
syscall()
sys_exit()
sys_fork()
sys_wait()
sys_exec()
sys_yield()
sys_kill()
sys_getpid()
sys_putc()
sys_pgdir()
2. 修改的代码
你必须实际修改代码文件而不只是在聊天框里输出。
按照文件分别给出实际修改后的完整相关代码。
要求：
不要只提供伪代码。
不要只提供修改片段。
代码必须来自实际项目。
保留原有代码风格。
不得省略必要的函数声明、宏定义和相关上下文。。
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
是否成功进入用户态。
哪些系统调用通过测试。
哪些系统调用未通过。
未通过的原因。
是否存在其他模块依赖问题。
5. 最终总结
用简单易懂的话回答：
修改了哪些代码？
每部分代码有什么作用？
系统调用链路是否打通？
编译是否通过？
运行测试是否通过？
最后按照文件路径列出具体修改的函数和代码位置，方便对照实验代码检查。

````

## 功能模块二：创建加载第一个用户进程功能

````text
[PROMPT]

任务：在当前项目已经完成lab5模块一的基础上，主要修改该项目文件夹下的proc.c，完成模块二“创建加载第一个用户进程功能”，实现从内核线程创建、用户程序加载、进入用户态到父进程等待回收的流程。

操作要求：必须修改项目中的实际文件，保留现有代码和模块一的功能，在对应位置补全。先检查现有接口和实现，不要直接覆盖整个文件。

输出要求：根据下面的上下文rely、接口清单guarantee和行为规格specification完成代码，以项目实际定义为准。完成后简要说明修改内容和验证结果；其他模块缺失造成的依赖问题需要明确说明，不要用空实现掩盖。

[RELY]

1.主要数据结构和字段：
- proc_struct：state、parent、mm、pgdir、kstack、context、tf、exit_code、wait_state、cptr、yptr、optr。
- trapframe：gpr.sp、status、epc。
- mm_struct、vma_struct：管理地址空间和虚拟内存区域。
- elfhdr、proghdr：描述 ELF 文件及其程序段。

2.相关全局变量和常量：
- current、idleproc、initproc、proc_list。
- PROC_UNINIT、PROC_RUNNABLE、PROC_SLEEPING、PROC_ZOMBIE。
- WT_CHILD、PF_EXITING。
- KSTACKSIZE、USTACKTOP、USTACKSIZE。
- SSTATUS_SPP、SSTATUS_SPIE、PTE_U、PTE_R、PTE_W、PTE_X。

3.可以利用项目已有的接口和宏：
- 内存管理：mm_create、mm_map、exit_mmap、mm_destroy、setup_pgdir、put_pgdir、pgdir_alloc_page。
- 进程管理：set_proc_name、wakeup_proc、schedule、unhash_proc、remove_links、put_kstack。
- 用户程序选择：KERNEL_EXECVE、KERNEL_EXECVE2。
- 上下文恢复：forkrets、__trapret。
- 页表切换：lsatp。
- 临界区保护：local_intr_save、local_intr_restore。

4.依赖说明：
- kernel_thread依赖do_fork等进程创建基础功能。
- do_wait的睡眠唤醒需要与do_exit配合。
- 模块一的sys_wait已使用内核临时变量接收退出码，再复制给用户，因此do_wait要兼容这一调用方式。
- 以上接口的实现状态以项目代码为准，缺失时区分实验四基础功能和模块三、四的后续任务。

[GUARANTEE]

必须实现或修改以下接口，保持签名不变：
```c
static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
static int init_main(void *arg);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);
int do_wait(int pid, int *code_store);
```
允许添加必要的static辅助函数，但不改变公开接口。

检查proc_init、proc_run、copy_thread、cpu_idle等启动基础功能，缺失时补齐必要部分。检查trapentry.S的RESTORE_ALL，按实验书要求支持用户态和内核态返回。模块三的用户进程复制、模块四的退出等功能按原接口衔接，不扩展实现 COW 等无关功能。

[SPECIFICATION]

1. alloc_proc
Pre-Condition：内核内存分配器已经初始化。
Post-Condition：成功时返回初始化完成的PCB；失败时返回 NULL。
Requirements：保留已有初始化，补齐 exit_code、wait_state 和父子、兄弟指针，避免未初始化字段参与后续操作。

2. kernel_thread
Pre-Condition：线程入口有效，进程创建基础功能可用。
Post-Condition：成功创建能执行 fn(arg) 的内核线程并返回 PID；失败返回错误码。
Requirements：正确设置入口、参数和内核态执行现场，沿用已有进程创建流程。

3. init_main
Pre-Condition：当前正在 initproc 的内核线程中执行。
Post-Condition：创建 user_main 所在线程，等待并回收退出的子进程，完成启动收尾检查。
Case 1：创建成功，持续等待子进程，直到没有子进程需要回收。
Case 2：创建失败，明确报告错误。
Requirements：不能通过普通返回路径让 initproc 退出。

4. user_main
Pre-Condition：当前是准备转换为用户进程的内核线程。
Post-Condition：选中镜像中的用户程序并启动，成功后执行流进入用户态。
Requirements：使用已有宏，兼容 Makefile 的测试程序选择方式；启动失败应报告错误。

5. kernel_execve
Pre-Condition：当前处于内核线程上下文，用户程序二进制有效。
Post-Condition：成功时通过异常返回路径进入用户态，不再返回原内核线程；失败时返回错误码。
Requirements：不能只调用 do_execve 后直接返回。需要利用内核栈上的 trapframe 和已有恢复路径，最终执行 sret。

6. do_execve
Pre-Condition：当前进程有效，能够取得程序名和 ELF 数据。
Post-Condition：成功时用新程序替换当前进程映像，更新地址空间、名称和执行现场。
Case 1：参数和程序有效，处理旧地址空间后加载新程序。
Case 2：参数无效或加载失败，返回错误或按当前进程状态进入失败退出流程，释放已申请的资源。
Requirements：处理共享 mm 的引用计数；切离旧页表后再释放它。需要保留的参数应提前处理，不能释放旧地址空间后继续读取其中的数据，也不能返回已经被释放的旧程序。

7. load_icode
Pre-Condition：二进制数据及其大小可读取，当前进程已准备好装载新映像。
Post-Condition：建立新地址空间，装入程序段并清零 BSS，创建用户栈，设置用户程序入口、栈指针和用户态返回状态。
Case 1：ELF 合法且内存充足，完成加载，页面权限与程序段一致。
Case 2：ELF 无效、段范围越界或内存不足，返回错误并清理本次分配的资源。
Requirements：检查基本 ELF 格式、文件范围、地址计算溢出及 filesz <= memsz；正确设置用户页权限和 sstatus。

8. do_wait
Pre-Condition：当前进程有效；pid 为 0 表示等待任意子进程，正数表示等待指定子进程；code_store 可以为 NULL。
Post-Condition：成功时回收一个符合条件的僵尸子进程，并按需保存退出码；没有符合条件的子进程时返回错误。
Case 1：目标已经退出，回收内核栈、PCB 和相关链表关系，更新进程数量。
Case 2：目标尚未退出，设置等待状态并调度，唤醒后重新检查。
Case 3：没有符合条件的子进程，返回相应错误。
Requirements：进程关系和状态修改需要必要的中断保护，避免漏掉唤醒或重复回收；正确区分内核退出码接收地址与用户指针。

共同要求：
- 检查用户态返回时 sscratch、内核栈和寄存器恢复是否正确。
- 检查现有 ecall 的 epc 推进时机，避免 exec 成功后把新入口额外加 4。
- 有环境就编译并验证 hello 等简单程序的用户态启动和系统调用输出；完整等待回收测试依赖退出功能。未能执行的验证要如实说明。
````

## 功能模块三：复制用户进程功能

````text
# Spec: uCore Lab5 用户进程复制 (fork / copy_mm / dup_mmap / copy_range)

## 1. 背景与角色
- **角色**：熟悉 RISC-V 页表与 ucore 的工程师。
- **当前状态**：ucore lab5 (RISC-V64, OpenSBI)，lab1–lab4 及功能模块一/二已完成。
- **核心目标**：实现“复制用户进程”功能。
- **实现位置**：仅限指定的四个函数占位处。

## 2. 硬性约束
1. **最小改动**：不修改任何已有函数/头文件/结构体，只补全指定函数。
2. **依赖边界**：依赖 lab4 已实现的 `alloc_proc`、`setup_kstack`、`copy_thread`、`get_pid`、`set_links`、`hash_proc`、`wakeup_proc`。若工程缺失，需单独补齐，不得塞入本模块重写范围。
3. **规范限制**：不新增全局变量、不改函数签名、不引入新依赖。

## 3. 接口与实现逻辑

### 3.1 `int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)`
**位置**：`kern/process/proc.c`
- **流程**：`alloc_proc` → 设 `parent=current` → `setup_kstack` → `copy_mm` → `copy_thread` →（关中断）`pid=get_pid` / `hash_proc` / `set_links` → `wakeup_proc` → 返回子 `pid`。
- **异常处理**：失败时按阶段回滚（`put_kstack` / `kfree`）。

### 3.2 `static int copy_mm(uint32_t clone_flags, struct proc_struct *proc)`
**位置**：`kern/process/proc.c`
- **共享内存 (`CLONE_VM`)**：`proc->mm = current->mm`，`proc->pgdir = current->pgdir`，调用 `mm_count_inc`。
- **独立内存**：`mm_create` + `setup_pgdir`；`lock_mm` 后调用 `dup_mmap`，最后 `unlock`。
- **异常回滚**：失败时依次 `exit_mmap` / `put_pgdir` / `mm_destroy`。

### 3.3 `int dup_mmap(struct mm_struct *to, struct mm_struct *from)`
**位置**：`kern/mm/vmm.c`
- **流程**：遍历 `from->mmap_list`，为每个 vma 在 `to` 中建立同区间、同权限的 vma。
- **区间拷贝**：对每个区间调用 `copy_range(to->pgdir, from->pgdir, vm_start, vm_end, share)`。
- **约束**：保持插入顺序，失败返回负错误码。

### 3.4 `int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)`
**位置**：`kern/mm/pmm.c`
- **遍历与跳过**：按 `PGSIZE` 遍历；`get_pte(from, va, 0)` 为 `NULL` 时跳过。
- **有效页处理**：
  - `share=false`：`alloc_page` + `memcpy` + `page_insert`，权限继承源 PTE 的 `PTE_U/R/W/X`。
  - `share=true`：直接 `page_insert` 共享页（引用计数由 `page_insert` 增加）。
- **异常清理**：失败时释放本次已分配页。

## 4. 验收标准
1. **编译与 Diff**：编译通过；除本模块函数外 diff 为空。
2. **基础 Fork**：普通 fork 父得子 `pid`，子返回 0；父子写互不影响。
3. **内核线程**：`CLONE_VM` 场景正常运行。
4. **全量测试**：`hello` / `exit` / `forktest` 均能跑通。
````

## 功能模块四：其余系统调用功能

````text
# Spec: uCore Lab5 进程生命周期收尾 (exit / yield / kill)

## 1. 背景与角色
- **角色**：熟悉 RISC-V ucore 的工程师。
- **当前状态**：ucore lab5，功能模块一/二/三已完成。
- **核心目标**：实现进程生命周期的收尾功能（`exit` / `yield` / `kill`）。
- **实现位置**：仅限 `kern/process/proc.c` 指定的三个函数占位处。

## 2. 硬性约束
1. **最小改动**：不修改任何已有函数/头文件；严格禁止改动 `do_wait`、`schedule`、`trap.c`。
2. **规范限制**：不改签名、不加全局变量、不引入新依赖。
3. **并发安全**：进程状态、进程树、等待状态的修改**必须**在关中断临界区内。

## 3. 接口与实现逻辑

### 3.1 `int do_exit(int error_code)`
- **特权检查**：`idleproc` / `initproc` 不允许退出（触发 `panic`）。
- **内存管理**：若 `mm` 非空，切回内核页表，`mm_count_dec`；计数为 0 时才依次执行 `exit_mmap` / `put_pgdir` / `mm_destroy`。
- **状态记录**：置 `PROC_ZOMBIE`，记录 `exit_code`。
- **临界区操作**：
  - 若父进程 `wait_state == WT_CHILD`，调用 `wakeup_proc(父)`。
  - 将子进程过继给 `initproc`，并维护 `cptr/optr/yptr` 链表。
- **调度**：调用 `schedule()`；**`do_exit` 不返回**（内核栈和 proc 结构由父进程在 `do_wait` 中回收）。

### 3.2 `int do_yield(void)`
- **逻辑**：在临界区内置 `current->need_resched = 1`，退出临界区后返回 `0`。

### 3.3 `int do_kill(int pid)`
- **查找与校验**：`find_proc(pid)`；不存在返回 `-E_BAD_PROC`；`idleproc` / `initproc` 不允许被 kill。
- **标记与唤醒**（临界区内）：
  - 置 `proc->flags |= PF_EXITING`。
  - 若目标处于 `PROC_SLEEPING` 且 `wait_state & WT_INTERRUPTED`，调用 `wakeup_proc`。
- **返回**：返回 `0`。

## 4. 注意事项
- `do_kill` 仅设置退出意图。目标能否及时退出依赖于调度（时钟中断设置 `need_resched`）以及 trap 返回用户态时对 `PF_EXITING` 的处理。
- 退出、等待、僵尸回收的逻辑必须与既有 `do_wait` 的口径保持一致。

## 5. 验收标准
1. **exit 用例**：`waitpid` 能拿到退出码；系统中无僵尸残留。
2. **yield 用例**：父子进程能通过 `yield` 交替执行。
3. **spin 用例**：父进程能 `kill` 自旋子进程，并 `wait` 成功。
4. **工程规范**：除本模块外不改动其它文件；编译通过。
````
