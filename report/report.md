# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 5: 用户进程管理 |
| **小组成员** | 2410550杨博 2411210王禹博 2413124梁昊 |
| **完成日期** | 2026.12.2 |

### 小组分工

练习如何分工？

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2411210-王禹博 | 模块一、模块二 |
| 2413124-梁昊 | [练习或模块名称] |
| 2410550-杨博 | [练习或模块名称] |

实验报告如何分工？

---

## 一、实验目的

<!-- 说明本次实验的主要目标和预期成果 -->

本实验的主要目的是：

1. [目的1：例如，理解用户态进程如何通过系统调用进入内核]
2. [目的2：例如，掌握进程创建、执行、退出的完整生命周期]
3. [目的3：例如，学习使用 AI 辅助开发操作系统核心功能]

---

## 二、实验环境

你们使用的 AI 工具

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2411210-王禹博 | Codex | GPT-6 | |
| 2413124-梁昊 | Claude Code（VS Code 扩展） | Claude | |
| 2410550-杨博 | Codex | GPT-6 | |

**说明：**
- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

[请用自己的话描述本章实验的核心主线，例如：
- 本章围绕哪个核心主题展开？（例如：用户进程管理、虚拟内存、文件系统等）
- 整个实验解决什么问题？（例如：如何让用户程序运行在操作系统之上）]

### 2.2 功能的逐步实现

[说明本章实验是按照什么顺序逐步实现各个功能的，以及为什么要按这个顺序，例如：

1. 首先实现**功能A** → 为什么首先实现这个？（例如：建立系统调用接口是后续所有用户态功能的基础）
2. 接着再完善**功能B** → 为什么接着实现这个？（例如：有了系统调用后，需要能够加载和启动第一个用户进程）
3. 然后完成**功能C** → 为什么然后实现这个？（例如：有了第一个进程后，需要实现进程复制功能）
4. 最后补充了**功能D** → 为什么最后实现这个？（例如：最后完善进程退出和清理机制，形成完整闭环）]

---

## 四、实验内容与实现




<!-- 
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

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

临时副本中的边界检查还验证了非法 ELF 和非法等待参数。尚未运行完整评分测试；涉及用户进程复制和完整退出控制的测试，需要模块三、四完成后再进行。

### 功能模块：[模块名称]

**负责人：** [学号-姓名]

#### 模块功能描述

**需要实现/修改的函数：**

```c
// 列出本模块涉及的所有函数签名
void example_function(void);
int another_function(int arg);
```

**功能说明：**

[简要描述该模块的功能，包括：
- 该模块在整个系统中的作用
- 需要处理的主要场景
- 与其他模块的交互关系]

#### 最终提示词

以下是经过迭代优化后，最终成功实现该功能的提示词：

````markdown

[按照提示词模板，给出具体的提示词]

````

#### 实现迭代过程

本模块的实现经历了 [N] 次迭代，过程如下：

---

##### 第一次迭代

如果设计的prompt生成代码后出现问题：

**遇到的问题：**
- 问题1：问题描述、错误信息和原因分析
- 问题2：问题描述、错误信息和原因分析

**问题解决策略：**
- 针对问题1：[说明如何修改提示词]
- 针对问题2：[说明如何修改提示词]

如果没有问题：

**最终结果：**

经过 [N] 次迭代，该模块最终：
- ✅ 编译通过
- ✅ 所有相关测试通过
- ✅ 功能符合预期

**关键改进点总结（如有）：**
1. [改进点1：例如，在 [RELY] 中补充了完整的系统调用号定义]
2. [改进点2：例如，在 [SPECIFICATION] 中明确了异常处理的边界条件]
3. [改进点3：例如，增加了对用户指针合法性检查的要求]

---

##### 第二次迭代（如有）

[按照和第一次迭代相同的格式]

---

##### 第三次迭代（如有）

[按照和第一次迭代相同的格式]

---

### 练习：[练习标题]

**负责人：** [学号-姓名]

[按照练习的具体要求进行解答]

---

### Challenge：[Challenge标题]

**负责人：** [学号-姓名]

[按照Challenge的具体要求进行解答]

---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

**测试截图：**

![测试结果截图](./images/test_result.png)

---

## 六、实验总结与收获

### 对操作系统的理解

1. 列出你们认为本实验中重要的知识点，以及与对应的 OS 原理中的知识点，并简要说明二者的含义、关系和差异
2. 列出你们认为 OS 原理中很重要、但在本实验中没有对应上的知识点

### AI 协作开发的经验

[写出你们在与 AI 协作过程中实际收获的经验或者感悟]

---
