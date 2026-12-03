# 模块一
```text
[PROMPT]

任务：修改以下实际文件，实现用户态系统调用入口和分发：

1. kern/trap/trap.c：识别用户态 ecall，调整返回地址并转交分发器。
2. kern/syscall/syscall.c：实现系统调用分发及各 sys_* 处理函数。
3. user/libs/syscall.c：检查并修正用户态系统调用封装，使寄存器传参与内核约定一致。

操作要求：

- 必须直接修改项目中的实际文件，保留已有中断和异常处理逻辑。
- 只完成模块一；模块三、四未实现的进程管理功能不得伪装为已经完成。
- 保留模块一的 lab5 注释，并将其中 YOUR CODE 替换为 2411210。
- 可以添加模块内部的 static 辅助函数和必要的中文注释。
- 完成后进行编译和适当测试，区分已通过的测试与尚未实现的功能。

输出要求：说明异常入口、参数传递、调用号检查、返回值写回和依赖模块的状态。

[RELY]

- 用户态封装约定：a0 为系统调用号，a1 至 a5 为参数，返回值放在 a0。
- `current->tf` 指向当前系统调用对应的 trapframe。
- `CAUSE_USER_ECALL` 表示用户态 ecall 异常，ecall 指令长度为 4 字节。
- `libs/unistd.h` 定义 `SYS_exit`、`SYS_fork`、`SYS_wait`、
  `SYS_exec`、`SYS_yield`、`SYS_kill`、`SYS_getpid`、
  `SYS_putc` 和 `SYS_pgdir`。
- 可调用的进程接口包括 `do_exit`、`do_fork`、`do_wait`、
  `do_execve`、`do_yield` 和 `do_kill`；其实际完成状态以项目为准。
- `cputchar` 可输出字符；`user_mem_check`、`get_pte` 和当前
  `mm_struct` 可用于检查用户地址及页表权限。
- `E_INVAL` 和 `E_UNIMP` 分别表示参数无效和功能尚未实现。

[GUARANTEE]

必须实现或修改以下接口：

void exception_handler(struct trapframe *tf);
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);

可以添加仅供模块内部使用的 static 辅助函数。

[SPECIFICATION]

## exception_handler

Pre-Condition：
- `tf` 是有效的异常现场，记录异常原因及异常指令地址。

Post-Condition：
- 对用户态系统调用，将返回地址前移 4 字节并进入系统调用分发。
- 其他异常继续按照原有逻辑处理。

Requirements：
- 不能重复执行同一条 ecall。
- 不破坏已有中断和异常处理分支。

## syscall

Pre-Condition：
- `current` 和 `current->tf` 有效。

Post-Condition：
- 从 trapframe 中读取调用号及五个参数。
- 有效调用执行对应处理函数，并将返回值写入用户可见的 a0。
- 未登记、越界的调用号返回负的 `E_INVAL`，不能访问分发表边界以外的内存。

## sys_exit、sys_fork、sys_wait、sys_exec

Pre-Condition：
- 参数按照用户态 ABI 放在系统调用参数数组中。

Post-Condition：
- 按照对应接口调用进程管理层，并返回其结果。
- wait 和 exec 涉及的用户指针必须由进程管理层验证，不能直接信任。
- 用户地址空间复制尚未实现时，用户态 fork 明确返回 `-E_UNIMP`，
  不能进入只支持内核线程的旧复制路径。
- exec 成功后，返回用户态的现场必须是新程序的 trapframe。

## sys_yield、sys_kill

Post-Condition：
- 对应进程控制实现可用时转交给该实现。
- 对应实现尚不可用时返回 `-E_UNIMP`。

## sys_getpid、sys_putc、sys_pgdir

Post-Condition：
- getpid 返回当前进程 PID。
- putc 输出指定字符并返回成功。
- pgdir 输出当前用户地址空间中的有效用户映射。

## 用户态 syscall 封装

Post-Condition：
- 调用号和参数使用约定寄存器，返回值从 a0 获取。
- 参数数量不足时，其余寄存器参数明确置零。
- 不使用 64 位存储覆盖 32 位返回值变量。
```

# 模块二

```text
[PROMPT]

任务：修改 kern/process/proc.c，完成第一个用户程序的创建、加载、
用户态进入以及父进程等待回收。

操作要求：

- 必须修改项目中的实际文件，并保留已有调度、内存管理和异常返回框架。
- 实现模块二列出的进程初始化、ELF 加载和等待函数。
- 对用户输入的地址进行范围、权限和实际页映射检查。
- 保留模块二的 lab5 注释，并将其中 YOUR CODE 替换为 2411210。
- 模块三、四的完整实现不在本次任务范围内；必要的接口衔接应明确说明。
- 可以添加 static 辅助函数和中文注释。
- 进行全量编译、QEMU 启动及必要的边界测试，如实报告结果。

输出要求：说明从 init_main 到用户程序入口的执行链、ELF 加载失败时的
资源处理、父子进程等待关系和未完成的依赖。

[RELY]

- `proc_struct` 包含进程状态、PID、内核栈、trapframe、
  `mm`、`pgdir`、退出码、等待状态及父子进程关系。
- `set_links`、`remove_links`、`hash_proc`、`unhash_proc`、
  `wakeup_proc` 和 `schedule` 用于登记、等待和回收进程。
- `mm_create`、`mm_map`、`exit_mmap`、`mm_destroy`、
  `setup_pgdir`、`put_pgdir`、`pgdir_alloc_page`、
  `get_pte` 和 `user_mem_check` 用于管理或检查用户地址空间。
- `struct elfhdr`、`struct proghdr`、`ELF_MAGIC`、
  `ELF_PT_LOAD` 和 `ELF_PF_R/W/X` 定义 ELF 文件及程序段。
- `USERBASE`、`USERTOP`、`USTACKTOP` 和 `USTACKSIZE`
  定义用户地址范围和用户栈。
- `SSTATUS_SPP` 和 `SSTATUS_SPIE` 控制异常返回时的特权级和中断状态。
- `KERNEL_EXECVE` 可取得编入内核镜像的用户程序；`forkrets`
  可进入已有的 `__trapret` 和 `sret` 路径。
- 用户地址空间复制属于模块三；完整进程退出控制属于模块四。

[GUARANTEE]

必须实现或修改以下接口：

static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
static int init_main(void *arg);
int do_wait(int pid, int *code_store);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len,
              unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);

可以添加只在本模块使用的 static 辅助函数。

[SPECIFICATION]

## alloc_proc

Pre-Condition：
- 内核内存分配器已初始化。

Post-Condition：
- 成功时返回字段已初始化的进程控制块；失败时返回 NULL。
- 等待状态、退出码以及父子关系指针均处于确定的初始状态。

## kernel_thread

Pre-Condition：
- 线程入口和参数有效。

Post-Condition：
- 构造内核线程首次运行所需的 trapframe，并通过已有创建路径建立线程。
- 新线程首次返回时进入 S 态线程入口；创建失败时返回错误码。

## init_main 和 user_main

Post-Condition：
- init_main 创建启动用户程序的线程，并等待其子进程结束。
- user_main 选择编入镜像的 hello 程序并调用 kernel_execve。
- 初始化进程在收尾后保持存活，等待和回收过程中维护正确的父子关系。

## kernel_execve

Pre-Condition：
- 当前进程拥有可用于构造用户态执行现场的 trapframe。

Post-Condition：
- 加载失败时返回错误码。
- 加载成功时转入通用异常返回路径，通过 sret 开始执行用户程序；
  不能仅返回到原内核线程继续执行。

## do_execve

Pre-Condition：
- 进程名、程序内容和长度由调用者提供。

Post-Condition：
- 检查输入长度及地址；用户地址必须满足 VMA 权限和实际页映射要求。
- 用户传入的 ELF 内容在切换地址空间前复制到内核可访问的位置。
- 加载成功后更新进程名称和执行现场。
- 加载失败时返回错误，并释放本次临时分配的资源。

## load_icode

Pre-Condition：
- `binary` 指向内核可读取的 ELF 数据，`size` 为其实际长度。

Post-Condition：
- 检查 ELF 格式、架构、程序头边界、各段文件范围和用户虚拟地址范围。
- 根据程序段权限建立用户映射，复制文件内容，并将剩余内存清零。
- 建立用户栈，配置用户入口、用户栈指针和返回 U 态所需的状态位。
- 在新地址空间准备成功后再切换页表，并正确处理旧地址空间引用。
- 任一步失败时释放新地址空间中已分配的资源，不留下半完成映像。

## do_wait

Pre-Condition：
- 当前进程已登记父子关系。
- 若提供用户态退出码指针，必须检查其可写范围和实际页映射。

Post-Condition：
- pid 为 0 时等待任意子进程；pid 为正时等待指定子进程。
- 找到匹配的僵尸子进程时，返回退出码，移除进程关系及哈希项，
  并回收其内核栈和进程控制块。
- 没有匹配子进程时返回 `-E_BAD_PROC`；子进程仍在运行时睡眠并等待唤醒。
- 按地址空间引用计数处理需要回收的内存。

# 模块三

````
[PROMPT]

**任务**：修改 `kern/process/proc.c`、`kern/mm/vmm.c`、`kern/mm/pmm.c` 中模块三对应的位置，实现用户进程复制。

**操作要求**：在项目中修改实际文件，保留内核线程路径和已有函数；只在标记处补全，不修改测试和其他模块。

**输出要求**：以工程真实定义为准，完成后说明三条路径：内核线程、共享地址空间、普通 fork。

[RELY]

struct mm_struct（mmap_list/mmap_cache/pgdir/map_count/mm_count/mm_lock）、struct vma_struct；
mm_create、setup_pgdir、mm_count_inc/dec、lock_mm/unlock_mm、vma_create、insert_vma_struct；
get_pte、page_insert、alloc_page、page2kva、pte2page、copy_range、USER_ACCESS、PTSIZE；
CLONE_VM、boot_pgdir_pa、PADDR、KSTACKSIZE；list_prev、le2vma。

[GUARANTEE]

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);
```

[SPECIFICATION]

## copy_mm

**Pre-Condition**：current 是父进程，proc 是新建 PCB。

**Post-Condition**：内核线程 proc->mm=NULL；共享路径增加 oldmm 引用计数并复用；复制路径返回独立 mm，失败不残留半成品。

**Case 1**：current->mm == NULL → proc->mm = NULL。
**Case 2**：clone_flags & CLONE_VM → mm_count_inc(oldmm)，proc->mm = oldmm。
**Case 3**：普通 fork → mm_create、setup_pgdir、dup_mmap；成功 mm_count_inc；任一步失败回收 mm。

## dup_mmap

按 from 的 VMA 链表复制：为每个 VMA 建新 vma，插入 to，再调用 copy_range 复制该区间的页；失败返回 -E_NO_MEM。

## copy_range

对 [start,end) 每页：查 from 的页表项；无页表时跳过一段 PTSIZE；有效项则在 to 中建页表、分配新页、复制内容，并用原权限 page_insert。

## do_fork

在 lab4 七步基础上，copy_mm 成功后设置 proc->pgdir：有 mm 时取 PADDR(mm->pgdir)，否则用 boot_pgdir_pa。

**Requirements**：mm 引用计数、页表映射和 TLB 保持一致；失败路径不得泄漏页或页表。
````

# 模块四

````
[PROMPT]

**任务**：修改 `kern/process/proc.c` 中模块四标记处，实现 do_exit、do_yield、do_kill。

**操作要求**：保留已有进程创建/复制逻辑；不修改测试；只在标记处补全。

**输出要求**：说明进程退出的资源回收顺序、父子进程关系和唤醒条件。

[RELY]

current、idleproc、initproc、proc_list、proc_struct 的 parent/cptr/optr/yptr、state、exit_code、wait_state、flags；
PROC_ZOMBIE、PF_EXITING、WT_CHILD、WT_INTERRUPTED、E_KILLED、E_INVAL；
local_intr_save/restore、wakeup_proc、schedule、find_proc；
mm_count_dec、exit_mmap、put_pgdir、mm_destroy、boot_pgdir_pa、SATP_MODE_SV39、flush_tlb。

[GUARANTEE]

```c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

[SPECIFICATION]

## do_exit

**Pre-Condition**：current 不是 idleproc 或 initproc。

**Post-Condition**：mm 被释放，状态为 PROC_ZOMBIE，exit_code 记录错误码；父进程被唤醒；子进程过继给 initproc；不再返回用户态。

**Case 1**：有用户 mm → 先切 satp 到内核页表，再 exit_mmap/put_pgdir/mm_destroy。
**Case 2**：父进程在等待（SLEEPING + WT_CHILD）→ wakeup_proc。
**Case 3**：有子进程 → 逐个挂到 initproc 的 cptr 下，僵尸子进程唤醒 initproc。

**Requirements**：释放页目录前必须离开用户页表；临界区内完成进程树和唤醒操作。

## do_yield

设置 current->need_resched=1，返回 0，使调度器在 trap 返回时重新选择线程。

## do_kill

找到目标且未设置 PF_EXITING 时置位并返回 0；目标在可中断等待时唤醒；已退出返回 -E_KILLED；找不到返回 -E_INVAL。

---

# Challenge：Copy on Write (COW) 机制与 Dirty COW 模拟

````markdown
[PROMPT]

**任务**：修改以下实际文件并新增用户态测试程序，在 uCore 中实现 Copy-on-Write (COW) 写时复制机制、Dirty COW（CVE-2016-5195）竞态模拟与修复验证，以及完整的内核与用户态测试：

1. `kern/mm/mmu.h`：利用 RISC-V 页表项软件保留位定义 `PTE_COW` 标志位。
2. `kern/mm/pmm.c`：完善 `copy_range` 的共享映射路径，使可写/COW 页转为只读并标记 `PTE_COW`，父子进程共享同一物理页。
3. `kern/mm/vmm.h` 与 `kern/mm/vmm.c`：在 `dup_mmap` 中启用 COW 共享模式；声明并实现 `do_pgfault` 写时复制缺页处理；实现内核自检 `check_cow` 与 `check_dirty_cow` 并在 `check_vmm` 中调用。
4. `kern/trap/trap.c`：在 `exception_handler` 中接入缺页异常分发，调用 `do_pgfault` 处理合法的 COW 写缺页，无法处理时按特权级终止用户进程或触发内核 panic。
5. `kern/process/proc.c`：更新 `mapped_user_range`，当系统调用（如 `do_wait`）传入的可写用户缓冲区处于 COW 只读共享态时，在进入关中断临界区前先完成写时复制。
6. `user/cowtest.c`：新增用户态 COW 测试程序，验证基本写时复制隔离、多进程（父/子/孙三方）共享写入以及只读段写保护。

**操作要求**：
- 你必须在项目中修改实际文件，而不是仅展示代码。
- 保留已有的模块一至模块四逻辑和既有注释，仅在对应位置扩展 COW 相关实现与测试，不破坏原有 `fork`/`exec`/`wait`/`exit` 等基础功能。
- 可以添加仅供本模块内部使用的 `static` 辅助函数和必要的中文注释。
- 完成后编译并通过内核自检（`check_cow`、`check_dirty_cow`）与用户态测试（`cowtest`），确保无物理页泄漏。

**输出要求**：直接进行文件操作，严格依据下面 `[RELY]`、`[GUARANTEE]`、`[SPECIFICATION]` 中的真实工程定义完成实现，不得引入与工程不符的宏或接口。

[RELY]

// 宏定义（均来自工程真实头文件）
- 页与地址常量：`PGSIZE` (4096)、`PTSIZE`、`USER_ACCESS(start, end)`、`ROUNDDOWN(a, n)`。
- RISC-V PTE 标志位（`kern/mm/mmu.h`）：`PTE_V` (0x001)、`PTE_R` (0x002)、`PTE_W` (0x004)、`PTE_X` (0x008)、`PTE_U` (0x010)、`PTE_SOFT` (0x300)、`PTE_USER` (`PTE_R | PTE_W | PTE_X | PTE_U | PTE_V`，不含 `PTE_COW`)；新增 `PTE_COW` (0x100，使用软件保留位 bit 8)。
- VMA 权限与属性标志（`kern/mm/vmm.h`）：`VM_READ`、`VM_WRITE`、`VM_EXEC`、`VM_STACK`。
- 缺页异常原因码：`CAUSE_FETCH_PAGE_FAULT`、`CAUSE_LOAD_PAGE_FAULT`、`CAUSE_STORE_PAGE_FAULT`。
- 错误码：`E_INVAL`、`E_NO_MEM`、`E_KILLED`。

// 数据结构与全局变量
- `struct mm_struct`（含 `mmap_list`、`pgdir`、`mm_lock` 等）、`struct vma_struct`（含 `vm_start`、`vm_end`、`vm_flags`）、`struct Page`、`struct trapframe`（含 `cause`、`tval`、`epc` 等）。
- 全局变量：`current`、`pgfault_num`、`boot_pgdir_va`。

// 可用函数
- 页表与物理页管理：`get_pte`、`page_insert`、`alloc_page`、`free_page`、`page2kva`、`pte2page`、`kva2page`、`page_ref`、`page_ref_inc`、`page_ref_dec`、`nr_free_pages`。
- 虚拟内存管理：`mm_create`、`mm_destroy`、`mm_map`、`exit_mmap`、`find_vma`、`lock_mm`、`unlock_mm`、`user_mem_check`、`pgdir_alloc_page`。
- 异常与进程控制：`trap_in_kernel`、`print_trapframe`、`do_exit`、`panic`、`cprintf`。

[GUARANTEE]

必须实现或修改的主要接口：

```c
// kern/mm/mmu.h
#define PTE_COW 0x100

// kern/mm/pmm.c
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);

// kern/mm/vmm.h & kern/mm/vmm.c
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr);

// kern/trap/trap.c
void exception_handler(struct trapframe *tf);

// kern/process/proc.c
static bool mapped_user_range(struct mm_struct *mm, uintptr_t addr, size_t len, bool write);
```

内核自检与用户态测试：
- 在 `kern/mm/vmm.c` 中新增 `static void check_cow(void)` 与 `static void check_dirty_cow(void)`，并在 `check_vmm()` 中调用。
- 新增 `user/cowtest.c`，包含基本 COW 隔离、三方共享 COW 与只读段写保护三类用户态测试。

你可以根据需要添加：
- 仅在单文件内部使用的 `static` 辅助函数（如 `alloc_test_mm`、`free_test_mm`）。
- 必要的中文说明注释。

[SPECIFICATION]

## copy_range
**Pre-Condition**：
- `start` 与 `end` 均按 `PGSIZE` 对齐，且 `[start, end)` 位于合法用户地址空间内。
- `from` 与 `to` 为有效的页目录指针。

**Post-Condition**：
- `[start, end)` 内所有在 `from` 中有效的页面均在 `to` 中建立映射；若中间级页表不存在，按 `PTSIZE` 跳过空洞区间。

  **Case 1（`share == true`，COW 共享路径）**：
  - 当源页表项具有 `PTE_W` 或已带有 `PTE_COW` 时，清除 `PTE_W` 并置位 `PTE_COW`，同步更新父进程页表映射（触发 TLB 刷新），再以相同权限将同一物理页插入子进程页表，使物理页引用计数增加。
  - 当源页为本身只读且非 COW 的页面（如 `.text`/`.rodata`）时，保持无 `PTE_W` 且不附加 `PTE_COW`，直接共享映射给子进程。

  **Case 2（`share == false`，传统深拷贝路径）**：
  - 保留原有逐页分配新物理页、拷贝页内容并按原权限映射到子进程的逻辑；分配或映射失败时释放新页并返回错误码。

**Requirements**：
- 页表权限修改必须通过 `page_insert` 完成，以保证物理页引用计数与 TLB 一致性。

## dup_mmap
**Pre-Condition**：
- `to` 和 `from` 均为有效的 `mm_struct` 指针。

**Post-Condition**：
- 复制 `from` 的全部 VMA 到 `to`，并以 `share = 1` 调用 `copy_range` 启用 COW 共享映射；任一步失败返回 `-E_NO_MEM`。

## do_pgfault
**Pre-Condition**：
- `mm` 为当前或目标进程的地址空间，`error_code` 为异常原因码，`addr` 为触发缺页的虚拟地址。

**Post-Condition**：
- 仅对合法的 COW 写缺页完成物理页私有化并恢复写权限，递增 `pgfault_num` 并返回 0；其余非法访问均返回负错误码且不修改页表。

  **Case 1（非法访问或非写缺页）**：
  - 若 `mm == NULL`、`error_code != CAUSE_STORE_PAGE_FAULT`、未命中任何 VMA、目标 VMA 不具备 `VM_WRITE`，或访问落入 `VM_STACK` 的最低保护页（`addr < vma->vm_start + PGSIZE`），直接返回 `-E_INVAL`。

  **Case 2（并发路径已恢复写权限）**：
  - 在持有 `mm_lock` 后重新检查页表项；若页表项无效返回 `-E_INVAL`；若已具备 `PTE_W` 说明已被并发路径处理完毕，直接解锁返回 0。

  **Case 3（非 COW 只读页写入）**：
  - 若页表项不具备 `PTE_COW`（例如只读代码段或只读数据段），拒绝写入并解锁返回 `-E_INVAL`。

  **Case 4（共享 COW 页写入，`page_ref(page) > 1`）**：
  - 分配新物理页（不足则返回 `-E_NO_MEM`），将原页内容完整复制到新页，清除 `PTE_COW` 并恢复 `PTE_W` 后映射到当前进程页表；原共享页引用计数自动减 1。

  **Case 5（独占 COW 页原地升级，`page_ref(page) == 1`）**：
  - 物理页仅剩当前进程持有时，无需分配新页，直接原地清除 `PTE_COW`、恢复 `PTE_W` 并更新页表与 TLB。

**Requirements**：
- 页表检查、引用计数判断与页表更新必须在 `lock_mm(mm)` / `unlock_mm(mm)` 临界区内完成，确保原子性与并发安全。

## exception_handler
**Pre-Condition**：
- `tf` 为有效的异常现场，记录了 `cause` 与 `tval`。

**Post-Condition**：
- 遇到 `CAUSE_FETCH_PAGE_FAULT`、`CAUSE_LOAD_PAGE_FAULT`、`CAUSE_STORE_PAGE_FAULT` 时，若 `current != NULL && current->mm != NULL` 且 `do_pgfault(current->mm, tf->cause, tf->tval) == 0`，正常返回继续执行原指令。
- 若缺页处理失败：来自内核态则打印现场并 `panic`；来自用户态则打印缺页地址与原因码，并调用 `do_exit(-E_KILLED)` 终止进程。

## mapped_user_range
**Pre-Condition**：
- 在内核代表用户进程读写用户指针参数（如 `do_wait` 写回退出码）之前调用，此时尚未进入关中断临界区。

**Post-Condition**：
- 检查 `[addr, addr + len)` 落在合法 VMA 且对应页已映射为用户页；若 `write` 为真且目标页无 `PTE_W` 但带有 `PTE_COW`，主动调用 `do_pgfault(mm, CAUSE_STORE_PAGE_FAULT, p)` 完成写时复制；失败返回 0，全部通过返回 1。

**Requirements**：
- 避免内核在关中断临界区内写入用户态 COW 只读页时触发嵌套缺页异常。

## check_cow 与 check_dirty_cow
**Pre-Condition**：
- 物理内存管理与虚拟内存管理已完成初始化，在 `check_vmm()` 中执行。

**Post-Condition**：
- `check_cow` 验证 COW 有限状态机的全部关键转换：可写页经 `dup_mmap` 转为只读共享 + `PTE_COW`、只读页不带 `PTE_COW`、子进程写入（`ref == 2`）触发复制拷贝、父进程写入（`ref == 1`）触发原地升级、非法写只读页与读缺页均返回 `-E_INVAL`，退出后空闲页数完全恢复。
- `check_dirty_cow` 模拟 CVE-2016-5195 竞态窗口（强制 COW 丢弃写校验标志后，并发 `madvise` 回退为共享只读底层页导致写穿），并验证加 `mm_lock` 且重试路径保持写权限与独占所有权校验的修复方案可保护底层只读页不被篡改，退出后空闲页数完全恢复。

## user/cowtest.c
**Post-Condition**：
- 依次验证：父子进程对 `.data`、`.bss` 与用户栈写入的数据隔离及 `ref == 1` 原地升级；父/子/孙三进程共享同一页依次写入的引用计数递减（3 → 2 → 1）与数据隔离；子进程尝试写入 `.rodata` 只读常量时被缺页异常杀死且父进程原值完好。全部通过后输出 `cowtest pass.`。
````
