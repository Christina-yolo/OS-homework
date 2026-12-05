#include <default_pmm.h>
#include <defs.h>
#include <error.h>
#include <kmalloc.h>
#include <memlayout.h>
#include <mmu.h>
#include <pmm.h>
#include <sbi.h>
#include <dtb.h>
#include <stdio.h>
#include <string.h>
#include <sync.h>
#include <vmm.h>
#include <riscv.h>

// virtual address of physical page array
struct Page *pages;
// amount of physical memory (in pages)
size_t npage = 0;
// The kernel image is mapped at VA=KERNBASE and PA=info.base
uint_t va_pa_offset;
// memory starts at 0x80000000 in RISC-V
const size_t nbase = DRAM_BASE / PGSIZE;

// virtual address of boot-time page directory
pde_t *boot_pgdir_va = NULL;
// physical address of boot-time page directory
uintptr_t boot_pgdir_pa;

// physical memory management
const struct pmm_manager *pmm_manager;

static void check_alloc_page(void);
static void check_pgdir(void);
static void check_boot_pgdir(void);

// init_pmm_manager - initialize a pmm_manager instance
static void init_pmm_manager(void)
{
    pmm_manager = &default_pmm_manager;
    cprintf("memory management: %s\n", pmm_manager->name);
    pmm_manager->init();
}

// init_memmap - call pmm->init_memmap to build Page struct for free memory
static void init_memmap(struct Page *base, size_t n)
{
    pmm_manager->init_memmap(base, n);
}

// alloc_pages - call pmm->alloc_pages to allocate a continuous n*PAGESIZE
// memory
struct Page *alloc_pages(size_t n)
{
    struct Page *page = NULL;
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        page = pmm_manager->alloc_pages(n);
    }
    local_intr_restore(intr_flag);
    return page;
}

// free_pages - call pmm->free_pages to free a continuous n*PAGESIZE memory
void free_pages(struct Page *base, size_t n)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        pmm_manager->free_pages(base, n);
    }
    local_intr_restore(intr_flag);
}

// nr_free_pages - call pmm->nr_free_pages to get the size (nr*PAGESIZE)
// of current free memory
size_t nr_free_pages(void)
{
    size_t ret;
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        ret = pmm_manager->nr_free_pages();
    }
    local_intr_restore(intr_flag);
    return ret;
}

//lab2 2514207

// init_free_pages - 把物理地址区间 [start_pa, end_pa) 登记为“空闲内存”，
// 交给当前的 pmm_manager 管理。区间会被裁剪到页描述符数组覆盖的范围内，
// 并按页大小向里取整（起点向上取整、终点向下取整），保证不会登记半个页。
static void init_free_pages(uintptr_t start_pa, uintptr_t end_pa) {
    uintptr_t managed_start = (uintptr_t)nbase << PGSHIFT; // 页描述符数组覆盖的首个物理地址
    uintptr_t managed_end = (uintptr_t)npage << PGSHIFT;   // 页描述符数组覆盖的末尾物理地址（不含）

    if (start_pa < managed_start) {                        // 起点低于可管理范围时向上裁剪
        start_pa = managed_start;
    }
    if (end_pa > managed_end) {                            // 终点超过可管理范围时向下裁剪
        end_pa = managed_end;
    }
    start_pa = ROUNDUP(start_pa, PGSIZE);                  // 起点向上对齐到页边界
    end_pa = ROUNDDOWN(end_pa, PGSIZE);                    // 终点向下对齐到页边界
    if (start_pa >= end_pa) {                              // 区间为空（不足一页）则无需登记
        return;
    }
    // 把物理地址换算成页描述符，并登记 (end_pa - start_pa) / PGSIZE 个空闲页
    init_memmap(pa2page(start_pa), (end_pa - start_pa) >> PGSHIFT);
}

// page_init - 从设备树中探测物理内存，创建页描述符数组，
// 并把每一页真正可用的空闲页交给当前的 pmm_manager 管理。
static void page_init(void) {
    extern char end[];                                 // 链接脚本符号：内核映像的结束地址

    uint64_t mem_base = get_memory_base();              // 从设备树读出物理内存起始地址
    uint64_t mem_size = get_memory_size();              // 从设备树读出物理内存大小

    // without valid device tree information the initialization cannot proceed
    if (mem_base == 0 || mem_size == 0) {               // 设备树信息无效
        panic("page_init: invalid memory information from device tree");
    }

    uintptr_t mem_start = (uintptr_t)mem_base;          // 物理内存起点
    uintptr_t mem_end = mem_start + (uintptr_t)mem_size; // 物理内存终点（不含）
    if (mem_end <= mem_start) {                         // 地址回绕/溢出检查
        panic("page_init: physical memory range overflow");
    }

    // only physical memory above DRAM_BASE is mapped by the boot page table
    if (mem_start < DRAM_BASE) {                        // 低于 DRAM_BASE 的区域没有映射
        mem_start = DRAM_BASE;
    }
    if (mem_end > (KERNTOP - PHYSICAL_MEMORY_OFFSET)) { // 高于内核直接映射区上界的部分不可用
        mem_end = (KERNTOP - PHYSICAL_MEMORY_OFFSET);
    }
    if (mem_end <= mem_start) {                         // 裁剪后没有可用内存
        panic("page_init: no usable physical memory");
    }

    // kernel virtual address = physical address + va_pa_offset
    va_pa_offset = PHYSICAL_MEMORY_OFFSET;              // 建立内核虚拟地址与物理地址的线性偏移

    // npage 是物理内存末尾之后的页号；页描述符数组只覆盖 ppn 在 [nbase, npage) 的页
    npage = PPN(mem_end);                               // 末尾页号 = 末尾物理地址 >> PGSHIFT
    if (npage <= nbase) {                               // 页号范围非法
        panic("page_init: invalid npage");
    }

    // place the page descriptor array right after the kernel image
    pages = (struct Page *)ROUNDUP((uintptr_t)end, PGSIZE); // 页描述符数组紧跟内核映像，并按页对齐

    size_t ndesc = npage - nbase;                       // 需要多少个页描述符
    uintptr_t desc_pa = PADDR((uintptr_t)pages);        // 页描述符数组的物理地址
    uintptr_t desc_end_pa = desc_pa + ndesc * sizeof(struct Page); // 数组占用到哪个物理地址
    if (desc_end_pa > mem_end) {                        // 物理内存放不下描述符数组
        panic("page_init: page descriptors do not fit in physical memory");
    }

    // reserve every page first; init_memmap() clears the free ones
    for (size_t i = 0; i < ndesc; i++) {                // 先把所有页标记为“保留”
        SetPageReserved(pages + i);
    }

    cprintf("Physical memory: [0x%016lx, 0x%016lx), npage = %lu, nbase = %lu\n",
            mem_start, mem_end, (unsigned long)npage, (unsigned long)nbase); // 打印内存范围与页号
    cprintf("Page descriptors: 0x%016lx, %lu pages (%lu bytes)\n",
            (uintptr_t)pages, (unsigned long)ndesc,
            (unsigned long)(ndesc * sizeof(struct Page))); // 打印页描述符数组的位置与大小

    // 以下两段是“已被占用”的物理区间：
    //   [mem_start, (KERNBASE - PHYSICAL_MEMORY_OFFSET))  : OpenSBI / 启动固件
    //   [(KERNBASE - PHYSICAL_MEMORY_OFFSET), desc_end_pa): 内核映像 + 页描述符数组
    struct {
        uintptr_t start;
        uintptr_t end;
    } used[2] = {
        {mem_start, (KERNBASE - PHYSICAL_MEMORY_OFFSET)},   // 固件占用区
        {(KERNBASE - PHYSICAL_MEMORY_OFFSET), desc_end_pa}, // 内核与描述符占用区
    };

    // 分别登记两个占用区之间的“空隙”，这些空隙才是真正的空闲内存
    uintptr_t cursor = mem_start;                       // 扫描游标：当前已处理到的物理地址
    for (size_t i = 0; i < sizeof(used) / sizeof(used[0]); i++) { // 遍历每个占用区
        uintptr_t start = used[i].start;                // 占用区起点
        uintptr_t end = used[i].end;                    // 占用区终点

        if (start < mem_start) {                        // 裁剪到可用内存范围内
            start = mem_start;
        }
        if (end > mem_end) {
            end = mem_end;
        }
        if (start >= end) {                             // 空区间直接跳过
            continue;
        }
        if (start > cursor) {                           // 占用区之前有一段空隙：登记为空闲
            init_free_pages(cursor, start);
        }
        if (end > cursor) {                             // 游标推进到占用区末尾
            cursor = end;
        }
    }
    if (cursor < mem_end) {                             // 最后一个占用区之后剩余的空闲内存
        init_free_pages(cursor, mem_end);
    }

    cprintf("Free pages registered: %lu\n", (unsigned long)nr_free_pages()); // 打印成功登记的空闲页数
}

static void enable_paging(void)
{
    write_csr(satp, 0x8000000000000000 | (boot_pgdir_pa >> RISCV_PGSHIFT));
}

// boot_map_segment - setup&enable the paging mechanism
// parameters
//  la:   linear address of this memory need to map (after x86 segment map)
//  size: memory size
//  pa:   physical address of this memory
//  perm: permission of this memory
static void boot_map_segment(pde_t *pgdir, uintptr_t la, size_t size,
                             uintptr_t pa, uint32_t perm)
{
    assert(PGOFF(la) == PGOFF(pa));
    size_t n = ROUNDUP(size + PGOFF(la), PGSIZE) / PGSIZE;
    la = ROUNDDOWN(la, PGSIZE);
    pa = ROUNDDOWN(pa, PGSIZE);
    for (; n > 0; n--, la += PGSIZE, pa += PGSIZE)
    {
        pte_t *ptep = get_pte(pgdir, la, 1);
        assert(ptep != NULL);
        *ptep = pte_create(pa >> PGSHIFT, PTE_V | perm);
    }
}

// boot_alloc_page - allocate one page using pmm->alloc_pages(1)
// return value: the kernel virtual address of this allocated page
// note: this function is used to get the memory for PDT(Page Directory
// Table)&PT(Page Table)
static void *boot_alloc_page(void)
{
    struct Page *p = alloc_page();
    if (p == NULL)
    {
        panic("boot_alloc_page failed.\n");
    }
    return page2kva(p);
}

// pmm_init - setup a pmm to manage physical memory, build PDT&PT to setup
// paging mechanism
//         - check the correctness of pmm & paging mechanism, print PDT&PT
void pmm_init(void)
{
    // We need to alloc/free the physical memory (granularity is 4KB or other
    // size).
    // So a framework of physical memory manager (struct pmm_manager)is defined
    // in pmm.h
    // First we should init a physical memory manager(pmm) based on the
    // framework.
    // Then pmm can alloc/free the physical memory.
    // Now the first_fit/best_fit/worst_fit/buddy_system pmm are available.
    init_pmm_manager();

    // detect physical memory space, reserve already used memory,
    // then use pmm->init_memmap to create free page list
    page_init();

    // use pmm->check to verify the correctness of the alloc/free function in a
    // pmm
    check_alloc_page();

    // create boot_pgdir, an initial page directory(Page Directory Table, PDT)
    extern char boot_page_table_sv39[];
    boot_pgdir_va = (pte_t *)boot_page_table_sv39;
    boot_pgdir_pa = PADDR(boot_pgdir_va);

    check_pgdir();

    static_assert(KERNBASE % PTSIZE == 0 && KERNTOP % PTSIZE == 0);

    // now the basic virtual memory map(see memalyout.h) is established.
    // check the correctness of the basic virtual memory map.
    check_boot_pgdir();

    kmalloc_init();
}

// get_pte - get pte and return the kernel virtual address of this pte for la
//        - if the PT contians this pte didn't exist, alloc a page for PT
// parameter:
//  pgdir:  the kernel virtual base address of PDT
//  la:     the linear address need to map
//  create: a logical value to decide if alloc a page for PT
// return vaule: the kernel virtual address of this pte
pte_t *get_pte(pde_t *pgdir, uintptr_t la, bool create)
{
    pde_t *pdep1 = &pgdir[PDX1(la)];
    if (!(*pdep1 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        // Sv39 reserves U/A/D on non-leaf entries; PTE_U belongs on leaves.
        *pdep1 = pte_create(page2ppn(page), PTE_V);
    }

    pde_t *pdep0 = &((pde_t *)KADDR(PDE_ADDR(*pdep1)))[PDX0(la)];
    if (!(*pdep0 & PTE_V))
    {
        struct Page *page;
        if (!create || (page = alloc_page()) == NULL)
        {
            return NULL;
        }
        set_page_ref(page, 1);
        uintptr_t pa = page2pa(page);
        memset(KADDR(pa), 0, PGSIZE);
        *pdep0 = pte_create(page2ppn(page), PTE_V);
    }
    return &((pte_t *)KADDR(PDE_ADDR(*pdep0)))[PTX(la)];
}

// get_page - get related Page struct for linear address la using PDT pgdir
struct Page *get_page(pde_t *pgdir, uintptr_t la, pte_t **ptep_store)
{
    pte_t *ptep = get_pte(pgdir, la, 0);
    if (ptep_store != NULL)
    {
        *ptep_store = ptep;
    }
    if (ptep != NULL && *ptep & PTE_V)
    {
        return pte2page(*ptep);
    }
    return NULL;
}

// page_remove_pte - free an Page sturct which is related linear address la
//                - and clean(invalidate) pte which is related linear address la
// note: PT is changed, so the TLB need to be invalidate
static inline void page_remove_pte(pde_t *pgdir, uintptr_t la, pte_t *ptep)
{
    if (*ptep & PTE_V)
    {
        struct Page *page = pte2page(*ptep);
        page_ref_dec(page);
        if (page_ref(page) == 0)
        {
            free_page(page);
        }
        *ptep = 0;
        tlb_invalidate(pgdir, la);
    }
}

void unmap_range(pde_t *pgdir, uintptr_t start, uintptr_t end)
{
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    do
    {
        pte_t *ptep = get_pte(pgdir, start, 0);
        if (ptep == NULL)
        {
            start = ROUNDDOWN(start + PTSIZE, PTSIZE);
            continue;
        }
        if (*ptep != 0)
        {
            page_remove_pte(pgdir, start, ptep);
        }
        start += PGSIZE;
    } while (start != 0 && start < end);
}

void exit_range(pde_t *pgdir, uintptr_t start, uintptr_t end)
{
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    uintptr_t d1start, d0start;
    int free_pt, free_pd0;
    pde_t *pd0, *pt, pde1, pde0;
    d1start = ROUNDDOWN(start, PDSIZE);
    d0start = ROUNDDOWN(start, PTSIZE);
    do
    {
        // level 1 page directory entry
        pde1 = pgdir[PDX1(d1start)];
        // if there is a valid entry, get into level 0
        // and try to free all page tables pointed to by
        // all valid entries in level 0 page directory,
        // then try to free this level 0 page directory
        // and update level 1 entry
        if (pde1 & PTE_V)
        {
            pd0 = page2kva(pde2page(pde1));
            // try to free all page tables
            free_pd0 = 1;
            do
            {
                pde0 = pd0[PDX0(d0start)];
                if (pde0 & PTE_V)
                {
                    pt = page2kva(pde2page(pde0));
                    // try to free page table
                    free_pt = 1;
                    for (int i = 0; i < NPTEENTRY; i++)
                        if (pt[i] & PTE_V)
                        {
                            free_pt = 0;
                            break;
                        }
                    // free it only when all entry are already invalid
                    if (free_pt)
                    {
                        free_page(pde2page(pde0));
                        pd0[PDX0(d0start)] = 0;
                    }
                }
                d0start += PTSIZE;
            } while (d0start != 0 && d0start < d1start + PDSIZE && d0start < end);
            // Other VMAs may still own tables outside this range. Inspect the
            // whole directory before freeing it; invalid entries are harmless.
            for (int i = 0; i < NPDEENTRY; i++)
            {
                if (pd0[i] & PTE_V)
                {
                    free_pd0 = 0;
                    break;
                }
            }
            // free level 0 page directory only when all pde0s in it are already invalid
            if (free_pd0)
            {
                free_page(pde2page(pde1));
                pgdir[PDX1(d1start)] = 0;
            }
        }
        d1start += PDSIZE;
        d0start = d1start;
    } while (d1start != 0 && d1start < end);
}


//lab5 function3 2510725
// copy_range - 把 from 页表中 [start, end) 的有效映射复制到 to 页表
//            - share=false：分配新页并复制内容（独立地址空间）
//            - share=true ：COW 共享。可写页在父子两边都降为只读并置 PTE_COW，
//                           只增加物理页引用计数，不在 fork 时复制内容。
int
copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)
{
    // 调用者传入的区间来自 vma，必须按页对齐并位于用户地址空间
    assert(start % PGSIZE == 0 && end % PGSIZE == 0);
    assert(USER_ACCESS(start, end));

    do
    {
        // 只查询源页表，绝不能因为复制而给源进程凭空分配页表
        pte_t *ptep = get_pte(from, start, 0);
        if (ptep == NULL)
        {
            // 源地址连页表都不存在，跳过该二级页表覆盖的整个范围
            start = ROUNDDOWN(start + PTSIZE, PTSIZE);
            continue;
        }

        if (*ptep & PTE_V)
        {
            // 只复制软件权限位；PTE_V 由 page_insert 重新置位，
            // A/D 等硬件状态位不带给新进程
            pte_t oldpte = *ptep;
            uint32_t perm = (uint32_t)(oldpte & (PTE_U | PTE_R | PTE_W | PTE_X));
            struct Page *page = pte2page(oldpte);
            // 可写页（或已经是 COW 的页）在 fork 后必须变成 COW；
            // 只读代码页保持只读共享，永远不带 PTE_COW。
            bool cow = (oldpte & (PTE_W | PTE_COW)) != 0;

            if (share)
            {
                if (cow)
                {
                    // 父进程这一侧：清除写权限，打上 COW 标记
                    *ptep = (oldpte & ~PTE_W) | PTE_COW;
                    tlb_invalidate(from, start);
                    perm = (perm & ~PTE_W) | PTE_COW;
                }
                // 子进程这一侧：映射同一物理页，page_insert 递增引用计数
                if (page_insert(to, page, start, perm) != 0)
                {
                    // 子进程映射失败：撤销父进程 PTE 的 COW 降级
                    if (cow)
                    {
                        *ptep = oldpte;
                        tlb_invalidate(from, start);
                    }
                    return -E_NO_MEM;
                }
            }
            else
            {
                // 独立复制：先整页复制内容，再建立目标映射
                struct Page *newpage = alloc_page();
                if (newpage == NULL)
                {
                    return -E_NO_MEM;
                }
                memcpy(page2kva(newpage), page2kva(page), PGSIZE);
                if (page_insert(to, newpage, start, perm) != 0)
                {
                    // 映射失败时新页尚未挂入页表，直接释放，避免页泄漏
                    free_page(newpage);
                    return -E_NO_MEM;
                }
            }
        }
        start += PGSIZE;
    } while (start != 0 && start < end);

    return 0;
}


//LAB4 function1 2514207

// page_insert - 在 pgdir 中建立线性地址 la 到物理页 page 的映射，权限为 perm
//             - 若 la 原来已映射到别的页，则解除旧映射并递减其引用计数
int page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm)
{
    pte_t *ptep = get_pte(pgdir, la, 1);               // 取得 PTE，必要时创建中间页表
    if (ptep == NULL)                                  // 页表分配失败（内存不足）
    {
        return -E_NO_MEM;                              // 返回负错误码
    }

    struct Page *old_page = (*ptep & PTE_V) ? pte2page(*ptep) : NULL; // 记录该地址原有的映射（若有）
    if (old_page != page)                              // 不是重复映射同一页
    {
        page_ref_inc(page);                            // 新页引用计数加一
    }
    // Replace all permission bits, including when remapping the same page.
    *ptep = pte_create(page2ppn(page), perm);          // 写入新 PTE（完全替换权限位）
    tlb_invalidate(pgdir, la);                         // 让旧地址翻译立即失效

    // Retire the old mapping only after its translation has been invalidated.
    if (old_page != NULL && old_page != page && page_ref_dec(old_page) == 0) // 旧页不再被引用
    {
        free_page(old_page);                           // 释放旧页
    }
    return 0;                                          // 成功
}

// page_remove - 解除线性地址 la 的页映射，并在引用计数归零时释放物理页
void page_remove(pde_t *pgdir, uintptr_t la)
{
    pte_t *ptep = get_pte(pgdir, la, 0);               // 只查询不创建
    if (ptep == NULL || !(*ptep & PTE_V))              // 没有有效映射，无需处理
    {
        return;
    }

    struct Page *page = pte2page(*ptep);               // 取得被映射的物理页
    *ptep = 0;                                         // 清空 PTE（解除映射）
    tlb_invalidate(pgdir, la);                         // 刷新该地址的 TLB 项
    if (page_ref_dec(page) == 0)                       // 引用计数减一，若已无人使用
    {
        free_page(page);                               // 归还物理页
    }
}


// invalidate a TLB entry, but only if the page tables being
// edited are the ones currently in use by the processor.
void tlb_invalidate(pde_t *pgdir, uintptr_t la)
{
    asm volatile("sfence.vma %0" : : "r"(la));
}

// pgdir_alloc_page - call alloc_page & page_insert functions to
//                  - allocate a page size memory & setup an addr map
//                  - pa<->la with linear address la and the PDT pgdir
struct Page *pgdir_alloc_page(pde_t *pgdir, uintptr_t la, uint32_t perm)
{
    struct Page *page = alloc_page();
    if (page != NULL)
    {
        if (page_insert(pgdir, page, la, perm) != 0)
        {
            free_page(page);
            return NULL;
        }
        // swap_map_swappable(check_mm_struct, la, page, 0);
        page->pra_vaddr = la;
        assert(page_ref(page) == 1);
        // cprintf("get No. %d  page: pra_vaddr %x, pra_link.prev %x,
        // pra_link_next %x in pgdir_alloc_page\n", (page-pages),
        // page->pra_vaddr,page->pra_page_link.prev,
        // page->pra_page_link.next);
    }

    return page;
}

static void check_alloc_page(void)
{
    pmm_manager->check();
    cprintf("check_alloc_page() succeeded!\n");
}

static void check_pgdir(void)
{
    // assert(npage <= KMEMSIZE / PGSIZE);
    // The memory starts at 2GB in RISC-V
    // so npage is always larger than KMEMSIZE / PGSIZE
    size_t nr_free_store;

    nr_free_store = nr_free_pages();

    assert(npage <= KERNTOP / PGSIZE);
    assert(boot_pgdir_va != NULL && (uint32_t)PGOFF(boot_pgdir_va) == 0);
    assert(get_page(boot_pgdir_va, 0x0, NULL) == NULL);

    struct Page *p1, *p2;
    p1 = alloc_page();
    assert(page_insert(boot_pgdir_va, p1, 0x0, 0) == 0);

    pte_t *ptep;
    assert((ptep = get_pte(boot_pgdir_va, 0x0, 0)) != NULL);
    assert(pte2page(*ptep) == p1);
    assert(page_ref(p1) == 1);

    ptep = (pte_t *)KADDR(PDE_ADDR(boot_pgdir_va[0]));
    ptep = (pte_t *)KADDR(PDE_ADDR(ptep[0])) + 1;
    assert(get_pte(boot_pgdir_va, PGSIZE, 0) == ptep);

    p2 = alloc_page();
    assert(page_insert(boot_pgdir_va, p2, PGSIZE, PTE_U | PTE_W) == 0);
    assert((ptep = get_pte(boot_pgdir_va, PGSIZE, 0)) != NULL);
    assert(*ptep & PTE_U);
    assert(*ptep & PTE_W);
    assert((boot_pgdir_va[0] & (PTE_U | PTE_A | PTE_D)) == 0);
    assert(page_ref(p2) == 1);

    assert(page_insert(boot_pgdir_va, p1, PGSIZE, 0) == 0);
    assert(page_ref(p1) == 2);
    assert(page_ref(p2) == 0);
    assert((ptep = get_pte(boot_pgdir_va, PGSIZE, 0)) != NULL);
    assert(pte2page(*ptep) == p1);
    assert((*ptep & PTE_U) == 0);

    page_remove(boot_pgdir_va, 0x0);
    assert(page_ref(p1) == 1);
    assert(page_ref(p2) == 0);

    page_remove(boot_pgdir_va, PGSIZE);
    assert(page_ref(p1) == 0);
    assert(page_ref(p2) == 0);

    assert(page_ref(pde2page(boot_pgdir_va[0])) == 1);

    pde_t *pd1 = boot_pgdir_va, *pd0 = page2kva(pde2page(boot_pgdir_va[0]));
    free_page(pde2page(pd0[0]));
    free_page(pde2page(pd1[0]));
    boot_pgdir_va[0] = 0;
    flush_tlb();

    assert(nr_free_store == nr_free_pages());

    cprintf("check_pgdir() succeeded!\n");
}

static void check_boot_pgdir(void)
{
    size_t nr_free_store;
    pte_t *ptep;
    int i;

    nr_free_store = nr_free_pages();

    for (i = ROUNDDOWN(KERNBASE, PGSIZE); i < npage * PGSIZE; i += PGSIZE)
    {
        assert((ptep = get_pte(boot_pgdir_va, (uintptr_t)KADDR(i), 0)) != NULL);
        assert(PTE_ADDR(*ptep) == i);
    }

    assert(boot_pgdir_va[0] == 0);

    struct Page *p;
    p = alloc_page();
    assert(page_insert(boot_pgdir_va, p, 0x100, PTE_W | PTE_R) == 0);
    assert(page_ref(p) == 1);
    assert(page_insert(boot_pgdir_va, p, 0x100 + PGSIZE, PTE_W | PTE_R) == 0);
    assert(page_ref(p) == 2);

    const char *str = "ucore: Hello world!!";
    strcpy((void *)0x100, str);
    assert(strcmp((void *)0x100, (void *)(0x100 + PGSIZE)) == 0);

    *(char *)(page2kva(p) + 0x100) = '\0';
    assert(strlen((const char *)0x100) == 0);

    pde_t *pd1 = boot_pgdir_va, *pd0 = page2kva(pde2page(boot_pgdir_va[0]));
    free_page(p);
    free_page(pde2page(pd0[0]));
    free_page(pde2page(pd1[0]));
    boot_pgdir_va[0] = 0;
    flush_tlb();

    assert(nr_free_store == nr_free_pages());

    cprintf("check_boot_pgdir() succeeded!\n");
}

// perm2str - use string 'u,r,w,-' to present the permission
static const char *perm2str(int perm)
{
    static char str[4];
    str[0] = (perm & PTE_U) ? 'u' : '-';
    str[1] = 'r';
    str[2] = (perm & PTE_W) ? 'w' : '-';
    str[3] = '\0';
    return str;
}

// get_pgtable_items - In [left, right] range of PDT or PT, find a continuous
// linear addr space
//                  - (left_store*X_SIZE~right_store*X_SIZE) for PDT or PT
//                  - X_SIZE=PTSIZE=4M, if PDT; X_SIZE=PGSIZE=4K, if PT
// paramemters:
//  left:        no use ???
//  right:       the high side of table's range
//  start:       the low side of table's range
//  table:       the beginning addr of table
//  left_store:  the pointer of the high side of table's next range
//  right_store: the pointer of the low side of table's next range
//  return value: 0 - not a invalid item range, perm - a valid item range with
//  perm permission
static int get_pgtable_items(size_t left, size_t right, size_t start,
                             uintptr_t *table, size_t *left_store,
                             size_t *right_store)
{
    if (start >= right)
    {
        return 0;
    }
    while (start < right && !(table[start] & PTE_V))
    {
        start++;
    }
    if (start < right)
    {
        if (left_store != NULL)
        {
            *left_store = start;
        }
        int perm = (table[start++] & PTE_USER);
        while (start < right && (table[start] & PTE_USER) == perm)
        {
            start++;
        }
        if (right_store != NULL)
        {
            *right_store = start;
        }
        return perm;
    }
    return 0;
}
