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
````
```