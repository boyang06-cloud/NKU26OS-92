# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 5: 用户进程管理 |
| **小组成员** | 2410550杨博 2411210王禹博 2413124梁昊 |
| **完成日期** | 2026.12.3 |

### 小组分工

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2411210-王禹博 | 模块一：用户态系统调用；模块二：创建并加载第一个用户进程 |
| 2413124-梁昊 | 模块三：复制用户进程；模块四：进程退出、让出与终止；基础集成测试与验证 |
| 2410550-杨博 | Challenge 1（Copy on Write 机制与 Dirty COW 模拟）、Challenge 2（用户程序预加载分析）、实验整体逻辑与总结整理 |

**实验报告分工：**
- **2411210-王禹博**：负责撰写功能模块一、模块二的模块说明、提示词与迭代验证记录。
- **2413124-梁昊**：负责撰写功能模块三、模块四的模块说明、提示词、迭代记录及基础集成测试截图与问题排查。
- **2410550-杨博**：负责撰写实验目的、实验整体逻辑分析、Challenge 1 与 Challenge 2 全部设计与测试分析，以及实验总结与收获。

---

## 一、实验目的

本实验的主要目的是：

1. 理解 RISC-V 用户态（U-mode）与内核态（S-mode）的特权级隔离机制，掌握双栈切换（`sscratch` 约定）与系统调用（`ecall` / `sret`）的完整交互闭环。
2. 掌握用户进程的完整生命周期管理，包括 ELF 程序解析与加载、首次从内核态进入用户态、`fork` 进程复制、`wait` 父子同步回收以及 `exit` / `yield` / `kill` 控制流转。
3. 在虚拟内存管理基础上实现 **Copy-on-Write（COW，写时复制）** 优化机制，深入理解页表权限控制、缺页异常分发与并发竞态漏洞（Dirty COW）的成因及防护方法。

---

## 二、实验环境

你们使用的 AI 工具

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2411210-王禹博 | Codex | GPT-6 | |
| 2413124-梁昊 | Claude Code（VS Code 扩展） | Claude | |
| 2410550-杨博 | Antigravity | Gemini-4 | |

**说明：**
- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 3.1 本章节的逻辑主线

Lab 5 围绕**用户进程管理**这一核心主题展开，旨在将 uCore 从前四个实验的“纯内核态（S-mode）多内核线程系统”推进到**能够运行、隔离并管理用户态（U-mode）程序的完整操作系统内核**。

整章解决四个层层递进的核心问题：
1. **如何跨越特权级边界**：用户程序权限受限，无法直接访问硬件或内核资源，需要通过 `ecall` 触发异常、借助 `sscratch` 完成用户栈与内核栈的双向切换，再经统一的系统调用分发器获得内核服务。
2. **如何完成“第一次 S→U 切换”**：系统启动时全在内核态运行，必须通过 `init_main → user_main → kernel_execve → do_execve / load_icode` 解析 ELF、构建用户页表与用户栈，并构造 `trapframe` 借用 `__trapret → sret` 路径首次进入用户态。
3. **如何高效复制进程**：通过 `do_fork → copy_mm → dup_mmap → copy_range` 复制父进程的 PCB、上下文与用户地址空间，并进一步通过 Challenge 的 **Copy-on-Write（COW）** 机制将 `fork` 时的物理页深拷贝延迟到真正写入触发缺页异常时完成。
4. **如何形成生命周期闭环**：通过 `do_exit`、`do_wait`、`do_yield` 和 `do_kill` 协作，完成进程主动让出、强制终止、僵尸态标记、孤儿进程过继给 `initproc` 以及父进程最终回收内核栈与 PCB 的完整收尾。

### 3.2 功能的逐步实现

本实验严格按照依赖关系分阶段推进：

1. **首先实现模块一（用户态系统调用功能）** → 系统调用是用户程序与内核通信的唯一桥梁（包括打印字符 `sys_putc`、进程退出 `sys_exit` 等），只有先打通 `ecall → trap → syscall → sret` 链路，后续用户程序才能在用户态产生可观测输出并请求内核服务。
2. **接着实现模块二（创建并加载第一个用户进程）** → 有了系统调用入口后，需要解决“如何把 ELF 用户程序装入内存并第一次切入用户态”的问题；同时完善 `alloc_proc` 的进程树字段与 `do_wait` 回收逻辑，让 `initproc` 能托底启动并等待首个用户进程结束。
3. **然后实现模块三（复制用户进程功能）** → 在能够运行单个用户进程后，通过 `do_fork`、`copy_mm`、`dup_mmap`、`copy_range` 实现多用户进程的繁衍与独立地址空间隔离。
4. **再完成模块四（进程退出、让出与终止）** → 补齐 `do_exit`、`do_yield`、`do_kill`，使进程释放用户内存、切换僵尸态、过继子进程并与 `do_wait` 严密配合，构成“创建—运行—复制—调度—退出—回收”的完整闭环。
5. **最后完成扩展 Challenge（COW 机制与预加载分析）** → 在基础 `fork` 跑通后，将 `copy_range` 升级为写时复制共享模式并接入 `do_pgfault` 缺页处理与 `Dirty COW` 并发安全验证，同时梳理用户程序静态链接嵌入内核镜像的预加载机制。

---

## 四、实验内容与实现

### 功能模块一：用户态系统调用功能

**负责人：** 2411210-王禹博

#### 模块功能描述

**需要实现或修改的主要函数：**

```c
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
```

**功能说明：**

本模块建立用户程序请求内核服务的入口。用户程序将系统调用号放入 `a0`，将参数放入 `a1` 至 `a5`，然后执行 `ecall`。异常处理程序识别用户态系统调用，将返回地址前移，并调用内核系统调用分发器。分发器检查调用号，从当前进程的 trapframe 中提取参数，调用对应处理函数，再将结果写回 `a0`。

各系统调用处理函数将请求转交给进程管理函数，或者执行输出字符、获取进程号和查看用户页表等操作。涉及用户地址的请求由对应进程管理函数检查地址范围和页表权限。

由于模块三、四尚未完成，当前用户态 `fork` 返回 `-E_UNIMP`；`do_yield` 和 `do_kill` 尚不存在时，相应系统调用也返回 `-E_UNIMP`。这些返回值表示功能尚未接入，不能视为完整的进程控制实现。

#### 最终提示词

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

#### 实现迭代过程

##### 第一次迭代：实现系统调用入口

根据系统调用约定，完成 `exception_handler`、`syscall` 和各 `sys_*` 处理函数：

1. 在 `exception_handler` 中识别用户态 `ecall`，将异常返回地址前移 4 字节后调用系统调用分发器。
2. 在 `syscall` 中从当前进程的 trapframe 读取调用号和参数，检查调用号后执行对应处理函数，并将结果写回 `a0`。
3. 为进程管理、字符输出、获取 PID 和页表查看提供对应入口。
4. 对尚未由模块三、四提供的功能，返回 `-E_UNIMP`，避免将其误认为已经实现。

**遇到的问题：**

- 首次编译链接时发现，框架声明了 `print_pgdir`，但没有提供对应定义，导致链接失败。
- 检查用户态系统调用封装时发现，原代码使用 64 位存储指令写入 32 位返回值变量，可能覆盖相邻栈数据；可变参数读取方式也可能读取调用者未传入的参数。

##### 第二次迭代：修正页表查看与用户态参数传递

针对第一次迭代发现的问题，调整模块实现：

1. 在系统调用模块中补充用户页表遍历辅助函数，输出当前用户地址空间中的有效映射，解决 `print_pgdir` 缺少定义造成的链接问题。
2. 修改用户态系统调用封装，明确使用 `a0` 保存调用号、`a1` 至 `a5` 保存参数，并为未使用的参数传入零。
3. 从 `a0` 获取返回值，避免使用 64 位存储指令覆盖 32 位变量附近的栈空间。

**验证结果：**

- 全量交叉编译通过。
- 在临时副本中检查了 `getpid`、异常返回地址前移，以及未登记和越界的系统调用号。
- QEMU 中用户程序成功通过系统调用输出字符和 PID。
- 用户态 `fork`、`yield` 和 `kill` 仍依赖模块三、四，尚未完成完整功能验证。

---

### 功能模块二：创建并加载第一个用户进程

**负责人：** 2411210-王禹博

#### 模块功能描述

**需要实现或修改的主要函数：**

```c
static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
static int init_main(void *arg);
int do_wait(int pid, int *code_store);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len,
              unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);
```

**功能说明：**

本模块将已有内核线程启动流程扩展到第一个用户程序：

1. `alloc_proc` 初始化进程控制块，包括等待状态、退出码和父子关系指针。
2. `init_main` 创建用于启动用户程序的内核线程，并等待其退出。
3. `user_main` 选择编入内核镜像的 `hello` 用户程序，调用 `kernel_execve`。
4. `do_execve` 检查程序名和 ELF 数据，并处理用户态传入的地址。
5. `load_icode` 创建地址空间，检查 ELF 头和程序段，将代码和数据复制到物理页，建立用户栈，并设置用户态 trapframe。
6. `kernel_execve` 通过已有的异常返回路径进入用户态。
7. `do_wait` 等待指定子进程或任意子进程，回收僵尸进程及其资源。

为了使等待逻辑能够找到子进程，本模块同时将已有进程创建路径中的进程登记改为使用 `set_links`，登记父子关系。用户进程复制仍属于模块三，完整的退出和进程控制仍属于模块四。

#### 最终提示词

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
```

#### 实现迭代过程

##### 第一次迭代

完成 ELF 检查和加载、用户栈建立、trapframe 设置，以及 `init_main → user_main → kernel_execve` 启动链。进程等待使用父子关系链表查找子进程，因此同步调整已有创建路径中的关系登记。

**关键实现：**

- ELF 的可加载段按权限映射到用户地址空间，文件数据复制到物理页，未被文件覆盖的部分清零。
- 新地址空间建立完成后才切换页表；加载失败时清理新分配的资源。
- 用户栈保留最低页作为保护页，其余栈页预先映射。
- `kernel_execve` 在加载成功后进入 `forkrets → __trapret → sret`，使 CPU 开始执行用户程序。
- `do_wait` 等待并回收僵尸子进程；当前阶段的退出资源清理仍与后续模块四衔接。

##### 验证结果

全量编译后启动 QEMU，实际观察到：

```text
kernel_execve: pid = 2, name = "hello".
Hello world!!.
I am process 2.
hello pass.
init: all child processes have exited.
```

临时副本中的边界检查还验证了非法 ELF 和非法等待参数。模块三、四完成后，已补充用户进程复制和完整退出控制的测试结果。

### 功能模块三：复制用户进程功能

**负责人：** 2413124-梁昊

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf); // kern/process/proc.c
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);       // kern/process/proc.c
int dup_mmap(struct mm_struct *to, struct mm_struct *from);               // kern/mm/vmm.c
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share); // kern/mm/pmm.c
```

**功能说明：**

本模块把父进程的执行环境复制成子进程：子进程拥有自己的 PCB、内核栈、trapframe 和用户地址空间映像。

- `do_fork` 是总入口，负责组合 PCB、内核栈、PID、进程树关系和调度上下文，并为用户进程设置自己的页表根。
- `copy_mm` 在 lab4 的基础上扩展：内核线程仍共享内核地址空间；`CLONE_VM` 只增加引用计数；普通 fork 新建 `mm_struct`、复制父进程的 VMA 和页内容。
- `dup_mmap` 按 VMA 粒度复制合法虚拟内存区间，保持区间顺序和权限。
- `copy_range` 按页复制内容并建立新的页表映射。

#### 最终提示词

````markdown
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

**Post-Condition**：内核线程 proc->mm=NULL；共享路径增加 oldmm 引用计数并复用；复制路径返回一个独立的 mm，失败返回负错误码且不残留半成品。

**Case 1**：current->mm == NULL → proc->mm = NULL。
**Case 2**：clone_flags & CLONE_VM → mm_count_inc(oldmm)，proc->mm = oldmm。
**Case 3**：普通 fork → mm_create、setup_pgdir、dup_mmap；成功 mm_count_inc；任一步失败回收 mm。

## dup_mmap

按 from 的 VMA 链表逆序复制：为每个 VMA 建新 vma，插入 to，再调用 copy_range 复制该区间的页；失败返回 -E_NO_MEM。

## copy_range

对 [start,end) 每页：查 from 的页表项；无页表时跳过一段 PTSIZE；有效项则在 to 中建页表、分配新页、复制内容，并用原权限 page_insert。

## do_fork

在 lab4 七步基础上，copy_mm 成功后设置 proc->pgdir：有 mm 时取 PADDR(mm->pgdir)，否则用 boot_pgdir_pa。

**Requirements**：mm 的引用计数、页表映射和 TLB 保持一致；失败路径不得泄漏页或页表。
````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

- 沿用 lab4 的 `copy_mm`（断言 `current->mm == NULL`），用户进程执行 fork 时直接触发断言，forktest 无法创建子进程。
- `do_fork` 没有为新进程设置 `pgdir`，子进程仍使用内核页表，第一次被调度后访问用户地址空间会缺页。

**问题解决策略：**

- 在 [SPECIFICATION] 中明确写出 copy_mm 的三条分支：内核线程、共享 mm、复制 mm，并要求失败时回收新建的 mm。
- 在 do_fork 的规格中补充“copy_mm 成功后根据 proc->mm 设置 pgdir”。

##### 第二次迭代

**遇到的问题：**

- `copy_range` 在源页表项无效或中间页表不存在时没有跳过整段，导致遍历效率低并可能重复判断。
- dup_mmap 失败后，已经复制到一半的 VMA 和页没有回收。

**问题解决策略：**

- 明确 copy_range 在 `get_pte(from,…) == NULL` 时按 PTSIZE 跳过，并只在有效页表项上分配新页。
- 在 copy_mm 的失败路径中依次调用 exit_mmap、put_pgdir、mm_destroy。

**最终结果：**

- 编译通过；`forktest` 创建并回收 32 个子进程，输出 `forktest pass.`。
- `exit`、`badarg`、`yield` 等依赖 fork 与地址空间复制的程序均通过。

### 功能模块四：其余系统调用功能

**负责人：** 2413124-梁昊

#### 模块功能描述

**要求实现的函数：**

```c
int do_exit(int error_code);  // kern/process/proc.c
int do_yield(void);           // kern/process/proc.c
int do_kill(int pid);         // kern/process/proc.c
```

**功能说明：**

- `do_exit` 释放当前进程的用户地址空间，把进程转为 `PROC_ZOMBIE`，唤醒等待的父进程，并把子进程过继给 initproc，最后调用 schedule 让出 CPU。
- `do_yield` 把当前进程标记为需要重新调度。
- `do_kill` 给目标进程设置 `PF_EXITING`；目标在下一次 trap 返回用户态时进入 do_exit。

#### 最终提示词

````markdown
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

**Post-Condition**：当前进程的 mm 被释放，状态为 PROC_ZOMBIE，exit_code 记录错误码；父进程被唤醒；子进程过继给 initproc；当前进程不再返回用户态。

**Case 1**：有用户 mm → 先切 satp 到内核页表，再 exit_mmap/put_pgdir/mm_destroy。
**Case 2**：父进程在等待（SLEEPING + WT_CHILD）→ wakeup_proc。
**Case 3**：有子进程 → 逐个挂到 initproc 的 cptr 下，僵尸子进程唤醒 initproc。

**Requirements**：释放页目录前必须离开用户页表；临界区内完成进程树和唤醒操作。

## do_yield

设置 current->need_resched=1，返回 0，使调度器在 trap 返回时重新选择线程。

## do_kill

找到目标进程且未设置 PF_EXITING 时置位并返回 0；目标在可中断等待时唤醒；已退出返回 -E_KILLED；找不到返回 -E_INVAL。
````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

- 初版 do_exit 只设置僵尸态并唤醒父进程，没有释放用户地址空间，forktest/exit 反复运行后内存耗尽。
- 释放 mm 时 satp 仍指向即将释放的页目录，存在访问已释放页表的风险。

**问题解决策略：**

- 在规格中明确“先切回内核页表，再释放 mm 和页目录”。
- 要求 do_exit 把自己的 mm 置空，避免父进程 do_wait 回收时重复释放。

##### 第二次迭代

**遇到的问题：**

- 父进程可能已经处于 RUNNABLE，直接 wakeup_proc 会触发状态断言。
- 僵尸子进程过继给 initproc 后没有唤醒 initproc，导致无人回收。

**问题解决策略：**

- 唤醒条件改为“父进程处于 SLEEPING 且 wait_state 为 WT_CHILD”。
- 过继僵尸子进程时，若 initproc 正在等待则唤醒它。

**最终结果：**

- `exit` 中子进程退出、父进程 waitpid 成功，输出 `exit pass.`。
- `spin` 中父进程 kill 自旋子进程后 wait 成功，输出 `spin may pass.`。
- 注入测试输出 `[Test Process Control] PASS`。

---

### Challenge 1：实现 Copy on Write（COW）机制与 Dirty COW 模拟

**负责人：** 2410550-杨博

#### 1. 设计目标与涉及接口

传统 `fork()` 在 `copy_range()` 中会立刻为父进程的每一个用户物理页分配新页并逐页拷贝，既耗费时间又浪费物理内存（尤其在 `fork` 后紧接着 `exec` 的常见场景下，拷贝的页面根本不会被使用）。本 Challenge 在 uCore 中实现了完整的 **Copy-on-Write（写时复制）** 机制，并针对著名的 Linux 内核竞态漏洞 **Dirty COW（CVE-2016-5195）** 进行了模拟复现与修复验证。

**涉及修改/新增的文件与核心接口：**

```c
// kern/mm/mmu.h：利用 RISC-V PTE 软件保留位 bit 8 定义 COW 标志
#define PTE_COW 0x100

// kern/mm/pmm.c：share == 1 时共享物理页并将可写页降级为只读 + PTE_COW
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);

// kern/mm/vmm.h & kern/mm/vmm.c：启用 share = 1、实现写时复制缺页处理与内核自检
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr);
static void check_cow(void);
static void check_dirty_cow(void);

// kern/trap/trap.c：缺页异常分发到 do_pgfault
void exception_handler(struct trapframe *tf);

// kern/process/proc.c：内核写用户缓冲区前预触发 COW
static bool mapped_user_range(struct mm_struct *mm, uintptr_t addr, size_t len, bool write);

// user/cowtest.c：用户态 COW 隔离、三方共享写与只读段写保护测试
```

#### 2. COW 有限状态机（FSM）设计

每个用户虚拟页在生命周期中由**VMA 权限（`VM_WRITE`）** 、 **页表项标志（`PTE_V` / `PTE_W` / `PTE_COW`）** 以及 **物理页引用计数（`page_ref`）** 共同决定其状态：

| 状态 | 关键标志与引用计数 | 含义 |
| :--- | :--- | :--- |
| `PRIVATE_RW` | `VM_WRITE=1, PTE_W=1, PTE_COW=0, ref=1` | 独占可写页，读写均直接命中硬件，不触发缺页 |
| `SHARED_RO_CONST` | `VM_WRITE=0, PTE_W=0, PTE_COW=0, ref>=1` | 天然只读页（如 `.text` / `.rodata`），`fork` 后直接共享且**绝不**附加 `PTE_COW` |
| `SHARED_COW_MULTI` | `VM_WRITE=1, PTE_W=0, PTE_COW=1, ref>1` | 多进程共享的 COW 只读页，读直接命中，写触发 `CAUSE_STORE_PAGE_FAULT` |
| `SHARED_COW_LAST` | `VM_WRITE=1, PTE_W=0, PTE_COW=1, ref=1` | 其余共享进程均已复制或退出，仅剩当前进程持有的 COW 页 |
| `FAULT_KILLED` | 非法写只读页 / 越界 / 保护页写入 | `do_pgfault` 返回 `-E_INVAL`，用户态触发 `do_exit(-E_KILLED)` |

**状态转换图：**

```mermaid
stateDiagram-v2
    [*] --> PRIVATE_RW: load_icode 加载可写段/用户栈
    [*] --> SHARED_RO_CONST: load_icode 加载只读段(.text/.rodata)

    PRIVATE_RW --> SHARED_COW_MULTI: fork() / copy_range(share=1)\n清 PTE_W, 置 PTE_COW, ref++
    SHARED_COW_MULTI --> SHARED_COW_MULTI: 再次 fork() (ref++)
    SHARED_COW_MULTI --> SHARED_COW_LAST: 其他共享进程写入复制或退出 (ref 降至 1)

    SHARED_COW_MULTI --> PRIVATE_RW: 写缺页 do_pgfault (ref > 1)\n分配新页拷贝, 置 PTE_W 清 PTE_COW, 原页 ref--
    SHARED_COW_LAST --> PRIVATE_RW: 写缺页 do_pgfault (ref == 1)\n原地置 PTE_W 清 PTE_COW, 零拷贝升级

    SHARED_RO_CONST --> SHARED_RO_CONST: fork() 直接共享 (无 PTE_COW, ref++)
    SHARED_RO_CONST --> FAULT_KILLED: 写入触发 Store Page Fault\ndo_pgfault 拒绝 (-E_INVAL) -> do_exit(-E_KILLED)

    PRIVATE_RW --> [*]: do_exit / exit_mmap 释放
    SHARED_COW_LAST --> [*]: do_exit / exit_mmap 释放
    SHARED_RO_CONST --> [*]: do_exit / exit_mmap 释放
```

#### 3. 核心实现要点

1. **利用 RISC-V 软件保留位标记 COW**：在 `kern/mm/mmu.h` 中定义 `PTE_COW = 0x100`（位于 `PTE_SOFT` 区域 bit 8），不影响硬件页表遍历；同时 `PTE_USER` 不包含 `PTE_COW`，恢复写权限时直接 `(*ptep & PTE_USER) | PTE_W` 即可同步清零 `PTE_COW`。
2. **`fork` 阶段的共享降级**：`dup_mmap` 将 `share` 置为 `1` 调用 `copy_range`。若源页具备 `PTE_W` 或已带 `PTE_COW`，则清除 `PTE_W`、置位 `PTE_COW`，并通过 `page_insert` 更新父、子双方的页表项（同时递增物理页引用计数并刷新 TLB）；对原本只读的 `.text`/`.rodata` 页面保持无 `PTE_COW` 直接共享。
3. **写缺页处理 `do_pgfault`**：
   - 先做合法性校验：必须为 `CAUSE_STORE_PAGE_FAULT`、命中合法 VMA、具备 `VM_WRITE` 且不落入用户栈保护页（`addr < vma->vm_start + PGSIZE`）。
   - 进入 `lock_mm(mm)` 临界区后重新检查 PTE：若已被并发路径恢复 `PTE_W` 直接返回 `0`；若无 `PTE_COW` 则拒绝写入返回 `-E_INVAL`。
   - 若 `page_ref(page) > 1`，分配新页、拷贝 4KB 内容并映射为可写（`page_insert` 会自动将旧页引用计数减 1）；若 `page_ref(page) == 1`，直接原地恢复 `PTE_W` 并清除 `PTE_COW`，避免无谓的内存分配与拷贝。
4. **内核态写用户参数的 COW 衔接（`mapped_user_range`）**：`do_wait` 在写回退出码 `*code_store = child->exit_code` 时处于关中断临界区内。若 `fork` 后父进程的用户栈页尚未被写入而处于 COW 只读共享态，直接在关中断区写入会触发内核态缺页异常。因此在 `mapped_user_range` 中，若检查到可写目标页无 `PTE_W` 但带 `PTE_COW`，会在进入关中断临界区前先主动调用 `do_pgfault` 完成写时复制。

#### 4. Dirty COW（CVE-2016-5195）漏洞原理与 uCore 模拟修复

- **漏洞成因**：Linux 早期内核在 `get_user_pages()`（例如通过 `/proc/self/mem` 或 `ptrace` 强制写入只读私有映射 `MAP_PRIVATE`）中，存在**非原子的“检查—强制 COW—重试”窗口**：
  1. 线程 A 首次尝试以 `FOLL_WRITE` 获取只读映射页失败，触发一次强制 COW，生成私有副本；
  2. 为避免下一次循环因 VMA 仍无 `VM_WRITE` 陷入死循环，内核**清除了 `FOLL_WRITE` 标志**并释放锁准备重试；
  3. 就在这个竞态窗口内，线程 B 并发执行 `madvise(MADV_DONTNEED)` 丢弃了刚刚建立的私有副本；
  4. 线程 A 重试查页表时，因已丢弃 `FOLL_WRITE`，内核直接重新映射回**共享只读底层文件页（page cache）**并将其返回给写操作，导致无特权用户直接“写穿”只读文件（如 `/etc/passwd`）。
- **uCore 中的模拟复现与修复验证（`check_dirty_cow()`）**：
  - **复现阶段**：构造一个由页缓存持有的只读共享底层页 `backing_page`（内容为 `"ROOT:ORIGINAL"`，`ref == 2`），映射到 `VM_READ` 的 `ro_va`。模拟漏洞路径完成强制 COW 后清除 `vuln_follow_write`，在无锁窗口内将映射回退为只读 `backing_page`，重试路径因不再校验 `PTE_W`/`VM_WRITE` 而直接将 `"HACKED_BY_COW"` 写入了 `backing_page`。
  - **修复验证**：恢复底层页内容后，在持有 `lock_mm(mm)` 的临界区内执行重试检查，**绝不降级写校验语义**，严格要求同时满足 `(vma->vm_flags & VM_WRITE) && (*ptep & PTE_W) && page_ref(cur) == 1`（对应 Linux 引入 `FOLL_COW` 标志并保持 `FOLL_WRITE` 校验的核心思路），成功阻止对只读共享底层页的非法写入，且结束后物理页计数完全回收。

#### 5. 最终提示词

与 [prompt.md](./prompt.md) 中一致，如下所示：

`````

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
`````

#### 6. 实现迭代与测试验证

- **迭代 1**：定义 `PTE_COW`、完成 `copy_range(share=1)` 与 `do_pgfault` 核心路径，并接入 `exception_handler`。测试 `fork` 后父进程执行 `waitpid(pid, &code)` 时发现，由于 `code` 位于父进程用户栈上，刚 `fork` 完栈页处于 COW 只读状态，`mapped_user_range` 校验 `PTE_W` 失败返回 `-E_INVAL`。
- **迭代 2**：在 `kern/process/proc.c` 的 `mapped_user_range` 中补充 COW 预触发逻辑——检测到写目标页无 `PTE_W` 但带有 `PTE_COW` 时，先调用 `do_pgfault` 完成写时复制；同时在 `do_pgfault` 中补充栈保护页检查和 `lock_mm`/`unlock_mm` 锁保护，并在 `vmm.c` 中加入 `check_cow()`、`check_dirty_cow()` 自检及用户态 `user/cowtest.c`。
- **最终结果**：
  - ✅ 内核自检 `check_cow()` 与 `check_dirty_cow()` 全部通过，且退出后空闲物理页数与测试前完全一致（无泄漏）。
  - ✅ 用户态 `cowtest` 的三项测试（基本 `.data`/`.bss`/栈隔离与原地升级、父/子/孙三方共享写入、写 `.rodata` 触发 `cause 15` 杀死子进程且父进程数据完好）全部通过。

---

### Challenge 2：用户程序预加载机制分析

**负责人：** 2410550-杨博

#### 1. 用户程序何时、如何被预先加载到内存中？

在 Lab 5 中，用户程序并非在运行时从磁盘读取，而是在**编译链接构建内核镜像阶段**被打包进内核镜像，并在**系统启动加载内核镜像阶段**随内核一同被预先加载到物理内存中。具体链路如下（见 `code/Makefile` 与 `kern/process/proc.c`）：

1. **独立编译链接用户程序**：`Makefile` 将 `user/*.c` 与用户库 `user/libs/*.c`、`libs/*.c` 一起，按照用户态链接脚本 `tools/user.ld`（入口地址 `0x800020`）静态链接为独立的用户态 ELF 可执行文件 `obj/__user_<name>.out`（如 `obj/__user_exit.out`、`obj/__user_cowtest.out`）。
2. **以原始二进制嵌入内核 ELF**：链接内核 `bin/kernel` 时，`Makefile` 执行：
   ```makefile
   $(LD) $(LDFLAGS) -T tools/kernel.ld -o $@ $(KOBJS) --format=binary $(USER_BINS) -b elf64-littleriscv
   ```
   链接器通过 `--format=binary` 把所有用户 ELF 文件当作原始二进制字节流直接拼入内核的数据段中，并自动为每个用户程序生成起止与大小符号：`_binary_obj___user_<name>_out_start`、`_binary_obj___user_<name>_out_end`、`_binary_obj___user_<name>_out_size`。
3. **打包与启动时整体载入物理内存**：`objcopy` 将 `bin/kernel` 转为纯二进制镜像 `bin/ucore.img`。启动 QEMU 时，`-device loader,file=bin/ucore.img,addr=0x80200000` 一次性把整个内核（连同内嵌的所有用户 ELF 镜像）加载进物理内存。
4. **运行时按符号解析装载**：系统启动后，`user_main` 通过 `KERNEL_EXECVE(x)` 宏直接引用上述链接符号，把内存中对应的 ELF 字节流地址和长度传给 `kernel_execve → do_execve → load_icode`，由 `load_icode` 解析 ELF 头部、分配独立用户物理页并拷贝各段到用户虚拟地址空间。

#### 2. 与常用操作系统加载方式的区别与原因

| 对比维度 | Lab 5 uCore 预加载方式 | 常用操作系统（如 Linux）加载方式 |
| :--- | :--- | :--- |
| **程序存储位置** | 直接以二进制数据嵌入内核镜像，随内核常驻物理内存 | 存储在磁盘/SSD 的文件系统（ext4、NTFS 等）中 |
| **加载时机** | 编译链接期打包，引导启动期整体载入物理内存 | 运行期调用 `execve(pathname, ...)` 时按路径打开文件读取 |
| **内存占用与调页** | 所有内置用户程序始终占用内核镜像内存；`load_icode` 一次性拷贝全段 | 按需调页（Demand Paging），仅建立文件映射 VMA，访问时才从磁盘读入页缓存 |
| **扩展性** | 新增/修改用户程序必须重新编译链接整个内核镜像 | 用户程序与内核完全解耦，可随时安装、替换和动态加载 |

**这样设计的原因**：
在 Lab 5 阶段，uCore 尚未实现块设备驱动、磁盘 I/O 与文件系统（文件系统将在后续实验引入）。如果此时强行引入磁盘读取逻辑，会把“特权级切换、系统调用、进程创建/复制/退出”与复杂的存储子系统耦合在一起。采用链接器 `--format=binary` 预加载方案，既能保留完整的 ELF 解析与用户地址空间装载流程（`load_icode` 与真实 OS 高度一致），又能剥离文件系统依赖，使实验聚焦于用户进程管理的核心机制。

一句话，就是：目前还没有完整的磁盘文件系统，所以特殊处理。

---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

**测试截图：**

注入测试（模块一、二、四的断言）与默认用户程序的运行结果：

![注入测试输出](./images/lab5_qemu.png)

模块三复制地址空间的结果，forktest 创建并回收 32 个子进程：

![forktest 输出](./images/lab5_fork.png)

**Challenge（COW 与 Dirty COW）验证输出：**

编译并运行 `make build-cowtest` 后在 QEMU 中实测输出如下，内核态自检与用户态三类 COW 测试均全部通过且无物理页泄漏：

```text
check_vma_struct() succeeded!
check_cow() succeeded!
check_dirty_cow() succeeded!
check_vmm() succeeded.
++ setup timer interrupts
kernel_execve: pid = 2, name = "cowtest".
Starting COW test...
basic cow isolation pass.
three-way cow pass.
killed by page fault at 0x0000000000800fd0 (cause 15)
rodata write protect pass.
cowtest pass.
all user-mode processes have quit.
init check memory pass.
```

---

## 六、实验总结与收获

### 对操作系统的理解

#### 1. 本实验重要知识点与 OS 原理知识点的对应关系与差异

| 实验中的知识点 | 对应 OS 原理知识点 | 含义、关系与差异 |
| :--- | :--- | :--- |
| `ecall` / `sret` 与 `sscratch` 双栈切换 | 特权级保护、系统调用与上下文切换 | **关系**：RISC-V 的 U/S 态与 `trapentry.S` 正是原理中“用户态受限、陷入内核态获取服务”的硬件级落地。<br>**差异**：真实 OS 还需考虑多核每 CPU 内核栈指针存储、快速系统调用指令及 Spectre/Meltdown 隔离（如 KPTI），本实验为单核且内核高地址与用户页表共享映射。 |
| `kernel_execve` 构造 `trapframe` 跳转 `__trapret` | 进程映像替换与首个用户进程启动 | **关系**：体现了“所有用户态执行均经由异常返回机制进入”的统一模型。<br>**差异**：真实 OS 通常由内核启动后挂载根文件系统并加载 `/sbin/init`，本实验通过链接器预嵌入 ELF 镜像简化了根文件系统依赖。 |
| `do_fork` + `copy_range` + `do_pgfault`（COW） | 进程创建与虚拟内存写时复制 | **关系**：直接对应原理中的进程地址空间复制与按需写时复制优化，利用页表只读保护 + 缺页异常实现延迟拷贝与物理页共享。<br>**差异**：真实 Linux 的 COW 涉及文件页缓存、匿名页反向映射（rmap）、多线程并发锁与 `FOLL_COW` 防护，本实验聚焦匿名用户页并单独模拟了 Dirty COW 竞态。 |
| `do_exit` / `do_wait` 与 `cptr`/`optr`/`yptr` 进程树 | 进程状态机、僵尸进程与孤儿进程回收 | **关系**：完整还原了“子进程自清用户态资源并转 `ZOMBIE`，父进程 `wait` 回收内核栈与 PCB，孤儿进程过继 `init`”的经典模型。<br>**差异**：本实验采用固定进程树链表且无进程组/会话（process group / session）与 `SIGCHLD` 信号通知机制。 |
| `mapped_user_range` 与 `user_mem_check` | 内核态安全访问用户空间内存 | **关系**：对应原理中“内核永不直接信任用户指针”的安全边界原则。<br>**差异**：真实 OS 使用 `copy_from_user` / `copy_to_user` 配合异常表（exception table）在访问缺页时优雅恢复，本实验通过事前页表校验与预触发 COW 实现。 |

#### 2. OS 原理中很重要、但在本实验中没有对应上的知识点

1. **文件系统与按需调页（Demand Paging）**：本实验用户程序被静态打包进内核镜像且 `load_icode` 一次性加载全部段，尚未涉及磁盘驱动、文件系统路径解析、文件映射（`mmap`）和缺页按需从磁盘读入。
2. **页面置换与 Swap 交换机制**：当物理内存耗尽时，本实验直接返回 `-E_NO_MEM`，没有将冷页面换出到磁盘交换空间并在再次访问时换入的机制。
3. **多核（SMP）调度与细粒度并发同步**：本实验运行在单核环境，临界区主要依靠关中断（`local_intr_save`/`restore`）保护，未涉及多核自旋锁、读写锁、TLB Shootdown（跨核 TLB 刷新）以及多核负载均衡调度。
4. **信号（Signal）与进程间通信（IPC）**：`do_kill` 仅设置 `PF_EXITING` 标志让进程退出，尚未实现通用信号递送/自定义信号处理函数，也没有管道（pipe）、消息队列、信号量与共享内存等 IPC 机制。
5. **动态链接与用户态堆管理**：所有用户程序均为静态链接，没有动态链接器（`ld.so`）与共享库（`.so`）。

### AI 协作开发的经验

1. **结构化提示词能显著降低跨模块返工率**：在实现 COW Challenge 时，由于改动横跨 `mmu.h`、`pmm.c`、`vmm.c`、`trap.c`、`proc.c` 五个文件，先用 `[RELY]` 精确锁定真实宏名（如 `PTE_USER` 不含 `PTE_COW`、`CAUSE_STORE_PAGE_FAULT`）并用 `[SPECIFICATION]` 写清每个状态的 `Pre-Condition` / `Post-Condition` 和边界 `Case`，AI 一次就能生成与工程严丝合缝的代码。
2. **先画出状态机再写规格，比直接让 AI 写代码更可靠**：COW 涉及“正常可写页、天然只读页、多方共享 COW 页、独占 COW 页”四种状态，明确画出有限状态机后，能一眼发现“`.rodata` 只读页绝不能标 `PTE_COW`”、“`ref == 1` 应原地升级而非白白分配新页”等关键约束。
3. **跨模块联调中的隐蔽坑需要结合实测反哺提示词**：例如 `fork` 后父进程立即 `waitpid(pid, &code)` 时，内核在关中断临界区写回用户栈变量 `code` 会撞上尚未解开的 COW 只读页。通过实测定位根因后，将“在 `mapped_user_range` 中进入临界区前先预触发 `do_pgfault`”补充进规格，既解决了 bug，也让整个系统设计更健壮。

---
