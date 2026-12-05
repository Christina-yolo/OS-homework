# ucore lab5 Copy-on-Write 与 Dirty COW 模拟设计报告

## 1. 实现概览

| 文件 | 改动 | 作用 |
| --- | --- | --- |
| `kern/mm/mmu.h` | 新增 `PTE_COW 0x100` | 用 Sv39 RSW bit 8 标记 COW 页，硬件忽略该位 |
| `kern/mm/pmm.c` | `copy_range(..., share=1)` | fork 时父子共享物理页；可写页在父子两侧都清 `PTE_W`、置 `PTE_COW`，并 `page_insert` 递增引用计数 |
| `kern/mm/vmm.c` | `dup_mmap()` 传 `share=1`；新增 `do_pgfault()` | 普通 fork 走 COW；写缺页时按引用计数决定“原地升级”还是“分配+复制” |
| `kern/mm/vmm.h` | 新增 `do_pgfault` 原型 | 供 trap 层调用 |
| `kern/trap/trap.c` | 新增 `CAUSE_STORE/LOAD/FETCH_PAGE_FAULT` 分支 | 用户态与“内核写用户地址”（如 `copy_to_user` 回写 wait 退出码）的 COW 缺页都进入 `do_pgfault` |
| `user/cowtest.c` | 新增 | 基本 / 多子进程 / 多级 fork / refcount==1 测试 |
| `user/cowbug.c` | 新增 | Dirty COW 写穿复现 |
| `user/cowtext.c` | 新增 | 只读代码页写保护测试 |

默认构建为**正确 COW**；`do_pgfault()` 中漏洞分支由 `COW_BUG` 宏隔离。

### 1.1 正确的 COW 写缺页流程

```
store/AMO page fault (cause=15, stval=addr)
  ├─ addr 在 current->mm 的用户空间、vma 可写、非栈 guard
  ├─ get_pte 查 PTE：必须 V|U|COW，否则不是 COW 故障
  ├─ page_ref(page) == 1
  │     └─ 原地升级：PTE |= W, PTE &= ~COW, tlb_invalidate
  └─ page_ref(page) > 1
        ├─ alloc_page + memcpy(PGSIZE)
        ├─ 复核 PTE 仍等于本次 fault 的 cow_pte（FOLL_COW + pte_dirty 类比）
        ├─ page_insert(newpage, perm=U|R|X|W)  // 新页 ref=1，旧页 ref--
        └─ tlb_invalidate，sret 重试出错的 store
```

`page_insert()` 已负责引用计数：挂新页时 `page_ref_inc(newpage)`，替换旧映射时 `page_ref_dec(old)`，只有归零才 `free_page(old)`。因此共享页不会被单个进程提前释放。

---

## 2. COW 页状态机（有限状态自动机）

### 2.1 状态定义

| 状态 | PTE 形态 | 引用计数 | 含义 |
| --- | --- | --- | --- |
| `Private-RW` | `V U R W`，无 COW | 1 | 进程独占、可写 |
| `Shared-COW` | `V U R [X] COW`，无 W | ≥2 | 多个进程共享同一物理页，写时需复制 |
| `COW-Break-In-Progress` | 仍是 `Shared-COW`（提交前不改 PTE） | ≥2 | fault 已通过校验，正在 alloc+copy |
| `Private-After-COW` | `V U R W`，无 COW | 1（本进程的新页） | COW 完成后的私有页 |
| `Shared-RO` | `V U R [X]`，无 W、无 COW | ≥1 | 只读代码页，fork 时只读共享，不允许写 |
| `Freed` | 无有效映射 | 0 | 物理页归还 PMM |

### 2.2 状态转换表

| 当前状态 | 事件 | 条件 | 下一状态 | 动作 |
| --- | --- | --- | --- | --- |
| （无） | `load_icode` 建立可写段 | — | `Private-RW` | 分配页、映射 `V U R W` |
| （无） | `load_icode` 建立代码段 | — | `Shared-RO` | 映射 `V U R X` |
| `Private-RW` | `fork` | — | `Shared-COW` | 父 PTE 清 W 置 COW；子 PTE 清 W 置 COW；`ref++` |
| `Shared-COW` | `fork` | — | `Shared-COW` | 同上，`ref++`，所有共享者保持只读 COW |
| `Shared-RO` | `fork` | — | `Shared-RO` | 只读共享，`ref++`，不置 COW |
| `Shared-COW` | 读 / 取指 | — | `Shared-COW` | PTE 保留 R/X，无 fault |
| `Shared-COW` | 写 fault | `ref == 1` | `Private-RW` | 原地 `PTE \|= W`、`PTE &= ~COW`，刷 TLB |
| `Shared-COW` | 写 fault | `ref > 1` | `COW-Break-In-Progress` | 记录 `cow_pte`，`alloc_page` + `memcpy` |
| `COW-Break-In-Progress` | 复核通过 | PTE 仍为同一 `cow_pte` 且带 COW | `Private-After-COW` | `page_insert` 新页，旧页 `ref--`，刷 TLB |
| `COW-Break-In-Progress` | 复核失败 | 映射被替换 / COW 标记消失 | `Shared-COW` | 释放新页，返回错误，不写错误页 |
| 任一映射 | `unmap` / `exit` / `exec` | `ref-- > 0` | 原状态（其他共享者） | `page_remove` 只减引用，不释放 |
| 任一映射 | `unmap` / `exit` / `exec` | `ref-- == 0` | `Freed` | `free_page` |
| `Shared-RO` | 写 fault | vma 不可写 / 无 COW | 不变 | 非法写：打印诊断，用户进程 `do_exit(-E_FAULT)` |

### 2.3 漏洞版本的状态机差异

`COW_BUG` 分支把 `Shared-COW (ref>1)` 的写 fault 直接转到“写者可写”：

```
Shared-COW (ref>1) --写 fault(COW_BUG)--> Shared-COW-Bugged
   动作：*ptep |= W; *ptep &= ~COW;    // 仍指向同一物理页
```

此时写者不再拥有私有副本，写入直接落到共享物理页。其他进程的 PTE 仍是 `Shared-COW`，但它们读到的数据已经被写者修改；它们之后写该页时虽然会复制，复制的是**已被破坏的内容**。这就是 ucore 版的“写穿只读共享页”。

正确版本没有这条转移：`Shared-COW (ref>1)` 必须先经过 `COW-Break-In-Progress` 并提交新页，写者才获得 `W`。

---

## 3. Dirty COW（CVE-2016-5195）对应关系

| Linux Dirty COW 概念 | ucore COW 中的对应物 |
| --- | --- |
| `MAP_PRIVATE` 文件映射（私有只读） | fork 产生的可写 vma；fork 后父子 PTE 均为只读 + COW |
| page cache / 后备文件页 | 父子共享的匿名物理页 `struct Page` |
| `get_user_pages(FOLL_WRITE)` 要求页可写 | 用户 store/AMO page fault，`do_pgfault` 校验 vma 可写、PTE 带 COW |
| 写 fault 在重试时被降级为读 fault（`do_read_fault`） | `COW_BUG` 分支忽略 `ref>1 必须复制`，把共享页当作已私有页直接加 `PTE_W` |
| `FOLL_COW` 标记“这次确实是 COW 写” | `cow_pte` 快照；写 fault 与读 fault 在入口处严格区分 |
| `pte_dirty` 校验 `FOLL_COW` 是否仍有效 | alloc+copy 完成后重新 `get_pte`，要求 `*recheck == cow_pte && (*recheck & PTE_COW)`，否则丢弃新页 |
| 写入 page cache，绕过只读映射 | 写者 `PTE_W=1` 后直接写共享物理页，另一进程立即可见 |
| `madvise(MADV_DONTNEED)` 与 fault 重试的竞态 | 本工程单 hart、无并发 fault，`COW_BREAK_IN_PROGRESS` 的复核是防御性建模；真实竞态在这里被简化为一次确定的错误分支 |

### 3.1 模拟与真实漏洞的差异

- ucore 没有文件系统、page cache、反向映射和 `get_user_pages`；“后备对象”用共享匿名物理页类比。写入共享页等价于写穿 page cache。
- 真实 Dirty COW 是 TOCTOU 竞态：写 fault 与 `madvise`/unmap 并发，导致 `faultin_page` 重试时丢失 `FOLL_WRITE` 语义。本工程是单核、fault 处理期间不会再发生缺页，因此用 `COW_BUG` 宏**确定性地**模拟“ref>1 却不复制”这一语义错误；`cow_pte` 复核用来展示修复中 `FOLL_COW + pte_dirty` 的校验位置。
- 真实漏洞可以修改只读文件/SH 二进制并持久化；ucore 的写穿只影响父子共享的匿名页，进程全部退出后页即回收。
- 真实修复（Linux 4.8+）除 `FOLL_COW` 外还依赖 `pte_dirty` 和页锁；ucore 用 PTE 快照 + 单核临界区达到同样的“不得把写 fault 误当读 fault”效果。

---

## 4. 关键边界处理

- **只读代码页**：fork 时 `copy_range` 只在 `PTE_W | PTE_COW` 时降级为 COW；纯只读页按 `Shared-RO` 共享。写代码页的 PTE 无 COW，`do_pgfault` 返回 `-E_INVAL`，进程被 `-E_FAULT` 终止。
- **栈 guard 页**：vma 是 `VM_STACK`，但 `[vm_start, vm_start+PGSIZE)` 没有有效 PTE；`do_pgfault` 先检查 guard 区间，任何写都失败。
- **未映射页**：`get_pte(...,0)` 为 NULL 或无 `PTE_V`，不是 COW，返回错误。
- **refcount==1**：原地恢复可写，不分配新页（`cowtest` 的第 4 阶段在所有子进程退出后执行）。
- **内核态写用户 COW 页**：`sys_wait` 的 `copy_to_user` 回写退出码时，S 态会 store 到用户 COW 页；`trap.c` 对 `stval ∈ [USERBASE, USERTOP)` 的 store fault 同样调用 `do_pgfault`，否则会陷入内核态缺页死循环。
- **TLB**：`page_insert` 内部 `tlb_invalidate`；原地升级和父 PTE 降级都显式 `tlb_invalidate(pgdir, va)`。
- **回收**：`exit_mmap → unmap_range → page_remove_pte` 只递减引用计数，归零才 `free_page`；多级 fork、exec 替换地址空间都遵循同一规则。

---

## 5. 构建、复现与预期输出

```bash
export PATH="/mnt/d/OS/RISC-V/riscv64-unknown-elf-toolchain-10.2.0-2020.12.8-x86_64-linux-ubuntu14/bin:$PATH"
cd /mnt/d/OS/lab5

QEMU="qemu-system-riscv64 -machine virt -nographic -bios default \
      -device loader,file=bin/ucore.img,addr=0x80200000"
```

### 5.1 正确 COW（默认）

```bash
make clean && make build-cowtest && $QEMU
```
预期：
```
cowtest: begin, global=11111111
cowtest: child wrote, child sees 22222222
cowtest: parent after child write sees 11111111
cowtest: basic pass
cowtest: multi-child pass
cowtest: multi-level pass
cowtest: refcount1 pass
cowtest pass.
all user-mode processes have quit.
init check memory pass.
```

```bash
make build-cowtext && $QEMU
```
预期：
```
cowtext: begin
page fault: pid 3, addr 0x0000000000800000, cause 15
cowtext: child wait ret=0 code=-6
cowtext pass (text write denied).
```

### 5.2 Dirty COW 复现

正确版本：
```bash
make build-cowbug && $QEMU
```
```
cowbug: RESULT=FIXED (no write-through)
```

漏洞版本（必须 clean 以确保 `vmm.c` 带宏重编）：
```bash
make clean && make DEFS+=-DCOW_BUG build-cowbug && $QEMU
```
```
cowbug: parent reads victim=deadbeef (child code=0)
cowbug: RESULT=BUG (write-through visible, victim=deadbeef)
```

关闭漏洞：重新 `make clean && make ...`（不带 `-DCOW_BUG`），即回到 `RESULT=FIXED`。

### 5.3 回归

```bash
make grade
# Total Score: 130/130
```

---

## 6. 未改动的部分

- 未修改 `kern/schedule/sched.c`、`kern/process/proc.c` 的进程生命周期、`do_fork`/`copy_mm`/`do_wait`/`do_exit` 等既有逻辑。
- 未修改 `kern/mm/kmalloc.c`、`default_pmm.c`、`kern/mm/pmm.c` 中除 `copy_range` 以外的函数。
- 未修改 `Makefile`、`tools/grade.sh`、`tools/inject.py`、既有头文件的其它内容。
- COW 只作用于普通 fork 路径（`dup_mmap → copy_range(share=1)`）；`CLONE_VM` 线程路径保持原样。
