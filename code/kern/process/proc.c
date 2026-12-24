#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <sbi.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

//lab6 function1-1 2411210 update alloc_proc
// alloc_proc - 分配进程控制块并初始化其全部字段
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc != NULL)
    {
        // 将进程控制块初始化为安全的空白状态，避免后续使用未初始化的字段。
        proc->state = PROC_UNINIT;
        proc->pid = -1;
        proc->runs = 0;
        proc->kstack = 0;
        proc->need_resched = 0;
        proc->parent = NULL;
        proc->mm = NULL;
        memset(&(proc->context), 0, sizeof(struct context));
        proc->tf = NULL;
        proc->pgdir = boot_pgdir_pa;
        proc->flags = 0;
        memset(proc->name, 0, sizeof(proc->name));
        list_init(&proc->list_link);
        list_init(&proc->hash_link);
        proc->exit_code = 0;
        proc->wait_state = 0;
        proc->cptr = proc->yptr = proc->optr = NULL;

        // Lab6: 新进程由 wakeup_proc 入队，首次入队时再分配时间片。
        proc->rq = NULL;
        list_init(&proc->run_link);
        proc->time_slice = 0;
        skew_heap_init(&proc->lab6_run_pool);
        proc->lab6_stride = 0;
        proc->lab6_priority = 1;
    }
    return proc;
}

// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    return memcpy(proc->name, name, PROC_NAME_LEN);
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}

// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}

//lab5 function2 2411210 更新 kernel_thread
// kernel_thread - 创建入口为 fn(arg) 的内核线程
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;
    memset(&tf, 0, sizeof(struct trapframe));

    // kernel_thread_entry 从 s0 取得入口函数，从 s1 取得参数。
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;

    // sret 后进入 S 态并恢复中断；在执行 sret 前保持中断关闭。
    tf.status = (read_csr(sstatus) | SSTATUS_SPP | SSTATUS_SPIE) & ~SSTATUS_SIE;
    tf.epc = (uintptr_t)kernel_thread_entry;

    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}

// setup_kstack - 分配 KSTACKPAGE 个页作为进程的内核栈
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - 释放进程内核栈占用的内存
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - 分配一页作为页目录，并复制内核页表映射
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - 释放页目录占用的内存
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

//lab5 function3 2413124 update copy_mm
// copy_mm - 内核线程共享内核地址空间；用户进程复制父进程的用户地址空间
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    struct mm_struct *mm, *oldmm = current->mm;

    // 内核线程没有用户地址空间
    if (oldmm == NULL)
    {
        proc->mm = NULL;
        return 0;
    }

    // 共享地址空间：只增加引用计数
    if (clone_flags & CLONE_VM)
    {
        mm_count_inc(oldmm);
        proc->mm = oldmm;
        return 0;
    }

    // 普通 fork：新建 mm，复制 VMA 并按写时复制策略共享用户页
    if ((mm = mm_create()) == NULL)
    {
        return -E_NO_MEM;
    }

    lock_mm(oldmm);
    int ret = setup_pgdir(mm);
    if (ret != 0)
    {
        unlock_mm(oldmm);
        mm_destroy(mm);
        return ret;
    }

    ret = dup_mmap(mm, oldmm);
    if (ret != 0)
    {
        unlock_mm(oldmm);
        exit_mmap(mm);
        put_pgdir(mm);
        mm_destroy(mm);
        return ret;
    }
    mm_count_inc(mm);
    proc->mm = mm;
    unlock_mm(oldmm);
    return 0;
}

// copy_thread - put the trapframe and the first-run context on proc's own kstack
static void
copy_thread(struct proc_struct *proc, uintptr_t esp, struct trapframe *tf)
{
    // trapframe sits at the top of the freshly allocated kernel stack
    proc->tf = (struct trapframe *)(proc->kstack + KSTACKSIZE) - 1;
    *(proc->tf) = *tf;

    // child returns 0 from do_fork
    proc->tf->gpr.a0 = 0;
    // kernel threads run with the trapframe as their initial stack
    proc->tf->gpr.sp = (esp == 0) ? (uintptr_t)proc->tf : esp;

    // switch_to jumps here on the first schedule; forkret restores the trapframe
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)(proc->tf);
}

//lab5 function4 2413124
// do_exit - 结束当前进程：释放用户地址空间，转为僵尸态，唤醒父进程
int do_exit(int error_code)
{
    assert(current != idleproc);
    assert(current != initproc);

    // 先切回内核页表再释放用户地址空间，避免 satp 指向已回收的页目录
    if (current->mm != NULL)
    {
        struct mm_struct *mm = current->mm;
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;
        write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) | (boot_pgdir_pa >> RISCV_PGSHIFT));
        flush_tlb();
        if (mm_count_dec(mm) == 0)
        {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
    }

    current->exit_code = error_code;
    current->state = PROC_ZOMBIE;

    bool intr_flag;
    local_intr_save(intr_flag);
    {
        // 唤醒正在等待子进程的父进程
        struct proc_struct *proc = current->parent;
        if (proc != NULL && proc->state == PROC_SLEEPING && proc->wait_state == WT_CHILD)
        {
            wakeup_proc(proc);
        }

        // 子进程过继给 initproc，保证它们退出后仍有人回收
        while (current->cptr != NULL)
        {
            proc = current->cptr;
            current->cptr = proc->optr;
            proc->yptr = NULL;
            if ((proc->optr = initproc->cptr) != NULL)
            {
                initproc->cptr->yptr = proc;
            }
            proc->parent = initproc;
            initproc->cptr = proc;
            if (proc->state == PROC_ZOMBIE && initproc->state == PROC_SLEEPING &&
                initproc->wait_state == WT_CHILD)
            {
                wakeup_proc(initproc);
            }
        }
    }
    local_intr_restore(intr_flag);

    schedule();
    panic("zombie process resumed.\n");
}

// init_main - 创建启动用户程序的内核线程并等待子进程结束
static int user_main(void *arg);
static int
init_main(void *arg)
{
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid <= 0) panic("create user process failed: %d\n", pid);
    set_proc_name(find_proc(pid), "user");
    while (do_wait(0, NULL) == 0) { }
    cprintf("all user-mode processes have quit.\n");
    // 回收结束后，只剩下 idle 和 init，进程链表上只有 init。
    assert(nr_process == 2 && initproc->cptr == NULL);
    assert(list_next(&proc_list) == &initproc->list_link);
    assert(list_prev(&proc_list) == &initproc->list_link);
    assert(initproc->rq == NULL && idleproc->rq == NULL);
    cprintf("init check memory pass.\n");
    sbi_shutdown();
    panic("SBI shutdown failed.\n");
}

/* 用户指针不仅要落在合法 VMA 内，还必须已经映射到用户页。 */
static bool mapped_user_range(struct mm_struct *mm, uintptr_t addr, size_t len, bool write)
{
    if (mm == NULL || len == 0 || addr + len < addr ||
        !user_mem_check(mm, addr, len, write)) return 0;
    uintptr_t end = addr + len;
    for (uintptr_t p = ROUNDDOWN(addr, PGSIZE); p < end; p += PGSIZE) {
        pte_t *pte = get_pte(mm->pgdir, p, 0);
        if (pte == NULL || (*pte & (PTE_V | PTE_U)) != (PTE_V | PTE_U))
            return 0;
        if (write && !(*pte & PTE_W)) {
            // 写参数若处于 COW 只读共享态，在进入关中断临界区前先完成写时复制
            if (!(*pte & PTE_COW) || do_pgfault(mm, CAUSE_STORE_PAGE_FAULT, p) != 0)
                return 0;
        } else if (!write && !(*pte & PTE_R)) {
            return 0;
        }
    }
    return 1;
}

int do_wait(int pid, int *code_store)
{
    if (pid < 0) return -E_BAD_PROC;
    if (code_store != NULL && current->mm != NULL &&
        !mapped_user_range(current->mm, (uintptr_t)code_store, sizeof(int), 1))
        return -E_INVAL;
    for (;;) {
        bool intr_flag, found = 0;
        local_intr_save(intr_flag);
        struct proc_struct *child;
        for (child = current->cptr; child != NULL; child = child->optr) {
            if (pid != 0 && child->pid != pid) continue;
            found = 1;
            if (child->state != PROC_ZOMBIE) continue;
            if (code_store != NULL) *code_store = child->exit_code;
            unhash_proc(child);
            remove_links(child);
            local_intr_restore(intr_flag);
            // do_exit 通常已经释放了地址空间。
            if (child->mm != NULL && mm_count_dec(child->mm) == 0) {
                exit_mmap(child->mm);
                put_pgdir(child->mm);
                mm_destroy(child->mm);
            }
            put_kstack(child);
            kfree(child);
            return 0;
        }
        if (!found) { local_intr_restore(intr_flag); return -E_BAD_PROC; }
        if (current->flags & PF_EXITING) {
            local_intr_restore(intr_flag);
            return -E_KILLED;
        }
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        local_intr_restore(intr_flag);
        schedule();
    }
}

/* 将 ELF 内容复制到新页表对应的物理页，加载失败时旧地址空间不变。
   建立新的页表和用户栈，装入代码段与数据段，并把 trapframe 配置成一个可以从用户入口地址开始执行的状态
*/
static int load_icode(unsigned char *binary, size_t size)
{
    if (size < sizeof(struct elfhdr)) return -E_INVAL_ELF;
    struct elfhdr *elf = (struct elfhdr *)binary;
    if (elf->e_magic != ELF_MAGIC || elf->e_elf[0] != 2 || elf->e_elf[1] != 1 ||
        elf->e_machine != 243 || elf->e_phentsize != sizeof(struct proghdr) ||
        elf->e_phoff > size || elf->e_phnum > (size - elf->e_phoff) / sizeof(struct proghdr))
        return -E_INVAL_ELF;
    struct mm_struct *mm = mm_create();
    if (mm == NULL) return -E_NO_MEM;
    int ret = setup_pgdir(mm);
    if (ret != 0) { mm_destroy(mm); return ret; }
    struct proghdr *ph = (struct proghdr *)(binary + elf->e_phoff);
    bool entry_valid = 0;
    for (size_t i = 0; i < elf->e_phnum; i++, ph++) {
        if (ph->p_type != ELF_PT_LOAD || ph->p_memsz == 0) continue;
        if (ph->p_filesz > ph->p_memsz || ph->p_offset > size ||
            ph->p_filesz > size - ph->p_offset || ph->p_va + ph->p_memsz < ph->p_va ||
            !USER_ACCESS(ph->p_va, ph->p_va + ph->p_memsz)) {
            ret = -E_INVAL_ELF; goto bad;
        }
        uint32_t flags = 0, perm = PTE_U;
        if (ph->p_flags & ELF_PF_R) { flags |= VM_READ; perm |= PTE_R; }
        if (ph->p_flags & ELF_PF_W) { flags |= VM_WRITE | VM_READ; perm |= PTE_W | PTE_R; }
        if (ph->p_flags & ELF_PF_X) { flags |= VM_EXEC; perm |= PTE_X; }
        if (!(perm & (PTE_R | PTE_X))) { ret = -E_INVAL_ELF; goto bad; }
        if ((ph->p_flags & ELF_PF_X) && elf->e_entry >= ph->p_va &&
            elf->e_entry < ph->p_va + ph->p_memsz) entry_valid = 1;
        ret = mm_map(mm, ph->p_va, ph->p_memsz, flags, NULL);
        if (ret != 0) goto bad;
        uintptr_t start = ROUNDDOWN(ph->p_va, PGSIZE);
        uintptr_t end = ROUNDUP(ph->p_va + ph->p_memsz, PGSIZE);
        for (uintptr_t va = start; va < end; va += PGSIZE) {
            struct Page *page = pgdir_alloc_page(mm->pgdir, va, perm);
            if (page == NULL) { ret = -E_NO_MEM; goto bad; }
            unsigned char *dst = page2kva(page);
            memset(dst, 0, PGSIZE);
            uintptr_t lo = va > ph->p_va ? va : ph->p_va;
            uintptr_t file_end = ph->p_va + ph->p_filesz;
            uintptr_t hi = va + PGSIZE < file_end ? va + PGSIZE : file_end;
            if (lo < hi) memcpy(dst + (lo - va), binary + ph->p_offset + (lo - ph->p_va), hi - lo);
        }
    }
    if (!entry_valid) { ret = -E_INVAL_ELF; goto bad; }
    ret = mm_map(mm, USTACKTOP - USTACKSIZE, USTACKSIZE, VM_READ | VM_WRITE | VM_STACK, NULL);
    if (ret != 0) goto bad;
    // 当前框架尚无缺页按需分配，先映射整个可用栈，保留最低页作为保护页。
    for (uintptr_t va = USTACKTOP - USTACKSIZE + PGSIZE; va < USTACKTOP; va += PGSIZE) {
        struct Page *page = pgdir_alloc_page(mm->pgdir, va, PTE_U | PTE_R | PTE_W);
        if (page == NULL) { ret = -E_NO_MEM; goto bad; }
        memset(page2kva(page), 0, PGSIZE);
    }
    struct mm_struct *old = current->mm;
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) | (current->pgdir >> RISCV_PGSHIFT));
    flush_tlb();
    if (old != NULL && mm_count_dec(old) == 0) { exit_mmap(old); put_pgdir(old); mm_destroy(old); }
    struct trapframe *tf = current->tf;
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf->e_entry;
    tf->status = (read_csr(sstatus) & ~(SSTATUS_SPP | SSTATUS_SIE)) | SSTATUS_SPIE;
    return 0;
bad:
    exit_mmap(mm);
    put_pgdir(mm);
    mm_destroy(mm);
    return ret;
}

// 清理旧的 mm，调用 load_icode 装入 ELF 程序，并更新进程名称和执行上下文
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    if (name == NULL || binary == NULL || len == 0 || size == 0 || size > 8 * 1024 * 1024)
        return -E_INVAL;
    size_t namelen = len < PROC_NAME_LEN ? len : PROC_NAME_LEN;
    char local_name[PROC_NAME_LEN + 1];
    unsigned char *image = binary;
    if (current->mm != NULL) {
        if (!mapped_user_range(current->mm, (uintptr_t)name, namelen, 0) ||
            !mapped_user_range(current->mm, (uintptr_t)binary, size, 0)) return -E_INVAL;
        image = kmalloc(size);
        if (image == NULL) return -E_NO_MEM;
        memcpy(image, binary, size);
    }
    memset(local_name, 0, sizeof(local_name));
    memcpy(local_name, name, namelen);
    int ret = load_icode(image, size);
    if (image != binary) kfree(image);
    if (ret == 0) set_proc_name(current, local_name);
    return ret;
}

static int kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    int ret = do_execve(name, strlen(name), binary, size);
    if (ret == 0) forkrets(current->tf); // 复用 __trapret，执行 sret 进入 U 态。
    return ret;
}

// proc_init - 使用当前执行现场初始化 idleproc，并创建第一个内核线程 initproc
void proc_init(void)
{
    int i;

    list_init(&proc_list);
    for (i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(hash_list + i);
    }

    // idleproc 不由其他进程创建，而是直接使用当前执行现场。
    if ((idleproc = alloc_proc()) == NULL)
    {
        panic("cannot alloc idleproc.\n");
    }

    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    // 进入空闲循环后尽快触发调度，让其他线程获得 CPU。
    idleproc->need_resched = 1;
    set_proc_name(idleproc, "idle");
    nr_process++;

    current = idleproc;

    // 创建第一个实际的内核线程。
    int pid = kernel_thread(init_main, "Hello world!!", 0);
    if (pid <= 0)
    {
        panic("create init_main failed.\n");
    }

    initproc = find_proc(pid);
    set_proc_name(initproc, "init");

    assert(idleproc != NULL && idleproc->pid == 0);
    assert(initproc != NULL && initproc->pid == 1);
}

// LAB4 function3: idle loop and process context switching
void
cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

void
proc_run(struct proc_struct *proc)
{
    if (proc != current)
    {
        bool intr_flag;
        local_intr_save(intr_flag);
        {
            struct proc_struct *prev = current;
            current = proc;
            uintptr_t satp = ((uintptr_t)SATP_MODE_SV39 << 60) |
                             (proc->pgdir >> RISCV_PGSHIFT);
            write_csr(satp, satp);
            flush_tlb();
            switch_to(&prev->context, &proc->context);
        }
        local_intr_restore(intr_flag);
    }
}

// do_fork - create a new thread from the current one
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    int ret = -E_NO_FREE_PROC;
    struct proc_struct *proc;

    if (nr_process >= MAX_PROCESS)
    {
        goto fork_out;
    }
    ret = -E_NO_MEM;

    // 1. allocate a blank PCB
    if ((proc = alloc_proc()) == NULL)
    {
        goto fork_out;
    }
    proc->parent = current;

    // 2. allocate a kernel stack for the new thread
    if (setup_kstack(proc) != 0)
    {
        goto bad_fork_cleanup_proc;
    }

    // 3. 地址空间：内核线程共享，用户进程复制
    if (copy_mm(clone_flags, proc) != 0)
    {
        goto bad_fork_cleanup_kstack;
    }
    // 用户进程使用自己的页表；内核线程使用内核页表
    proc->pgdir = (proc->mm == NULL) ? boot_pgdir_pa : PADDR(proc->mm->pgdir);

    // 4. build the first-run context on the new kernel stack
    copy_thread(proc, stack, tf);

    // 5. add the PCB to the global list and hash table atomically
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        proc->pid = get_pid();
        hash_proc(proc);
        // 等待和回收需要同时登记父子关系。
        set_links(proc);
    }
    local_intr_restore(intr_flag);

    // 6. make it runnable, 7. return its pid
    wakeup_proc(proc);
    ret = proc->pid;

fork_out:
    return ret;

bad_fork_cleanup_kstack:
    put_kstack(proc);
bad_fork_cleanup_proc:
    kfree(proc);
    goto fork_out;
}

//lab5 function4 2413124
// do_yield - 主动让出 CPU，等待下一次调度
int do_yield(void)
{
    current->need_resched = 1;
    return 0;
}

// do_kill - 给目标进程设置退出标志，使其在合适时机结束
int do_kill(int pid)
{
    struct proc_struct *proc;
    if ((proc = find_proc(pid)) != NULL)
    {
        if (!(proc->flags & PF_EXITING))
        {
            proc->flags |= PF_EXITING;
            if (proc->wait_state & WT_INTERRUPTED)
            {
                wakeup_proc(proc);
            }
            return 0;
        }
        return -E_KILLED;
    }
    return -E_INVAL;
}

#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)

//lab5 function2 2411210
static int user_main(void *arg)
{
    //从编译进镜像的用户程序中取出目标二进制，然后调用 kernel_execve
#ifdef TEST
    KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    KERNEL_EXECVE(hello);
#endif
    panic("kernel_execve failed.\n");
}

// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}
