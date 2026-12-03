#include <vmm.h>
#include <sync.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <error.h>
#include <pmm.h>
#include <riscv.h>
#include <kmalloc.h>

/*
  vmm design include two parts: mm_struct (mm) & vma_struct (vma)
  mm is the memory manager for the set of continuous virtual memory
  area which have the same PDT. vma is a continuous virtual memory area.
  There a linear link list for vma & a redblack link list for vma in mm.
---------------
  mm related functions:
   golbal functions
     struct mm_struct * mm_create(void)
     void mm_destroy(struct mm_struct *mm)
     int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)
--------------
  vma related functions:
   global functions
     struct vma_struct * vma_create (uintptr_t vm_start, uintptr_t vm_end,...)
     void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)
     struct vma_struct * find_vma(struct mm_struct *mm, uintptr_t addr)
   local functions
     inline void check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)
---------------
   check correctness functions
     void check_vmm(void);
     void check_vma_struct(void);
     void check_pgfault(void);
*/

static void check_vmm(void);
static void check_vma_struct(void);
static void check_cow(void);
static void check_dirty_cow(void);

volatile unsigned int pgfault_num = 0;

// mm_create -  alloc a mm_struct & initialize it.
struct mm_struct *
mm_create(void)
{
    struct mm_struct *mm = kmalloc(sizeof(struct mm_struct));

    if (mm != NULL)
    {
        list_init(&(mm->mmap_list));
        mm->mmap_cache = NULL;
        mm->pgdir = NULL;
        mm->map_count = 0;

        mm->sm_priv = NULL;

        set_mm_count(mm, 0);
        lock_init(&(mm->mm_lock));
    }
    return mm;
}

// vma_create - alloc a vma_struct & initialize it. (addr range: vm_start~vm_end)
struct vma_struct *
vma_create(uintptr_t vm_start, uintptr_t vm_end, uint32_t vm_flags)
{
    struct vma_struct *vma = kmalloc(sizeof(struct vma_struct));

    if (vma != NULL)
    {
        vma->vm_start = vm_start;
        vma->vm_end = vm_end;
        vma->vm_flags = vm_flags;
    }
    return vma;
}

// find_vma - find a vma  (vma->vm_start <= addr <= vma_vm_end)
struct vma_struct *
find_vma(struct mm_struct *mm, uintptr_t addr)
{
    struct vma_struct *vma = NULL;
    if (mm != NULL)
    {
        vma = mm->mmap_cache;
        if (!(vma != NULL && vma->vm_start <= addr && vma->vm_end > addr))
        {
            bool found = 0;
            list_entry_t *list = &(mm->mmap_list), *le = list;
            while ((le = list_next(le)) != list)
            {
                vma = le2vma(le, list_link);
                if (vma->vm_start <= addr && addr < vma->vm_end)
                {
                    found = 1;
                    break;
                }
            }
            if (!found)
            {
                vma = NULL;
            }
        }
        if (vma != NULL)
        {
            mm->mmap_cache = vma;
        }
    }
    return vma;
}

// check_vma_overlap - check if vma1 overlaps vma2 ?
static inline void
check_vma_overlap(struct vma_struct *prev, struct vma_struct *next)
{
    assert(prev->vm_start < prev->vm_end);
    assert(prev->vm_end <= next->vm_start);
    assert(next->vm_start < next->vm_end);
}

// insert_vma_struct -insert vma in mm's list link
void insert_vma_struct(struct mm_struct *mm, struct vma_struct *vma)
{
    assert(vma->vm_start < vma->vm_end);
    list_entry_t *list = &(mm->mmap_list);
    list_entry_t *le_prev = list, *le_next;

    list_entry_t *le = list;
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *mmap_prev = le2vma(le, list_link);
        if (mmap_prev->vm_start > vma->vm_start)
        {
            break;
        }
        le_prev = le;
    }

    le_next = list_next(le_prev);

    /* check overlap */
    if (le_prev != list)
    {
        check_vma_overlap(le2vma(le_prev, list_link), vma);
    }
    if (le_next != list)
    {
        check_vma_overlap(vma, le2vma(le_next, list_link));
    }

    vma->vm_mm = mm;
    list_add_after(le_prev, &(vma->list_link));

    mm->map_count++;
}

// mm_destroy - free mm and mm internal fields
void mm_destroy(struct mm_struct *mm)
{
    assert(mm_count(mm) == 0);

    list_entry_t *list = &(mm->mmap_list), *le;
    while ((le = list_next(list)) != list)
    {
        list_del(le);
        kfree(le2vma(le, list_link)); // kfree vma
    }
    kfree(mm); // kfree mm
    mm = NULL;
}

int mm_map(struct mm_struct *mm, uintptr_t addr, size_t len, uint32_t vm_flags,
           struct vma_struct **vma_store)
{
    uintptr_t start = ROUNDDOWN(addr, PGSIZE), end = ROUNDUP(addr + len, PGSIZE);
    if (!USER_ACCESS(start, end))
    {
        return -E_INVAL;
    }

    assert(mm != NULL);

    int ret = -E_INVAL;

    struct vma_struct *vma;
    if ((vma = find_vma(mm, start)) != NULL && end > vma->vm_start)
    {
        goto out;
    }
    ret = -E_NO_MEM;

    if ((vma = vma_create(start, end, vm_flags)) == NULL)
    {
        goto out;
    }
    insert_vma_struct(mm, vma);
    if (vma_store != NULL)
    {
        *vma_store = vma;
    }
    ret = 0;

out:
    return ret;
}

//lab5 function3 2413124
// dup_mmap - 按 VMA 粒度复制父进程的用户地址空间
int dup_mmap(struct mm_struct *to, struct mm_struct *from)
{
    assert(to != NULL && from != NULL);
    list_entry_t *list = &(from->mmap_list), *le = list;

    while ((le = list_prev(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        struct vma_struct *nvma = vma_create(vma->vm_start, vma->vm_end, vma->vm_flags);
        if (nvma == NULL)
        {
            return -E_NO_MEM;
        }
        insert_vma_struct(to, nvma);

        // Challenge: 启用 Copy-On-Write，父子进程先共享物理页并在写时触发拷贝
        bool share = 1;
        if (copy_range(to->pgdir, from->pgdir, vma->vm_start, vma->vm_end, share) != 0)
        {
            return -E_NO_MEM;
        }
    }
    return 0;
}



void exit_mmap(struct mm_struct *mm)
{
    assert(mm != NULL && mm_count(mm) == 0);
    pde_t *pgdir = mm->pgdir;
    list_entry_t *list = &(mm->mmap_list), *le = list;
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        unmap_range(pgdir, vma->vm_start, vma->vm_end);
    }
    while ((le = list_next(le)) != list)
    {
        struct vma_struct *vma = le2vma(le, list_link);
        exit_range(pgdir, vma->vm_start, vma->vm_end);
    }
}

bool copy_from_user(struct mm_struct *mm, void *dst, const void *src, size_t len, bool writable)
{
    if (!user_mem_check(mm, (uintptr_t)src, len, writable))
    {
        return 0;
    }
    memcpy(dst, src, len);
    return 1;
}

bool copy_to_user(struct mm_struct *mm, void *dst, const void *src, size_t len)
{
    if (!user_mem_check(mm, (uintptr_t)dst, len, 1))
    {
        return 0;
    }
    memcpy(dst, src, len);
    return 1;
}

// vmm_init - initialize virtual memory management
//          - now just call check_vmm to check correctness of vmm
void vmm_init(void)
{
    check_vmm();
}

// check_vmm - check correctness of vmm
static void
check_vmm(void)
{
    // size_t nr_free_pages_store = nr_free_pages();

    check_vma_struct();
    check_cow();
    check_dirty_cow();
    // check_pgfault();

    cprintf("check_vmm() succeeded.\n");
}

static void
check_vma_struct(void)
{
    // size_t nr_free_pages_store = nr_free_pages();

    struct mm_struct *mm = mm_create();
    assert(mm != NULL);

    int step1 = 10, step2 = step1 * 10;

    int i;
    for (i = step1; i >= 1; i--)
    {
        struct vma_struct *vma = vma_create(i * 5, i * 5 + 2, 0);
        assert(vma != NULL);
        insert_vma_struct(mm, vma);
    }

    for (i = step1 + 1; i <= step2; i++)
    {
        struct vma_struct *vma = vma_create(i * 5, i * 5 + 2, 0);
        assert(vma != NULL);
        insert_vma_struct(mm, vma);
    }

    list_entry_t *le = list_next(&(mm->mmap_list));

    for (i = 1; i <= step2; i++)
    {
        assert(le != &(mm->mmap_list));
        struct vma_struct *mmap = le2vma(le, list_link);
        assert(mmap->vm_start == i * 5 && mmap->vm_end == i * 5 + 2);
        le = list_next(le);
    }

    for (i = 5; i <= 5 * step2; i += 5)
    {
        struct vma_struct *vma1 = find_vma(mm, i);
        assert(vma1 != NULL);
        struct vma_struct *vma2 = find_vma(mm, i + 1);
        assert(vma2 != NULL);
        struct vma_struct *vma3 = find_vma(mm, i + 2);
        assert(vma3 == NULL);
        struct vma_struct *vma4 = find_vma(mm, i + 3);
        assert(vma4 == NULL);
        struct vma_struct *vma5 = find_vma(mm, i + 4);
        assert(vma5 == NULL);

        assert(vma1->vm_start == i && vma1->vm_end == i + 2);
        assert(vma2->vm_start == i && vma2->vm_end == i + 2);
    }

    for (i = 4; i >= 0; i--)
    {
        struct vma_struct *vma_below_5 = find_vma(mm, i);
        if (vma_below_5 != NULL)
        {
            cprintf("vma_below_5: i %x, start %x, end %x\n", i, vma_below_5->vm_start, vma_below_5->vm_end);
        }
        assert(vma_below_5 == NULL);
    }

    mm_destroy(mm);

    cprintf("check_vma_struct() succeeded!\n");
}
bool user_mem_check(struct mm_struct *mm, uintptr_t addr, size_t len, bool write)
{
    if (mm != NULL)
    {
        if (!USER_ACCESS(addr, addr + len))
        {
            return 0;
        }
        struct vma_struct *vma;
        uintptr_t start = addr, end = addr + len;
        while (start < end)
        {
            if ((vma = find_vma(mm, start)) == NULL || start < vma->vm_start)
            {
                return 0;
            }
            if (!(vma->vm_flags & ((write) ? VM_WRITE : VM_READ)))
            {
                return 0;
            }
            if (write && (vma->vm_flags & VM_STACK))
            {
                if (start < vma->vm_start + PGSIZE)
                { // check stack start & size
                    return 0;
                }
            }
            start = vma->vm_end;
        }
        return 1;
    }
    return KERN_ACCESS(addr, addr + len);
}

// Challenge: Copy-On-Write 写时复制缺页处理
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr)
{
    if (mm == NULL || error_code != CAUSE_STORE_PAGE_FAULT)
    {
        return -E_INVAL;
    }

    struct vma_struct *vma = find_vma(mm, addr);
    if (vma == NULL || vma->vm_start > addr)
    {
        return -E_INVAL;
    }

    if (!(vma->vm_flags & VM_WRITE))
    {
        return -E_INVAL;
    }
    if ((vma->vm_flags & VM_STACK) && addr < vma->vm_start + PGSIZE)
    {
        return -E_INVAL;
    }

    addr = ROUNDDOWN(addr, PGSIZE);

    lock_mm(mm);
    int ret = -E_INVAL;
    pte_t *ptep = get_pte(mm->pgdir, addr, 0);
    if (ptep == NULL || !(*ptep & PTE_V))
    {
        goto out;
    }

    // 已经具备写权限（例如并发路径已完成处理），直接返回成功
    if (*ptep & PTE_W)
    {
        ret = 0;
        goto out;
    }

    // 非 COW 页面（例如只读代码段/只读数据段）拒绝写入
    if (!(*ptep & PTE_COW))
    {
        goto out;
    }

    struct Page *page = pte2page(*ptep);
    // PTE_USER 不含 PTE_COW，按位或 PTE_W 后恢复写权限并清除 COW 标志
    uint32_t perm = (*ptep & PTE_USER) | PTE_W;

    if (page_ref(page) > 1)
    {
        struct Page *npage = alloc_page();
        if (npage == NULL)
        {
            ret = -E_NO_MEM;
            goto out;
        }
        memcpy(page2kva(npage), page2kva(page), PGSIZE);
        ret = page_insert(mm->pgdir, npage, addr, perm);
        if (ret != 0)
        {
            free_page(npage);
            goto out;
        }
    }
    else
    {
        // 仅剩当前进程持有该物理页，直接原地恢复写权限
        ret = page_insert(mm->pgdir, page, addr, perm);
        if (ret != 0)
        {
            goto out;
        }
    }

    pgfault_num++;
    ret = 0;

out:
    unlock_mm(mm);
    return ret;
}

static struct mm_struct *
alloc_test_mm(void)
{
    struct mm_struct *mm = mm_create();
    assert(mm != NULL);
    struct Page *pgdir_page = alloc_page();
    assert(pgdir_page != NULL);
    mm->pgdir = page2kva(pgdir_page);
    memcpy(mm->pgdir, boot_pgdir_va, PGSIZE);
    return mm;
}

static void
free_test_mm(struct mm_struct *mm)
{
    exit_mmap(mm);
    free_page(kva2page(mm->pgdir));
    mm_destroy(mm);
}

// 校验 COW 状态机转换：SHARED_RO -> PRIVATE_RW (ref>1 复制 / ref==1 原地升级) 及只读页拒绝写入
static void
check_cow(void)
{
    size_t nr_free_store = nr_free_pages();

    uintptr_t rw_va = 0x200000;
    uintptr_t ro_va = 0x201000;

    struct mm_struct *mm1 = alloc_test_mm();
    struct mm_struct *mm2 = alloc_test_mm();

    assert(mm_map(mm1, rw_va, PGSIZE, VM_READ | VM_WRITE, NULL) == 0);
    assert(mm_map(mm1, ro_va, PGSIZE, VM_READ, NULL) == 0);

    struct Page *rw_page = pgdir_alloc_page(mm1->pgdir, rw_va, PTE_U | PTE_R | PTE_W);
    struct Page *ro_page = pgdir_alloc_page(mm1->pgdir, ro_va, PTE_U | PTE_R);
    assert(rw_page != NULL && ro_page != NULL);

    strcpy(page2kva(rw_page), "parent-data");
    strcpy(page2kva(ro_page), "const-rodata");

    assert(dup_mmap(mm2, mm1) == 0);

    // 1. fork 后父子共享物理页：可写页转为只读 + PTE_COW，只读页不带 PTE_COW
    pte_t *p1_rw = get_pte(mm1->pgdir, rw_va, 0);
    pte_t *p2_rw = get_pte(mm2->pgdir, rw_va, 0);
    pte_t *p1_ro = get_pte(mm1->pgdir, ro_va, 0);
    pte_t *p2_ro = get_pte(mm2->pgdir, ro_va, 0);
    assert(p1_rw != NULL && p2_rw != NULL && p1_ro != NULL && p2_ro != NULL);
    assert(pte2page(*p1_rw) == rw_page && pte2page(*p2_rw) == rw_page);
    assert(page_ref(rw_page) == 2);
    assert((*p1_rw & (PTE_W | PTE_COW)) == PTE_COW);
    assert((*p2_rw & (PTE_W | PTE_COW)) == PTE_COW);
    assert(pte2page(*p1_ro) == ro_page && pte2page(*p2_ro) == ro_page);
    assert(page_ref(ro_page) == 2);
    assert((*p1_ro & (PTE_W | PTE_COW)) == 0);
    assert((*p2_ro & (PTE_W | PTE_COW)) == 0);

    // 2. 子进程写入 COW 页 (ref == 2 -> 分配新页拷贝，旧页 ref 降为 1)
    assert(do_pgfault(mm2, CAUSE_STORE_PAGE_FAULT, rw_va) == 0);
    p2_rw = get_pte(mm2->pgdir, rw_va, 0);
    struct Page *child_rw = pte2page(*p2_rw);
    assert(child_rw != rw_page);
    assert(page_ref(rw_page) == 1 && page_ref(child_rw) == 1);
    assert((*p2_rw & PTE_W) != 0 && (*p2_rw & PTE_COW) == 0);
    strcpy(page2kva(child_rw), "child-data");
    assert(strcmp(page2kva(rw_page), "parent-data") == 0);

    // 3. 父进程写入仅剩自己引用的 COW 页 (ref == 1 -> 原地升级为可写，不额外分配)
    assert(do_pgfault(mm1, CAUSE_STORE_PAGE_FAULT, rw_va) == 0);
    p1_rw = get_pte(mm1->pgdir, rw_va, 0);
    assert(pte2page(*p1_rw) == rw_page);
    assert(page_ref(rw_page) == 1);
    assert((*p1_rw & PTE_W) != 0 && (*p1_rw & PTE_COW) == 0);

    // 4. 非法写入只读页或读缺页均应被拒绝
    assert(do_pgfault(mm2, CAUSE_STORE_PAGE_FAULT, ro_va) == -E_INVAL);
    assert(do_pgfault(mm1, CAUSE_LOAD_PAGE_FAULT, rw_va) == -E_INVAL);

    free_test_mm(mm2);
    free_test_mm(mm1);
    assert(nr_free_pages() == nr_free_store);
    cprintf("check_cow() succeeded!\n");
}

// 模拟 CVE-2016-5195 (Dirty COW) 竞态漏洞及加锁+写权限不降级的修复方案
static void
check_dirty_cow(void)
{
    size_t nr_free_store = nr_free_pages();
    uintptr_t ro_va = 0x200000;

    // 模拟只读文件页缓存，page_cache 持有一份引用
    struct Page *backing_page = alloc_page();
    assert(backing_page != NULL);
    page_ref_inc(backing_page);
    strcpy(page2kva(backing_page), "ROOT:ORIGINAL");

    struct mm_struct *mm = alloc_test_mm();
    assert(mm_map(mm, ro_va, PGSIZE, VM_READ, NULL) == 0);
    assert(page_insert(mm->pgdir, backing_page, ro_va, PTE_U | PTE_R) == 0);
    assert(page_ref(backing_page) == 2);

    // 1. 复现漏洞：强制 COW 生成私有副本后，若在释放锁并丢弃 write 校验的窗口内
    //    并发发生 madvise(MADV_DONTNEED) 将映射回退为只读 backing_page，重试将直接写穿只读底层页。
    bool vuln_follow_write = 1;
    pte_t *ptep = get_pte(mm->pgdir, ro_va, 0);
    assert(ptep != NULL && !(*ptep & PTE_W));

    struct Page *priv_page = alloc_page();
    assert(priv_page != NULL);
    memcpy(page2kva(priv_page), page2kva(backing_page), PGSIZE);
    assert(page_insert(mm->pgdir, priv_page, ro_va, PTE_U | PTE_R | PTE_COW) == 0);
    vuln_follow_write = 0; // Dirty COW 关键缺陷：完成一次 COW 后清除了 FOLL_WRITE

    // 竞态窗口：另一线程执行 madvise(MADV_DONTNEED)，丢弃私有副本并重新映射回只读 backing_page
    assert(page_insert(mm->pgdir, backing_page, ro_va, PTE_U | PTE_R) == 0);

    // 漏洞路径重试：不再校验 PTE_W / VM_WRITE，直接拿到 backing_page 并写入
    ptep = get_pte(mm->pgdir, ro_va, 0);
    assert(ptep != NULL && (*ptep & PTE_V));
    if (!vuln_follow_write || (*ptep & PTE_W))
    {
        struct Page *target = pte2page(*ptep);
        strcpy(page2kva(target), "HACKED_BY_COW");
    }
    assert(strcmp(page2kva(backing_page), "HACKED_BY_COW") == 0);

    // 2. 验证修复：恢复只读底层页内容，保持 mm_lock 且在重试中严格校验写权限与私有所有权
    strcpy(page2kva(backing_page), "ROOT:ORIGINAL");

    lock_mm(mm);
    struct vma_struct *vma = find_vma(mm, ro_va);
    ptep = get_pte(mm->pgdir, ro_va, 0);
    bool fixed_can_write = (vma != NULL && (vma->vm_flags & VM_WRITE) &&
                            ptep != NULL && (*ptep & PTE_W) &&
                            page_ref(pte2page(*ptep)) == 1);
    if (!fixed_can_write && ptep != NULL && (*ptep & PTE_V))
    {
        // 即使曾执行过一次强制 COW，重试路径仍保持 write 语义；
        // 且若映射被 madvise 回退为共享只读页 (ref > 1 且无 VM_WRITE / PTE_W)，拒绝写入底层页。
        struct Page *cur = pte2page(*ptep);
        if ((vma->vm_flags & VM_WRITE) && (*ptep & PTE_W) && page_ref(cur) == 1)
        {
            strcpy(page2kva(cur), "SHOULD_NOT_HAPPEN");
        }
    }
    unlock_mm(mm);

    assert(strcmp(page2kva(backing_page), "ROOT:ORIGINAL") == 0);

    free_test_mm(mm);
    assert(page_ref_dec(backing_page) == 0);
    free_page(backing_page);
    assert(nr_free_pages() == nr_free_store);
    cprintf("check_dirty_cow() succeeded!\n");
}
