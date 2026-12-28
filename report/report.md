# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 6: 进程调度 |
| **小组成员** | 2410550杨博 2411210王禹博 2413124梁昊 |
| **完成日期** | YYYY-MM-DD |

### 小组分工

练习如何分工？

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2411210-王禹博 | 模块一：调度器框架准备、代码更新与理解 |
| 2413124-梁昊 | 模块二：Round Robin 调度算法；RR 测试与验证 |
| 2410550-杨博 | 模块三：Stride Scheduling 调度算法；Challenge 1：FIFO 调度算法与多调度器定量对比；模块一/二核对与修复 |

**2411210-王禹博** 负责模块一的功能说明、提示词、迭代与验证记录，以及调度框架分析和进程调度流程图。

---

## 一、实验目的

1. 理解 ucore 的调度器框架，结合进程的创建、唤醒和阻塞，分析进程状态与运行队列的关系，梳理从时钟中断到进程切换的完整流程。
2. 在统一的调度类接口下实现时间片轮转（RR）和 Stride 调度，掌握按顺序轮转和按权重分配 CPU 时间的方法，并用 `priority` 观察不同优先级进程获得的 CPU 份额。
3. 在扩展练习中实现非抢占式 FIFO 调度，利用 `schedbench` 比较三种策略在相同负载下的平均响应时间、平均周转时间和总耗时，分析各自的适用场景。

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

### 3.1 一次调度是如何完成的

Lab 5 通过遍历全局进程链表 `proc_list` 寻找下一个可运行进程。Lab 6 将等待 CPU 的可运行进程组织到运行队列 `run_queue` 中，由调度类 `sched_class` 决定如何维护队列、如何处理时钟节拍以及下一次选谁运行。这样，切换调度策略时可以沿用原有的进程管理和上下文切换代码。

以一个用户进程用完时间片为例，整个调度过程可以分为三步。

1. **进程进入运行队列。** `alloc_proc()` 初始化进程控制块中的队列节点、时间片和优先级等字段。进程创建完成后，`wakeup_proc()` 将其状态设为 `PROC_RUNNABLE`，并通过调度类的 `enqueue()` 将其加入运行队列。进程被选中运行时会从队列中移出。
2. **时间片耗尽，触发调度请求。** 时钟中断处理函数通过 `sched_class_proc_tick()` 将每个节拍交给当前调度类。RR 和 Stride 都会递减剩余时间片，时间片耗尽时将 `need_resched` 置为 1。`trap()` 在返回用户态前检查该标志，若已置位则调用 `schedule()`。
3. **选择下一个进程。** `schedule()` 清除调度标志。若当前进程仍可运行且不是空闲进程，就将它重新入队。若当前进程因阻塞或退出而让出 CPU，则跳过这一步。随后，调度器用 `pick_next()` 选出下一个进程，用 `dequeue()` 将其移出队列。若队列为空，则选择 `idleproc`。只有选中的进程与当前进程不同时，`proc_run()` 才会切换上下文。

### 3.2 调度策略的逐步实现与验证

1. **模块一接入调度框架。** 内核启动时，`sched_init()` 根据编译选项绑定调度类并初始化运行队列。为使各调度类都能正确管理进程和处理时钟节拍，先在 `alloc_proc()` 中补全调度字段的初始化，再将时钟中断接入统一的节拍处理接口。
2. **模块二用 RR 验证时间片轮转。** RR 将进程插入链表尾部，每次选择队首进程。一个完整时间片为 5 个时钟节拍。进程用完时间片后回到队尾，原先排在它后面的进程便有机会运行。
3. **模块三用 Stride 实现按权重调度。** 保留 RR 的时间片机制，改用斜堆选出 `lab6_stride` 最小的进程，并将其累计值增加 `BIG_STRIDE / lab6_priority`。优先级越高，每次增加的步长越小，进程就越频繁地被选中。用 `priority` 比较五个子进程在相同观察期内的循环计数，可以观察优先级对 CPU 份额的影响。
4. **Challenge 1 引入 FIFO 作对照。** FIFO 与 RR 都按入队顺序选择进程，但 FIFO 的 `proc_tick()` 不触发抢占。`schedbench` 先创建一个长任务，再创建多个较短的任务。本次测试中，FIFO 下的第二个任务要等长任务完成，到 990 ms 才首次运行。换成 RR 后，它在第一个时间片结束时（50 ms）就获得了 CPU。可见，时间片轮转让后续短任务有机会在长任务完成前得到响应。

---

## 四、实验内容与实现

### 功能模块一：调度器框架准备、代码更新与理解

**负责人：** 2411210-王禹博

#### 模块功能描述

**需要实现或修改的函数：**

```c
static struct proc_struct *alloc_proc(void);
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

本模块主要完成前序实验代码与 Lab6 调度器框架之间的衔接。

在 Lab5 中，进程调度主要通过遍历全局进程链表寻找处于 `PROC_RUNNABLE` 状态的进程完成。Lab6 引入了调度类 `struct sched_class` 和运行队列 `struct run_queue`，将通用调度流程与具体调度算法分离。

为了使已有的进程管理和中断处理机制能够适应新的调度框架，需要完成以下两项更新。

1. 更新 `alloc_proc()`，在保留原有进程控制块初始化逻辑的基础上，初始化运行队列、时间片和 Stride 调度相关字段。
2. 更新 `interrupt_handler()`，在时钟中断到来时重新设置下一次时钟事件、更新时钟计数，并调用统一的调度类节拍处理接口。

通过这两项修改，使新创建的进程具备确定的调度初始状态，同时使时钟中断能够驱动后续调度算法的执行。

---

#### 任务一：更新进程控制块初始化

Lab6 在 `struct proc_struct` 中新增了六个与调度有关的成员变量。

| 成员变量 | 初始值 | 作用 |
|---|---|---|
| `rq` | `NULL` | 记录进程所属的运行队列 |
| `run_link` | 自循环链表节点 | 用于将进程加入链表形式的运行队列 |
| `time_slice` | `0` | 记录进程剩余的时间片 |
| `lab6_run_pool` | 空斜堆节点 | 用于将进程加入斜堆形式的优先队列 |
| `lab6_stride` | `0` | 记录进程当前累计的 Stride 值 |
| `lab6_priority` | `1` | 记录进程的初始调度优先级 |

在 `alloc_proc()` 中保留 Lab4 和 Lab5 对原有字段的初始化，并在进程控制块分配成功后补充以下代码。

```c
proc->rq = NULL;
list_init(&proc->run_link);
proc->time_slice = 0;
skew_heap_init(&proc->lab6_run_pool);
proc->lab6_stride = 0;
proc->lab6_priority = 1;
```

其中，`run_link` 需要通过 `list_init()` 初始化，使其前驱和后继都指向自身，保证该节点处于未加入其他链表的状态。

`lab6_run_pool` 通过 `skew_heap_init()` 初始化，使其父节点、左孩子和右孩子均为空。

将 `time_slice` 初始化为 0，表示进程尚未获得时间片，后续由具体调度算法在进程入队时分配。将 `lab6_priority` 初始化为 1，可以为新进程提供有效的默认优先级。

此时进程仍然处于 `PROC_UNINIT` 状态，不应提前将其加入运行队列。进程完成内核栈分配、执行上下文初始化等操作后，再由 `wakeup_proc()` 将其转换为可运行状态。

---

#### 任务二：更新时钟中断处理

在前序实验中，时钟中断负责重新设置下一次时钟事件、更新全局时钟计数，并根据需要设置进程的重新调度标志。

Lab6 引入统一的调度类接口后，需要将时间片的管理交给当前调度类完成。

修改后的 `IRQ_S_TIMER` 分支如下。

```c
case IRQ_S_TIMER:
    clock_set_next_event();
    ticks++;

    if (current != NULL) {
        sched_class_proc_tick(current);
    }
    break;
```

其执行过程如下。

1. 调用 `clock_set_next_event()` 设置下一次时钟事件，保证时钟中断能够持续触发。
2. 将全局变量 `ticks` 加一，记录系统运行过程中经过的时钟节拍数。
3. 检查 `current` 是否为空，避免在进程管理机制尚未初始化完成时访问无效指针。
4. 当存在当前进程时，调用 `sched_class_proc_tick(current)`，由调度框架处理本次时钟节拍。

对于已经接入的具体调度类，`sched_class_proc_tick()` 会进一步调用对应的 `proc_tick()` 函数，更新时间片并在必要时设置 `need_resched`。

当中断处理完成，内核准备返回用户态时，`trap()` 会检查当前进程的 `need_resched` 标志。如果该标志有效，则调用 `schedule()` 进行重新调度。

这一设计将时钟中断处理、时间片管理和进程切换分别交给不同的接口完成，使中断处理代码能够适应不同的调度算法。

---

#### 最终提示词

##### 任务一：更新进程控制块初始化

```text
[PROMPT]

任务：

修改 kern/process/proc.c 文件中标有
//lab6 function1-1 YOUR CODE update alloc_proc
的位置，在前序实验已经实现的 alloc_proc 函数基础上，
完成 Lab6 调度相关字段的初始化。

操作要求：

1. 必须直接修改项目中的实际文件。
2. 保留 Lab4 和 Lab5 已经实现的进程控制块初始化逻辑。
3. 保留原有 lab6 function1-1 注释，将 YOUR CODE 替换为 2411210。
4. 根据 kern/process/proc.h 中 struct proc_struct 的真实定义进行修改。
5. 只完成进程控制块初始化任务，不实现 RR 和 Stride 调度算法。
6. 不改变已有函数签名，可以添加简短的中文注释。

输出要求：

以工程中的真实数据结构和接口为准，完成代码修改，
说明新增调度字段的初始状态及其作用，并验证初始化逻辑。

[RELY]

已有函数通过 kmalloc(sizeof(struct proc_struct))
为进程控制块分配内存。

分配失败时返回 NULL，分配成功后需要保留原有字段的初始化。

struct proc_struct 中新增的调度相关字段如下：

struct run_queue *rq;
list_entry_t run_link;
int time_slice;
skew_heap_entry_t lab6_run_pool;
uint32_t lab6_stride;
uint32_t lab6_priority;

已有可用接口：

- list_init(list_entry_t *listelm)
  初始化双向循环链表节点。

- skew_heap_init(skew_heap_entry_t *a)
  初始化斜堆节点，使其父节点和左右孩子为空。

- kmalloc(size_t size)
  分配指定大小的内核内存。

已有进程状态 PROC_UNINIT 表示进程尚未完成初始化。

进程完成创建后，由 wakeup_proc 负责将其转换为可运行状态。

[GUARANTEE]

必须修改以下接口：

static struct proc_struct *alloc_proc(void);

保留现有函数签名、返回值类型和原有进程字段初始化逻辑。
不增加新的公开接口。

[SPECIFICATION]

## alloc_proc

Pre-Condition：

- 内核物理内存管理和动态内存分配机制已经初始化。
- struct proc_struct 已包含 Lab6 新增的调度字段。
- 已有 Lab4 和 Lab5 的进程控制块初始化代码。

Post-Condition：

- 分配成功时，返回一个完成初始化的进程控制块。
- 进程仍处于 PROC_UNINIT 状态。
- 原有进程管理字段保持前序实验规定的初始状态。
- 新增的运行队列、时间片和 Stride 相关字段均具有确定的初值。

Case 1：进程控制块分配失败

- 返回 NULL。
- 不访问分配失败的内存。
- 不执行链表和斜堆节点初始化操作。

Case 2：进程控制块分配成功

- 运行队列指针 rq 初始化为 NULL。
- run_link 初始化为独立的双向循环链表节点。
- time_slice 初始化为 0，等待首次入队时分配时间片。
- lab6_run_pool 初始化为空斜堆节点。
- lab6_stride 初始化为 0。
- lab6_priority 初始化为 1。

Requirements：

- 不删除或改写前序实验对其他进程控制块字段的初始化。
- 不依赖 kmalloc 返回的内存已经被清零。
- 链表节点和斜堆节点必须满足对应数据结构的初始化要求。
- 不提前将新进程加入运行队列。
- 不在本函数中执行具体调度算法或进程切换。
```

##### 任务二：更新时钟中断处理

```text
[PROMPT]

任务：

修改 kern/trap/trap.c 文件中标有
//lab6 function1-2 YOUR CODE update interrupt_handler
的位置，在保留前序实验中断处理逻辑的基础上，
使时钟中断能够通过统一的调度类接口处理进程时间片。

操作要求：

1. 必须直接修改项目中的实际文件。
2. 保留原有中断原因识别和其他中断分支的处理逻辑。
3. 保留原有 lab6 function1-2 注释，将 YOUR CODE 替换为 2411210。
4. 重点修改 IRQ_S_TIMER 分支。
5. 不在中断处理函数中实现 RR 或 Stride 调度算法。
6. 保留已有异常处理、系统调用和异常返回逻辑。
7. 可以添加简短的中文注释，不改变公开函数签名。

输出要求：

根据工程中的实际接口完成修改，说明时钟事件重设、
时钟计数更新、调度节拍传递以及重新调度之间的关系，
并对正常情况和 current 为空的情况进行验证。

[RELY]

kern/trap/trap.h 中定义了 struct trapframe，
其中 cause 字段记录当前中断或异常的原因。

libs/riscv.h 中定义了以下中断原因：

- IRQ_S_TIMER：Supervisor 模式时钟中断。
- IRQ_S_SOFT：Supervisor 模式软件中断。
- IRQ_S_EXT：Supervisor 模式外部中断。

kern/driver/clock.h 提供以下接口和全局变量：

extern volatile size_t ticks;
void clock_set_next_event(void);

kern/process/proc.h 提供当前进程指针：

extern struct proc_struct *current;

kern/schedule/sched.h 提供统一的调度节拍处理接口：

void sched_class_proc_tick(struct proc_struct *proc);

已有 trap 函数在返回用户态前检查当前进程的
need_resched 标志，并在需要时调用 schedule。

[GUARANTEE]

必须修改以下接口：

void interrupt_handler(struct trapframe *tf);

保留该函数原有的参数类型和返回值类型。
不修改具体调度算法的实现，不增加新的公开接口。

[SPECIFICATION]

## interrupt_handler

Pre-Condition：

- tf 指向有效的中断现场。
- tf->cause 中包含中断标志和中断原因。
- 时钟中断相关硬件及其设置接口已经可用。
- current 可能为空，也可能指向当前正在执行的进程。

Post-Condition：

- 能够正确识别中断原因。
- 每次时钟中断都会设置下一次时钟事件。
- 每次时钟中断只增加一次全局时钟计数。
- current 有效时，将本次时钟节拍传递给统一调度框架。
- 其他中断原因继续按照前序实验的逻辑处理。

Case 1：发生时钟中断且 current 有效

- 重新设置下一次时钟事件。
- 更新全局时钟计数。
- 将当前进程交给调度框架处理本次时钟节拍。
- 由调度类决定是否需要重新调度。

Case 2：发生时钟中断且 current 为空

- 仍然设置下一次时钟事件。
- 正常更新全局时钟计数。
- 不访问当前进程的成员，不调用依赖有效进程的调度接口。

Case 3：发生其他类型的中断

- 保留软件中断、外部中断和未知中断的原有处理逻辑。
- 不修改时钟计数，不错误触发调度节拍处理。

Requirements：

- 不在 interrupt_handler 中直接递减进程时间片。
- 不在每次时钟中断时直接设置普通进程的 need_resched。
- 不在时钟中断分支中直接调用 schedule。
- 不保留前序实验中达到固定时钟次数后终止内核运行的测试逻辑。
- 不破坏已有的系统调用、异常处理及上下文恢复机制。
```

---

#### 实现迭代过程

##### 第一次迭代：补充进程初始化和时钟中断处理

根据 Lab6 对进程控制块和时钟中断处理的要求，在前序实验代码的基础上完成修改。

1. 保留 `alloc_proc()` 中已有的进程状态、上下文、页表、父子进程关系等字段的初始化。
2. 补充运行队列指针、链表节点、时间片、斜堆节点、Stride 值和优先级的初始化。
3. 在时钟中断分支中保留下一次时钟事件的设置和时钟计数更新。
4. 将原有直接设置 `need_resched` 的逻辑调整为调用 `sched_class_proc_tick(current)`。

**遇到的问题**

检查前序实验代码时发现，原有时钟中断处理逻辑中保留了用于早期实验测试的固定时钟次数检查。在 `DEBUG_GRADE` 条件下，达到指定时钟次数后会触发 `panic()`，导致内核提前停止运行，影响需要持续运行的调度测试。

此外，Lab6 框架中的 `sched_init()` 默认引用 `default_sched_class`。在模块二尚未实现的情况下，该调度类缺少实际定义，模块一无法直接依赖完整的调度算法进行独立运行。

##### 第二次迭代：处理历史测试逻辑及模块依赖

针对上述问题，补充提示词中的边界条件和模块范围要求，并调整相关代码。

1. 移除达到固定时钟次数后终止内核运行的旧测试逻辑，使时钟事件能够持续触发。
2. 在调用调度节拍处理接口之前检查 `current` 是否有效。
3. 保留 Lab6 调度类的统一调用接口，在具体调度类尚未提供时，暂时沿用 Lab4 的进程链表调度逻辑，满足当前模块独立编译和运行的需要。
4. 保留模块二和模块三的原始待填位置，不提前实现对应调度算法。

##### 验证结果

**1. 编译验证**

在 WSL Ubuntu 环境下使用 RISC-V 交叉编译工具链执行：

```bash
make clean
make -j6
```

编译和链接成功，正常生成 `bin/kernel` 和 `bin/ucore.img`。

**2. 进程控制块初始化验证**

在临时测试环境中提取实际的 `alloc_proc()` 函数进行独立验证，模拟内存分配失败以及分配成功但内存中存在非零数据的情况。

验证内容包括：

- 内存分配失败时能够正确返回 `NULL`。
- 前序实验已有进程字段保持正确初值。
- `rq` 为空，`run_link` 的前驱和后继均指向自身。
- `time_slice` 和 `lab6_stride` 初始化为 0。
- `lab6_run_pool` 的三个指针均为空。
- `lab6_priority` 初始化为 1。

测试结果如下。

```text
alloc_proc PASS: allocation failure, old fields,
6 scheduler fields, detached nodes
```

**3. 时钟中断处理验证**

在临时测试环境中模拟时钟事件设置接口和调度节拍接口，分别测试 `current` 为空和有效的情况。

共模拟了 251 次时钟中断，其中第一次中断发生时 `current` 为空，其余 250 次中断存在有效的当前进程。

```text
IRQ_S_TIMER PASS: ticks=251 rearmed=251 callbacks=250
other interrupts PASS: software, external and unknown
```

测试结果表明，每次时钟中断均正确更新时钟计数并设置下一次时钟事件。仅在 `current` 有效时调用调度节拍接口，其他类型的中断也未错误修改时钟计数。

**4. QEMU 运行验证**

执行以下命令启动操作系统。

```bash
make qemu
```

部分实际输出如下。

```text
check_alloc_page() succeeded!
check_pgdir() succeeded!
check_boot_pgdir() succeeded!
use SLOB allocator
kmalloc_init() succeeded!
check_vma_struct() succeeded!
check_cow() succeeded!
check_vmm() succeeded.
sched class: Lab4 process list (module 1)
++ setup timer interrupts
kernel_execve: pid = 2, name = "hello".
Hello world!!.
I am process 2.
hello pass.
all user-mode processes have quit.
init check memory pass.
```

另外，使用临时工程副本分别运行了以下用户程序。

| 测试程序 | 验证内容 | 结果 |
|---|---|---|
| `hello` | 用户进程创建、运行与退出 | 通过 |
| `spin` | 时钟抢占与进程终止 | 通过 |
| `yield` | 主动让出 CPU | 通过 |
| `forktest` | 多进程创建与回收 | 通过 |
| `waitkill` | 进程等待、唤醒与终止 | 通过 |
| `cowtest` | 写时复制及地址空间隔离 | 通过 |
| `matrix` | 多进程计算与调度 | 通过 |

其中，`spin` 测试的部分实际输出如下。

```text
I am the parent. Forking the child...
I am the parent. Running the child...
I am the child. spinning ...
I am the parent.  Killing the child...
kill returns 0
wait returns 0
spin may pass.
all user-mode processes have quit.
init check memory pass.
```

该程序创建的子进程会进入无限循环，不主动让出 CPU。实际运行过程中，父进程仍然能够重新获得 CPU，并成功终止和回收子进程，说明时钟中断能够触发重新调度，用户进程的抢占机制可以正常工作。

**当前验证范围**

本阶段完成了模块一的两项代码更新及其独立验证。由于 RR 和 Stride 调度算法分别属于模块二和模块三，当前暂时使用前序实验的调度逻辑。完整的 `make grade` 测试需要在后续模块实现后统一进行。

---

#### 任务三：理解调度器框架的实现

##### 1. 调度类结构体分析

Lab6 在 `kern/schedule/sched.h` 中定义了统一的调度类结构体。

```c
struct sched_class
{
    const char *name;

    void (*init)(struct run_queue *rq);

    void (*enqueue)(struct run_queue *rq,
                    struct proc_struct *proc);

    void (*dequeue)(struct run_queue *rq,
                    struct proc_struct *proc);

    struct proc_struct *(*pick_next)(struct run_queue *rq);

    void (*proc_tick)(struct run_queue *rq,
                      struct proc_struct *proc);
};
```

各成员的作用及调用时机如下。

| 成员 | 作用 | 调用时机 |
|---|---|---|
| `name` | 保存调度算法名称 | 初始化调度器并输出当前调度策略时 |
| `init` | 初始化运行队列及相关状态 | 系统启动，调用 `sched_init()` 时 |
| `enqueue` | 将可运行进程加入运行队列 | 进程被唤醒或当前进程重新参与调度时 |
| `dequeue` | 将指定进程从运行队列中移除 | 选中下一运行进程后 |
| `pick_next` | 根据调度策略选择下一个运行进程 | 执行 `schedule()` 时 |
| `proc_tick` | 处理时钟节拍，更新时间片和重新调度标志 | 时钟中断到来时 |

使用函数指针组织这些接口，主要是为了将通用调度流程与具体调度策略分离。

不同的调度算法在进程管理方面存在许多共同操作，例如初始化运行队列、添加进程、删除进程和选择下一个运行进程。但各个算法完成这些操作的具体方式存在差异。

例如，RR 可以使用双向循环链表维护可运行进程，并按照入队顺序进行调度。Stride 可以使用斜堆维护优先队列，根据进程累计的 Stride 值选择下一个进程。

如果直接在 `schedule()` 中实现固定的调度算法，每次增加新的调度策略时都需要修改通用调度函数，使进程切换逻辑与具体算法相互耦合。

使用函数指针后，通用调度框架只需要通过统一接口调用当前调度类提供的函数。不同的调度算法只需提供符合相同接口要求的实现，即可接入现有调度框架。

这种设计提高了代码的可扩展性和可维护性，也便于分别测试不同调度算法。

##### 2. 运行队列结构体分析

通过比较本组 Lab5 和 Lab6 的实际代码可以发现，Lab5 中没有单独定义 `struct run_queue`，进程调度主要依赖全局进程链表 `proc_list`。

Lab5 的 `schedule()` 从当前进程所在位置开始遍历进程链表，寻找下一个处于 `PROC_RUNNABLE` 状态的进程。如果没有找到，则选择 `idleproc`。

Lab6 新增了独立的运行队列结构体。

```c
struct run_queue
{
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;
};
```

各字段的含义如下。

| 成员 | 含义 |
|---|---|
| `run_list` | 双向循环链表的表头 |
| `proc_num` | 当前运行队列中的进程数量 |
| `max_time_slice` | 进程可获得的最大时间片 |
| `lab6_run_pool` | 斜堆形式的优先队列根节点 |

Lab5 和 Lab6 的主要差异如下。

| 比较项目 | Lab5 | Lab6 |
|---|---|---|
| 调度数据结构 | 全局进程链表 | 独立运行队列 |
| 进程组织方式 | 遍历全部已登记进程并检查状态 | 由调度类维护等待运行的进程 |
| 进程选择方式 | 顺序查找可运行进程 | 通过 `pick_next` 选择 |
| 时间片管理 | 缺少独立的时间片管理机制 | 通过调度类管理时间片 |
| 调度算法扩展 | 需要修改原有调度逻辑 | 可以实现新的调度类 |

Lab6 的运行队列同时提供链表和斜堆，是为了适应不同调度算法对数据结构的需求。

对于 RR 调度算法，进程之间按照进入运行队列的先后顺序轮流执行。链表可以方便地在队尾插入进程，并从队首选择进程，相关操作的时间复杂度为 $O(1)$。

对于 Stride 调度算法，每次调度需要寻找累计 Stride 值最小的进程。如果使用无序链表，需要遍历整个链表才能找到目标进程，时间复杂度为 $O(n)$。

使用斜堆后，可以通过堆顶直接获得最小值对应的进程，插入和删除操作的均摊时间复杂度为 $O(\log n)$。

因此，在统一的运行队列中提供两种数据结构，可以使不同调度算法根据自身特点选择适合的进程组织方式。实际运行时由当前调度类维护其使用的数据结构，不要求每个进程同时加入链表和斜堆。

##### 3. 调度器框架函数分析

**（1）sched_init()**

Lab5 中没有独立的调度类初始化流程，进程调度直接依赖进程管理模块维护的全局链表。

Lab6 中新增了 `sched_init()`，主要负责以下工作。

1. 初始化定时器链表。
2. 选择当前使用的调度类。
3. 设置全局运行队列指针。
4. 设置运行队列的最大时间片。
5. 调用当前调度类的 `init()` 函数初始化运行队列。
6. 输出当前调度类的名称。

其中，具体运行队列的初始化方式由调度类决定，通用调度框架只需要调用统一接口。

**（2）wakeup_proc()**

Lab5 中的 `wakeup_proc()` 主要负责将进程状态修改为 `PROC_RUNNABLE`，并清除等待状态。由于 `schedule()` 会遍历整个进程链表，因此被唤醒的进程能够在后续调度中被找到。

Lab6 引入独立的运行队列后，仅修改进程状态已经无法保证该进程能够参与调度。

因此，Lab6 在唤醒进程时还需要判断该进程是否为当前进程。对于需要加入运行队列的进程，调用：

```c
sched_class_enqueue(proc);
```

由当前调度类完成实际的入队操作。

同时，函数会检查进程是否已经处于可运行状态，防止重复唤醒导致同一个进程被重复加入运行队列。

**（3）schedule()**

Lab5 的 `schedule()` 通过遍历 `proc_list` 选择下一个可运行进程，进程选择逻辑直接写在调度函数内部。

Lab6 的通用调度流程可以概括为以下几个步骤。

1. 保存并关闭本地中断，保护调度过程。
2. 清除当前进程的 `need_resched` 标志。
3. 如果当前进程仍然可以运行，则将其重新加入运行队列，空闲进程除外。
4. 调用 `sched_class_pick_next()` 选择下一个进程。
5. 如果成功选中进程，则调用 `sched_class_dequeue()` 将其移出运行队列。
6. 如果运行队列为空，则选择 `idleproc`。
7. 增加目标进程的运行次数。
8. 调用 `proc_run()`，在目标进程与当前进程不同时完成上下文切换。
9. 恢复原有中断状态。

在这一过程中，`schedule()` 负责组织调度步骤和执行进程切换，具体进程的选择方法由调度类决定。

本阶段由于具体调度算法尚未完成，保留了 Lab4 的链表查找逻辑作为临时兼容路径。当默认调度类提供完整实现后，即可使用上述统一接口完成调度。

##### 4. 调度类初始化流程

根据 `kern/init/init.c` 中 `kern_init()` 的实现，Lab6 的调度器初始化流程如下。

```text
kern_entry
    ↓
kern_init()
    ↓
cons_init()
    ↓
dtb_init()
    ↓
pmm_init()
    ↓
pic_init()
    ↓
idt_init()
    ↓
vmm_init()
    ↓
sched_init()
    ↓
proc_init()
    ↓
clock_init()
    ↓
intr_enable()
    ↓
cpu_idle()
```

其中，`sched_init()` 位于 `vmm_init()` 之后、`proc_init()` 之前。

这样安排的原因是，调度器需要在创建第一个实际运行的内核线程之前完成初始化。后续 `proc_init()` 创建 `initproc` 时，会通过 `do_fork()` 和 `wakeup_proc()` 使新进程进入可运行状态，此时可能需要访问运行队列。

在完整的调度框架中，`sched_init()` 通过以下代码建立调度类与运行队列之间的关联。

```c
sched_class = &default_sched_class;

rq = &__rq;
rq->max_time_slice = MAX_TIME_SLICE;

sched_class->init(rq);
```

其中：

- `sched_class` 是指向当前调度类的全局指针。
- `default_sched_class` 是默认调度类实例。
- `__rq` 是实际保存运行队列信息的全局对象。
- `rq` 指向该运行队列对象。
- `MAX_TIME_SLICE` 在当前框架中定义为 5。

将 `default_sched_class` 的地址赋给 `sched_class` 后，调度框架就可以通过该指针访问默认调度算法提供的各项操作。

随后调用 `sched_class->init(rq)`，使具体调度类完成所需数据结构的初始化。

当前模块一的独立运行版本中，默认调度类尚未提供实际定义，因此初始化时会识别这一情况并暂时使用 Lab4 的调度路径。上述流程描述的是后续调度类完整接入后的正常初始化过程。

##### 5. 进程调度流程及 need_resched 标志的作用

Lab6 中，由时钟中断触发的进程调度流程如下图所示。图中包含完整调度类接入后的调用路径，以及当前模块一使用的兼容路径。

```mermaid
flowchart TD
    A[时钟中断发生] --> B[进入 __alltraps]
    B --> C[SAVE_ALL 保存中断现场]
    C --> D[trap]
    D --> E[trap_dispatch]
    E --> F[interrupt_handler]

    F --> G[设置下一次时钟事件]
    G --> H[ticks 加一]
    H --> I{current 是否有效}

    I -- 否 --> Z[恢复中断现场并返回]
    I -- 是 --> J[sched_class_proc_tick]

    J --> K{普通进程且调度类已接入}
    K -- 是 --> L[调用调度类 proc_tick]
    K -- 否 --> M[设置 need_resched]

    L --> N{时间片是否耗尽}
    N -- 是 --> M
    N -- 否 --> O[返回 trap]
    M --> O

    O --> P{是否准备返回用户态}
    P -- 否 --> Z
    P -- 是 --> Q{进程是否需要退出}

    Q -- 是 --> R[do_exit]
    Q -- 否 --> S{need_resched 是否有效}

    S -- 否 --> Z
    S -- 是 --> T[schedule]
    R --> T
    AA[do_wait 或 cpu_idle 主动调度] --> T

    T --> U[保存并关闭本地中断]
    U --> V[清除当前进程 need_resched]
    V --> W{是否已接入调度类}

    W -- 否 --> AB[遍历 Lab4 进程链表]
    W -- 是 --> X{当前进程可运行且不是 idle}

    X -- 是 --> Y[调用 enqueue]
    X -- 否 --> AC[调用 pick_next]
    Y --> AC

    AC --> AD{是否选中进程}
    AD -- 是 --> AE[调用 dequeue]
    AD -- 否 --> AF[选择 idleproc]

    AB --> AG{是否找到可运行进程}
    AG -- 否 --> AF
    AG -- 是 --> AH[增加目标进程运行次数]

    AE --> AH
    AF --> AH

    AH --> AI[调用 proc_run]
    AI --> AJ{目标进程是否为当前进程}

    AJ -- 是 --> AK[继续当前执行流程]
    AJ -- 否 --> AL[切换页表并刷新 TLB]
    AL --> AM[switch_to 切换执行上下文]
    AM --> AN[目标进程从保存的上下文继续执行]
    AK --> AO[恢复原有中断状态]
    AO --> Z
```

**need_resched 标志的作用**

`need_resched` 是进程控制块中用于表示当前进程是否需要重新调度的标志。

在 `struct proc_struct` 中定义如下。

```c
volatile bool need_resched;
```

当进程的时间片耗尽时，调度类可以将该标志设置为 1，表示当前进程需要让出 CPU。进程主动执行 `yield()` 时，也可以通过设置该标志请求重新调度。

在 `trap()` 中，内核准备返回用户态时会执行以下判断。

```c
if (current->need_resched)
{
    schedule();
}
```

进入 `schedule()` 后，首先清除当前进程的重新调度标志，避免同一次调度请求被重复处理。

使用 `need_resched` 的主要作用是将调度请求的产生与实际进程切换分开。

时钟中断发生时，内核可能正处于某个执行过程的中间阶段。如果每次发生时钟中断都立即切换进程，可能会使内核中的临界区和共享数据管理变得复杂。

通过设置重新调度标志，可以在时钟中断中记录调度需求，并在合适的时机统一调用 `schedule()`。

此外，ucore 中内核线程通常通过主动调用 `schedule()` 的方式让出 CPU。对于用户进程，时钟中断结合异常返回前的标志检查，可以实现抢占式调度。

##### 6. 调度算法切换机制分析

Lab6 通过 `struct sched_class` 提供统一的调度算法接口，使增加和切换调度算法具有较好的可扩展性。

以添加 Stride 调度算法为例，需要完成以下工作。

**（1）实现新的调度类接口**

在对应的调度算法源文件中提供以下五项操作。

- `init`，初始化运行队列。
- `enqueue`，将进程加入运行队列。
- `dequeue`，将进程移出运行队列。
- `pick_next`，选择下一个运行进程。
- `proc_tick`，处理时钟节拍及重新调度请求。

具体调度算法可以根据自身需要使用不同的数据结构和进程选择规则。

**（2）定义调度类实例**

将上述函数注册到一个新的 `struct sched_class` 实例中，并为其指定名称。

例如，框架在 `default_sched.h` 中已经声明了：

```c
extern struct sched_class default_sched_class;
extern struct sched_class stride_sched_class;
```

这两个调度类分别对应后续需要实现的 RR 调度算法和 Stride 调度算法。

**（3）修改调度类的选择**

当新的调度类已经完成实现后，可以在 `sched_init()` 中修改当前调度类指针的指向。

选择默认调度类时使用：

```c
sched_class = &default_sched_class;
```

选择 Stride 调度类时使用：

```c
sched_class = &stride_sched_class;
```

随后仍然通过统一接口初始化运行队列。

```c
sched_class->init(rq);
```

**（4）根据需要补充数据结构**

如果新的调度算法还需要其他进程属性或运行队列信息，可以相应扩展 `struct proc_struct` 和 `struct run_queue`，并在进程创建和运行队列初始化时完成对应字段的初始化。

对于本实验中的 Stride 调度算法，框架已经提前提供了优先级、Stride 值和斜堆节点等字段。

**框架设计的优点**

通过统一的调度类接口，`wakeup_proc()`、`schedule()` 和 `interrupt_handler()` 可以保持相同的调用方式。

调度算法发生变化时，主要修改具体算法的实现和调度类的选择位置，已有的进程创建、上下文切换、页表切换以及异常返回机制均可以继续使用。

同时，不同调度算法具有相同的接口形式，可以在相同的运行环境和测试程序下进行对比，便于分析不同调度策略对系统性能及进程公平性的影响。

---

### 功能模块二：Round Robin 调度算法

**负责人：** 2413124-梁昊

#### 模块功能描述

**需要实现的函数：**

```c
static void RR_init(struct run_queue *rq);                              // kern/schedule/default_sched.c
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

另外需要定义 `struct sched_class default_sched_class`，把这五个函数接入统一的调度框架。

**功能说明：**

Round Robin 为每个可运行进程分配时间片，并按运行队列顺序依次选择执行。它通过 `sched_class` 的五个函数指针向 `sched.c` 提供调度策略，不修改通用调度流程：

- `RR_init`：初始化 `run_list`、`proc_num`、`max_time_slice`。
- `RR_enqueue`：把进程挂到队尾；时间片无效时恢复为 `max_time_slice`；记录 `proc->rq` 并增加 `proc_num`。
- `RR_dequeue`：从队列摘下 `run_link`，清 `proc->rq`，减少 `proc_num`。
- `RR_pick_next`：返回队首进程，队列为空返回 NULL。
- `RR_proc_tick`：消耗当前进程的时间片，耗尽时置 `need_resched`，在 trap 返回前触发 `schedule()`。

#### 最终提示词

````markdown
[PROMPT]

**任务**：修改 `kern/schedule/default_sched.c` 中标有 `//lab6 function2` 的位置，实现完整的 Round Robin 调度模块，并定义 `default_sched_class`。

**操作要求**：只在标记处补全代码，保留已有框架 `sched.c`/`sched.h`，不修改其他模块和测试；不要修改通用的 `schedule()` 流程或直接操作调度类内部状态。

**输出要求**：以 `struct sched_class`、`struct run_queue`、`struct proc_struct` 的真实定义为准，完成后说明关键链表操作和边界处理。

[RELY]

struct sched_class { name, init, enqueue, dequeue, pick_next, proc_tick };
struct run_queue { run_list, proc_num, max_time_slice, lab6_run_pool };
struct proc_struct 中的 rq、run_link、time_slice、need_resched；
MAX_TIME_SLICE；
list_init、list_add_before、list_del_init、list_next、list_empty、le2proc、assert。

[GUARANTEE]

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class default_sched_class;
```

[SPECIFICATION]

## RR_init

**Pre-Condition**：rq 指向待初始化的运行队列。

**Post-Condition**：run_list 为空链表，proc_num=0，max_time_slice=MAX_TIME_SLICE。

## RR_enqueue

**Pre-Condition**：proc 处于可运行态，proc->run_link 尚未挂入队列。

**Post-Condition**：proc 插到队尾；time_slice 为 0 或超过上限时重置为 max_time_slice；proc->rq=rq；proc_num 加一。

## RR_dequeue

**Pre-Condition**：proc 在该运行队列中。

**Post-Condition**：从队列摘下 run_link（并恢复为空节点），proc->rq=NULL，proc_num 减一。

## RR_pick_next

**Post-Condition**：队列非空返回队首进程；为空返回 NULL。不修改队列。

## RR_proc_tick

**Pre-Condition**：时钟中断到来，proc 是当前运行进程。

**Post-Condition**：time_slice 大于 0 时减一；减到 0 时设置 need_resched=1。

**Requirements**：队列修改过程中 run_link、proc->rq、proc_num 必须保持一致；不得在 tick 中直接调用 schedule()。
````

#### 实现迭代过程

##### 第一次迭代

**遇到的问题：**

- 初版 `RR_init` 只初始化了 `run_list` 和 `proc_num`，没有设置 `max_time_slice`。注入测试先用 `memset` 清零 `run_queue` 再调用 `init`，断言 `max_time_slice == MAX_TIME_SLICE` 失败。
- `RR_enqueue` 用 `list_add` 把节点插到哨兵之后，虽然也能工作，但语义上应明确插入队尾，后续轮转顺序不好理解。

**问题解决策略：**

- 在 `RR_init` 中显式设置 `rq->max_time_slice = MAX_TIME_SLICE`。
- 在提示词的规格中写明“插到队尾”，实现统一使用 `list_add_before(&rq->run_list, &proc->run_link)`。

##### 第二次迭代

**遇到的问题：**

- `RR_proc_tick` 直接对 `time_slice` 减一，当时间片已经为 0 时会变成负数，并且没有设置 `need_resched`。
- `RR_dequeue` 只调 `list_del_init`，没有清除 `proc->rq`，导致 `schedule()` 中的 `next->rq == NULL` 断言失败。

**问题解决策略：**

- 在规格中补充：时间片大于 0 才递减，减到 0 时置 `need_resched=1`。
- 在 `RR_dequeue` 中清除 `proc->rq`，使进程处于“未在运行队列”的确定状态。

**最终结果：**

- 编译通过，`sched class: RR_scheduler` 正常打印。
- 注入测试输出 `[Test RR Scheduler] PASS`。
- `priority` 用户程序在 RR 下所有子进程依次运行并退出，输出 `all user-mode processes have quit.` 和 `init check memory pass.`。

#### 报告要求回答

**1. 与 lab5 相比，哪个函数发生了变化，为什么？**

以 `interrupt_handler` 的时钟中断分支和 `schedule()` 为例。lab5 的 `schedule()` 直接遍历 `proc_list` 选下一个可运行线程；lab6 改为调用当前 `sched_class` 的 `enqueue/pick_next/dequeue`，通过 `sched_class == NULL` 的兜底兼容旧路径。这样调度算法（RR/Stride）与通用调度流程解耦，新增算法只需实现五个函数指针并在 `sched_init` 中切换调度类，不必改 `schedule()` 本身。不修改则无法使用运行队列和时间片，RR 的轮转语义与 Stride 的优先级分配都无法实现。

**2. RR 模块如何实现各项接口和边界处理？**

入队使用 `list_add_before` 把节点插到哨兵前（即队尾），同时断言 `run_link` 为空、时间片无效时恢复为最大值、维护 `rq` 与 `proc_num`；出队断言进程确实在本队列中，用 `list_del_init` 恢复空节点并清 `rq`；`pick_next` 只在队列非空时返回队首；`proc_tick` 只在时间片大于 0 时递减，归零后置 `need_resched`。空队列返回 NULL、重复入队由断言拦截。

**3. make grade 与 QEMU 现象**

注入测试中 `[Test RR Scheduler] PASS`；QEMU 中 `sched class: RR_scheduler` 打印后，`priority` 程序创建多个不同优先级的子进程，RR 不做优先级区分，子进程按时间片轮流执行并依次退出，最终输出 `all user-mode processes have quit.`、`init check memory pass.`。模块三（Stride）合并后，完整 `make grade` 的 RR、Stride 和 check output 三项全部通过（`Total Score: 60/60`）。

**4. RR 的优缺点与时间片大小**

优点是实现简单、每个进程机会均等、不会饥饿，适合交互式和批处理混合的通用场景。缺点是不区分优先级，紧急或高优先级进程得不到更多 CPU。时间片太小时上下文切换开销占比上升、吞吐下降；时间片太大时交互响应变差、退化成短作业先做完近似 FIFO。本实验 `MAX_TIME_SLICE=5`，每个 tick 扣减一次，需要多个时钟节拍才触发重调度。

**5. 拓展思考**

若支持优先级 RR，提示词需增加：在 `proc_struct` 中保存优先级，`enqueue` 按优先级插到相应位置或使用多级队列，`pick_next` 优先选高优先级队列，时间片可按优先级加权，并补充“低优先级饥饿”的边界说明。若要支持多核，提示词需增加：每核独立的 `run_queue` 与锁、CPU 亲和性、负载均衡接口、核间唤醒（IPI）以及并发修改队列的原子性要求；当前实现只有一个全局 `__rq`，不支持多核。

---

### 功能模块三：Stride Scheduling 调度算法

**负责人：** 2410550-杨博

#### 模块功能描述

**需要实现/修改的函数：**

```c
// kern/schedule/default_sched_stride.c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class;

// kern/schedule/sched.c
void sched_init(void); // 默认切换为 &stride_sched_class
```

**功能说明：**

Stride Scheduling（步长调度）是一种确定性的按比例份额调度算法。每个进程维护当前步幅值 `lab6_stride` 与优先级 `lab6_priority`（值越大获得的 CPU 时间越多）。调度器使用斜堆（`skew_heap_entry_t`）作为优先队列，每次选出当前 `lab6_stride` 最小的进程运行，并按 `pass = BIG_STRIDE / priority` 递增其 `lab6_stride`，从而使各进程长期获得的 CPU 时间片数严格与优先级成正比。

- `proc_stride_comp_f`：通过 32 位有符号差值比较两个进程的 `lab6_stride`，在无符号整数回绕时仍保持正确偏序，并严格返回 `1` / `0` / `-1` 以匹配 `skew_heap_merge` 的 `comp(a, b) == -1` 契约。
- `stride_init`：初始化运行队列的 `run_list`、`lab6_run_pool`、`proc_num` 与 `max_time_slice`。
- `stride_enqueue` / `stride_dequeue`：通过斜堆插入与删除维护可运行进程集合，同步 `proc->rq`、`rq->proc_num` 和时间片，出队时重新初始化斜堆节点并清空 `proc->rq`。
- `stride_pick_next`：取斜堆堆顶（最小 `stride`）进程，兜底处理 `priority == 0` 和整数除法 `step == 0` 的边界后更新其 `lab6_stride`。
- `stride_proc_tick`：在每个时钟节拍递减 `time_slice`，归零后置 `need_resched = 1`，由 `trap()` 返回前统一触发 `schedule()`。
- **模块一、二核对与修复**：核对确认模块一 `alloc_proc()`、`interrupt_handler()`、`init.c`、`syscall.c` 及模块二 `default_sched.c` 逻辑均已完整实现；同时修复了历史提交 `492e6eb` 在 `kern/mm/kmalloc.c:92` 将 `kva2page((void *)kva)` 回退为 `kva2page(kva)` 导致的 GCC 15.1.0 编译回归（`-Wint-conversion`），并对 `default_sched.c` 补充了 `time_slice <= 0` 与 `rq->proc_num > 0` 的防御性检查。

#### 最终提示词

以下是经过整理、用于实现模块三并切换默认调度类的完整四段式提示词（同步汇总于 [prompt.md](./prompt.md)）：

````markdown
[PROMPT]

**任务**：
1. 修改 `kern/schedule/default_sched_stride.c` 中标有 `//lab6 function3 YOUR CODE` 的位置（保留标记并将 `YOUR CODE` 替换为 `2410550`），实现完整的 Stride Scheduling 调度算法，并定义 `stride_sched_class`。
2. 修改 `kern/schedule/sched.c` 的 `sched_init()`，将系统默认调度类切换为 `&stride_sched_class`。

**操作要求**：
1. 必须直接修改项目中的实际文件，而不是仅展示代码。
2. 保留 `//lab6 function3` 注释并将 `YOUR CODE` 替换为学号 `2410550`。
3. 保留 `kern/schedule/sched.c` 中唯一的 `#include <default_sched.h>` 锚点与 `sched_init()` 函数边界结构，不修改 `Makefile` 和测试注入脚本。
4. 不修改通用调度框架 `schedule()`、`wakeup_proc()` 的核心流程，不改动前序模块已完成的 `alloc_proc()`、`interrupt_handler()` 与 RR 调度器。
5. 除 `stride_sched_class` 外，所有内部函数均设为 `static`。

**输出要求**：
直接进行文件操作，严格依据下面 `[RELY]`、`[GUARANTEE]` 和 `[SPECIFICATION]` 中给出的真实接口与数据结构完成修改，并确保通过 `make grade` 全部测试以及 `priority` 用户程序验证。

[RELY]

// 宏定义（kern/schedule/sched.h）
#define MAX_TIME_SLICE 5

// 调度类接口（kern/schedule/sched.h）
struct sched_class
{
    const char *name;
    void (*init)(struct run_queue *rq);
    void (*enqueue)(struct run_queue *rq, struct proc_struct *proc);
    void (*dequeue)(struct run_queue *rq, struct proc_struct *proc);
    struct proc_struct *(*pick_next)(struct run_queue *rq);
    void (*proc_tick)(struct run_queue *rq, struct proc_struct *proc);
};

// 运行队列（kern/schedule/sched.h）
struct run_queue
{
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;
};

// 外部调度类声明（kern/schedule/default_sched.h）
extern struct sched_class default_sched_class;
extern struct sched_class stride_sched_class;

// 进程控制块相关字段（kern/process/proc.h）
struct proc_struct {
    volatile bool need_resched;
    struct run_queue *rq;
    list_entry_t run_link;
    int time_slice;
    skew_heap_entry_t lab6_run_pool;
    uint32_t lab6_stride;
    uint32_t lab6_priority;
};

// 斜堆接口（libs/skew_heap.h）
// 注意：skew_heap_merge 内部严格判断 comp(a, b) == -1（而非 < 0）
static inline void skew_heap_init(skew_heap_entry_t *a);
static inline skew_heap_entry_t *skew_heap_insert(
    skew_heap_entry_t *a, skew_heap_entry_t *b, compare_f comp);
static inline skew_heap_entry_t *skew_heap_remove(
    skew_heap_entry_t *a, skew_heap_entry_t *b, compare_f comp);

// 其他可用宏/函数
#define le2proc(le, member) to_struct((le), struct proc_struct, member)
list_init(), list_add_before(), list_del_init(), list_next(), list_empty(), assert()

// 注入测试约束（tools/test_lab6.c）
// 1. 要求 stride_sched_class.name 精确为 "stride_scheduler"
// 2. 测试前会对 struct run_queue 执行 memset 清零，再调用 stride_init(&test_rq)

[GUARANTEE]

必须实现或修改的接口：

```c
// kern/schedule/default_sched_stride.c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class stride_sched_class;

// kern/schedule/sched.c
void sched_init(void); // 默认绑定 stride_sched_class
```

你可以根据需要添加：
- 内部宏定义：`USE_SKEW_HEAP`（设为 `1`）、`BIG_STRIDE`（设为 `0x7FFFFFFF`）
- `USE_SKEW_HEAP == 0` 时的链表退化分支实现

[SPECIFICATION]

## proc_stride_comp_f

**Pre-Condition**:
- `a`、`b` 分别指向两个有效的 `struct proc_struct` 的 `lab6_run_pool` 成员。
- 任意两个可运行进程的 `lab6_stride` 无符号差值不超过 `BIG_STRIDE`（`0x7FFFFFFF`）。

**Post-Condition**:
- 按 32 位有符号差值 `(int32_t)(p->lab6_stride - q->lab6_stride)` 比较两者先后顺序，正确处理无符号 32 位整数回绕溢出。

  **Case 1（`p` 的 stride 大于 `q`）**:
  - 有符号差值大于 `0` 时返回精确值 `1`。

  **Case 2（两者 stride 相等）**:
  - 有符号差值等于 `0` 时返回精确值 `0`。

  **Case 3（`p` 的 stride 小于 `q`）**:
  - 有符号差值小于 `0` 时返回精确值 `-1`。

**Requirements**:
- 必须严格返回 `1`、`0`、`-1`，不能直接返回差值 `c`，以适配 `skew_heap_merge` 对 `comp(a, b) == -1` 的判断。

## stride_init

**Pre-Condition**:
- `rq` 指向待初始化的 `struct run_queue`（可能此前被清零）。

**Post-Condition**:
- `rq->run_list` 初始化为空双向循环链表。
- `rq->lab6_run_pool` 置为 `NULL`。
- `rq->proc_num` 置为 `0`。
- `rq->max_time_slice` 显式设为 `MAX_TIME_SLICE`。

## stride_enqueue

**Pre-Condition**:
- `proc` 处于可运行状态且当前不属于任何运行队列（`proc->rq == NULL`）。

**Post-Condition**:
- `proc` 被插入运行队列（斜堆模式下插入 `rq->lab6_run_pool`；链表模式下追加到 `rq->run_list` 队尾）。
- 若 `proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice`，将 `proc->time_slice` 重置为 `rq->max_time_slice`。
- `proc->rq` 设为 `rq`，`rq->proc_num` 加 `1`。

## stride_dequeue

**Pre-Condition**:
- `proc` 当前在 `rq` 中（`proc->rq == rq && rq->proc_num > 0`）。

**Post-Condition**:
- `proc` 从运行队列中移除（斜堆模式下从 `rq->lab6_run_pool` 删除并重新执行 `skew_heap_init(&(proc->lab6_run_pool))`；链表模式下调用 `list_del_init`）。
- `proc->rq` 置为 `NULL`（满足 `schedule()` 中的 `next->rq == NULL` 断言），`rq->proc_num` 减 `1`。

## stride_pick_next

**Pre-Condition**:
- `rq` 指向已初始化的运行队列。

**Post-Condition**:
- 队列为空时返回 `NULL`，不修改队列状态。
- 队列非空时返回当前 `lab6_stride` 最小的可运行进程，并按优先级更新其 `lab6_stride`；不直接从队列中删除该进程（由框架层随后调用 `dequeue`）。

  **Case 1（队列为空）**:
  - `rq->lab6_run_pool == NULL`（或链表为空）时返回 `NULL`。

  **Case 2（队列非空且 `p->lab6_priority == 0`）**:
  - 为避免除零，步长取 `BIG_STRIDE`，执行 `p->lab6_stride += BIG_STRIDE`，返回 `p`。

  **Case 3（队列非空且 `p->lab6_priority > 0`）**:
  - 步长取 `BIG_STRIDE / p->lab6_priority`；若整数除法结果为 `0`（优先级大于 `BIG_STRIDE`），兜底为 `1`，再执行 `p->lab6_stride += step`，返回 `p`。

## stride_proc_tick

**Pre-Condition**:
- 时钟中断到来，`proc` 为当前正在运行的非空闲进程。

**Post-Condition**:
- 若 `proc->time_slice > 0`，将其减 `1`。
- 递减后若 `proc->time_slice <= 0`，将 `proc->need_resched` 置为 `1`。

**Requirements**:
- 不得在 `stride_proc_tick` 中直接调用 `schedule()`。
- `stride_sched_class.name` 必须为 `"stride_scheduler"`。
- `sched_init()` 默认绑定 `&stride_sched_class`。
````

#### 实现迭代过程

本模块的实现经历了 1 次代码生成与联调排错过程如下：

---

##### 第一次迭代

**遇到的问题：**
- 首次执行 `make grade` 时并非 Stride 实现出错，而是在编译前序模块 `kern/mm/kmalloc.c:92` 时触发 `riscv64-unknown-elf-gcc` 15.1.0 的硬错误：`-Wint-conversion`（`passing argument 1 of 'kva2page' makes pointer from integer without a cast`）。经 `git log` 定位，提交 `492e6eb` 同步前序代码时将 `free_pages(kva2page((void *)kva), 1 << order);` 回退为 `kva2page(kva)`。
- 核对模块二 `default_sched.c` 时发现 `RR_enqueue`/`RR_proc_tick` 对有符号 `time_slice` 仅判断了 `== 0`，`RR_dequeue` 未断言 `rq->proc_num > 0`。

**问题解决策略：**
- 恢复 `kern/mm/kmalloc.c:92` 的 `(void *)kva` 强制类型转换，并确认全工程再无其他编译错误。
- 在 `default_sched.c` 中补充 `time_slice <= 0` 与 `rq->proc_num > 0` 防御检查。
- 严格遵循预先在提示词中锁定的 `skew_heap_merge` 返回值契约（`comp == -1`）、`stride_init` 显式赋值 `max_time_slice` 以及 `stride_dequeue` 清零 `proc->rq = NULL` 等关键约束。

**最终结果：**
- ✅ 编译通过，零新增警告
- ✅ `make grade` 首次运行即通过（`Total Score: 60/60`）
- ✅ `priority` 用户程序在 QEMU 中正确按 Stride 权重调度并正常回收退出

**关键改进点总结：**
1. 在 `[RELY]` 中提前指出 `skew_heap_merge` 精确检查 `comp(a, b) == -1`，避免了直接返回 `c` 导致斜堆退化或排序错误。
2. 在 `[RELY]` 中注明注入测试对 `test_rq` 清零后再调用 `stride_init`，确保 `max_time_slice` 被显式初始化。
3. 在 `[SPECIFICATION]` 中覆盖了 `priority == 0` 除零保护与 `BIG_STRIDE / priority == 0` 兜底为 `1`。

#### 报告要求回答

**1. 提示词如何描述 Stride 调度规则、运行队列数据结构、stride 溢出处理和调度框架接口？AI 生成结果是否满足要求？**

| 关键维度 | 提示词中的描述 | AI 生成结果与核对 |
| :--- | :--- | :--- |
| **Stride 调度规则** | 在 `stride_pick_next` 规格中明确按 `BIG_STRIDE / lab6_priority` 递增步长，并分别用 Case 2/3 约定 `priority == 0` 与步长为 `0` 的边界处理。 | 已满足：`stride_pick_next` 对 `priority == 0` 取 `BIG_STRIDE`，对除法结果为 `0` 兜底为 `1`，再执行 `p->lab6_stride += step`。 |
| **运行队列数据结构** | 在 `[RELY]` 中给出 `struct run_queue` 与 `skew_heap_*` 真实签名，指出 `comp(a, b) == -1` 的精确匹配要求，并用 `USE_SKEW_HEAP` 支持斜堆/链表双分支。 | 已满足：默认启用斜堆 `USE_SKEW_HEAP = 1`，入队/出队维护 `lab6_run_pool`、`rq` 与 `proc_num`，出队后重新 `skew_heap_init`；同时保留链表退化分支。 |
| **stride 溢出处理** | 在 `proc_stride_comp_f` 规格中定义 `BIG_STRIDE = 0x7FFFFFFF` 并要求按 `(int32_t)(p->lab6_stride - q->lab6_stride)` 比较，严格返回 `1`/`0`/`-1`。 | 已满足：在任意两进程 stride 差值不超过 `BIG_STRIDE`（即 $2^{31}-1$）时，32 位无符号减法后强转为 `int32_t` 的符号仍准确反映大小关系，完美消除无符号回绕。 |
| **调度框架接口** | 在 `[GUARANTEE]` 中列出 6 个 `static` 函数、`stride_sched_class`（名称 `"stride_scheduler"`）以及 `sched_init()` 绑定，且禁止破坏 `default_sched.h` 锚点与 `Makefile`。 | 已满足：`make grade` 注入测试 `[Test RR Scheduler] PASS` 与 `[Test Stride Scheduler] PASS` 均通过，总分 `60/60`。 |

**2. 简要证明：经过足够多时间片后，每个进程分配到的时间片数目与优先级成正比**

设系统中共有 $m$ 个持续可运行的进程，优先级分别为 $p_1, p_2, \dots, p_m > 0$，对应的步长为 $s_i = \frac{B}{p_i}$（其中 $B = \text{BIG\_STRIDE}$），忽略整数截断误差。

1. **Stride 差值有界性**：每次调度总是选择当前 stride 最小的进程 $k$ 执行一个时间片，并将其 stride 增加 $s_k \le B$。因此在任意时刻，任意两个进程 $i, j$ 的 stride 差值满足（否则在 $i$ 超过 $j$ 超过 $B$ 之前，较小的 $j$ 必然会被优先选中）：
   $$|S_i - S_j| \le \max_{k} s_k \le B$$
2. **与运行次数的关系**：设经过总计 $T$ 个时间片后，进程 $i$ 被调度了 $n_i$ 次，忽略初始偏置，有 $S_i = n_i s_i = n_i \cdot \frac{B}{p_i}$。代入有界不等式得：
   $$\left|\frac{n_i B}{p_i} - \frac{n_j B}{p_j}\right| \le B \implies \left|\frac{n_i}{p_i} - \frac{n_j}{p_j}\right| \le 1$$
3. **渐近比例关系**：由此可知任意两进程获得的时间片数与优先级之比仅相差不超过 1 个归一化单位：
   $$\left|\frac{n_i}{n_j} - \frac{p_i}{p_j}\right| \le \frac{p_i}{n_j}$$
   当总时间片数 $T \to \infty$（各进程 $n_j \to \infty$）时，误差项 $\frac{p_i}{n_j} \to 0$，即：
   $$\lim_{T \to \infty} \frac{n_i}{n_j} = \frac{p_i}{p_j}$$

**结合本次 `priority` 实测数据的直观印证**：`user/priority.c` 在 `MAX_TIME = 2000ms`（约 40 个 50ms 时间片）下实测 5 个子进程（优先级 1~5）的 `acc` 为 `492000 : 724000 : 976000 : 1220000 : 1480000`，正好对应 `4, 6, 8, 10, 12` 个时间片：
- 因 `fork()` 后的子进程在首个时间片内才调用 `lab6_setpriority(i+1)`，首轮 5 个子进程均以 `alloc_proc()` 赋予的默认优先级 `1` 计步，各占 1 个初始时间片（`+1, +1, +1, +1, +1`）。
- 随后 2 个完整周期共 30 个时间片严格按 `1:2:3:4:5` 分配（`+2, +4, +6, +8, +10`）。
- 在 `2010ms` 截止时恰好位于第 3 周期开头（各运行 1 片，`+1, +1, +1, +1, +1`），因此最终总数为 `4:6:8:10:12`，原始比值取整输出 `sched result: 1 1 2 2 3`；但相邻优先级增量均稳定在约 `244,000`（恰好 2 个时间片），扣除首尾各 1 个均等片后为 `248000 : 480000 : 732000 : 976000 : 1236000` ≈ **`1.00 : 1.94 : 2.95 : 3.94 : 4.98`**，清晰验证了 Stride 的按比例分配特性。

---

### Challenge 1：实现 FIFO 调度算法与多调度器定量对比

**负责人：** 2410550-杨博

#### 模块功能描述

**涉及文件与主要接口：**

```c
// kern/schedule/default_sched.h
extern struct sched_class fifo_sched_class;

// kern/schedule/default_sched_fifo.c（新增）
static void FIFO_init(struct run_queue *rq);
static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *FIFO_pick_next(struct run_queue *rq);
static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class fifo_sched_class;

// kern/schedule/sched.c
void sched_init(void); // 通过 SCHED_RR / SCHED_FIFO 宏切换，默认 Stride

// user/schedbench.c（新增）
int main(void);
```

**功能说明：**

1. **非抢占式 FIFO（FCFS）调度器**：复用 `run_queue.run_list` 双向链表实现先进先出。进程入队挂到队尾，`FIFO_pick_next` 取队首；与 RR 的关键区别在于 `FIFO_proc_tick` 为空操作，不递减时间片也不置 `need_resched`，当前进程一直独占 CPU 直到主动退出、阻塞或调用 `yield()`。
2. **编译期算法切换**：在 `sched_init()` 中增加 `#if defined(SCHED_RR)` / `#elif defined(SCHED_FIFO)` 条件编译分支，默认绑定 `&stride_sched_class`。切换测试时执行 `make clean` 后传入对应 `DEFS` 即可，无需改动 `Makefile`。
3. **定量对比基准 `user/schedbench.c`**：父进程以优先级 `10` 记录 `t0 = gettime_msec()` 并依次创建 5 个子进程，工作量为 `{2400000, 400000, 1200000, 400000, 800000}`（长任务最先到达以暴露 FIFO 的护航效应），优先级为 `{1, 5, 2, 4, 3}`（体现 Stride 的权重倾向）。各子进程测量首次运行时间 `resp` 与完成时间 `turn`，父进程汇总计算 `makespan`、`avg_resp`、`avg_turn`。

#### 最终提示词

完整四段式提示词已同步汇总于 [prompt.md](./prompt.md) 的 `# Challenge 1` 章节：

````markdown
[PROMPT]

**任务**：完成 Lab 6 Challenge 1，在现有调度器框架下新增非抢占式 FIFO（FCFS）调度算法，提供编译期调度算法切换开关，并编写用户态基准程序定量对比 FIFO、RR、Stride 三种调度算法：
1. 修改 `kern/schedule/default_sched.h`，导出 `fifo_sched_class` 声明。
2. 新建 `kern/schedule/default_sched_fifo.c`，实现非抢占式 FIFO 调度器并定义 `fifo_sched_class`。
3. 修改 `kern/schedule/sched.c` 的 `sched_init()`，支持通过编译宏 `SCHED_RR`、`SCHED_FIFO` 切换调度算法，未指定时默认使用 `stride_sched_class`。
4. 新建 `user/schedbench.c`，设计混合长短任务与多优先级工作负载，统计并输出各子进程及全局的响应时间、周转时间与总完成时间（makespan）。

**操作要求**：
1. 必须直接修改或创建项目中的实际文件。
2. 在新建文件与改动处标注 `//lab6 challenge1 2410550`。
3. 不修改 `Makefile`（利用其自动扫描 `kern/schedule/*.c` 与 `user/*.c` 的机制），不破坏 `tools/inject.py` 注入规则，确保默认配置下 `make grade` 仍为 60/60。
4. 保留 `default_sched.c` 和 `default_sched_stride.c` 的原有行为。

**输出要求**：
直接进行文件操作，按 `[RELY]`、`[GUARANTEE]`、`[SPECIFICATION]` 完成实现，并说明如何通过编译宏分别运行 FIFO、RR、Stride 进行定量对比。

[RELY]

// 调度框架定义（kern/schedule/sched.h）
#define MAX_TIME_SLICE 5
struct sched_class { name, init, enqueue, dequeue, pick_next, proc_tick };
struct run_queue { run_list, proc_num, max_time_slice, lab6_run_pool };

// 外部调度类声明（kern/schedule/default_sched.h）
extern struct sched_class default_sched_class;
extern struct sched_class stride_sched_class;

// 进程控制块与链表接口
struct proc_struct 中的 rq、run_link、time_slice；
list_init(), list_add_before(), list_del_init(), list_next(), le2proc(), assert();

// 用户态接口（user/libs/ulib.h, user/libs/stdio.h）
int fork(void);
int waitpid(int pid, int *store);
void exit(int error_code);
int getpid(void);
unsigned int gettime_msec(void);
void lab6_setpriority(uint32_t priority);
int kill(int pid);
int cprintf(const char *fmt, ...);

[GUARANTEE]

必须实现或修改的接口：

```c
// kern/schedule/default_sched.h
extern struct sched_class fifo_sched_class;

// kern/schedule/default_sched_fifo.c
static void FIFO_init(struct run_queue *rq);
static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *FIFO_pick_next(struct run_queue *rq);
static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class fifo_sched_class;

// kern/schedule/sched.c
void sched_init(void); // 支持 SCHED_RR / SCHED_FIFO，默认 Stride

// user/schedbench.c
int main(void);
```

[SPECIFICATION]

## FIFO_init / FIFO_enqueue / FIFO_dequeue / FIFO_pick_next / FIFO_proc_tick

**Pre-Condition**:
- 运行队列与进程控制块遵循 `sched.h` 和 `proc.h` 的定义。

**Post-Condition**:
- `FIFO_init`：初始化 `run_list`、`proc_num = 0`、`max_time_slice = MAX_TIME_SLICE`、`lab6_run_pool = NULL`。
- `FIFO_enqueue`：断言 `list_empty(&(proc->run_link)) && proc->rq == NULL`，用 `list_add_before` 插入 `run_list` 队尾，重置 `time_slice = rq->max_time_slice`，设置 `proc->rq = rq` 并将 `proc_num` 加 `1`。
- `FIFO_dequeue`：断言 `!list_empty(&(proc->run_link)) && proc->rq == rq && rq->proc_num > 0`，调用 `list_del_init` 摘链，清零 `proc->rq = NULL` 并将 `proc_num` 减 `1`。
- `FIFO_pick_next`：队列非空时返回队首进程，为空时返回 `NULL`，不修改队列。
- `FIFO_proc_tick`：保持为空操作，不递减时间片、不置位 `need_resched`，实现非抢占式 FCFS（运行进程独占 CPU 直至退出、阻塞或主动 `yield()`）。
- `fifo_sched_class.name` 设为 `"FIFO_scheduler"`。

## sched_init 调度算法切换

**Post-Condition**:
- 定义 `SCHED_RR` 时绑定 `&default_sched_class`。
- 定义 `SCHED_FIFO` 时绑定 `&fifo_sched_class`。
- 未定义上述宏时默认绑定 `&stride_sched_class`。

## user/schedbench.c 基准程序

**Pre-Condition**:
- 系统支持 `fork`、`waitpid`、`gettime_msec` 和 `lab6_setpriority`。

**Post-Condition**:
- 父进程设置高优先级（`10`）记录起始时间 `t0`，按顺序 `fork` 5 个子进程。
- 子进程工作量设为长任务最先到达、短任务紧随其后（以暴露 FIFO 的护航效应），同时分配不同优先级（`{1, 5, 2, 4, 3}`）以体现 Stride 的按权调度效果。
- 工作量规模应使总 makespan 处于 1.5~3 秒范围（远大于 10ms 时钟粒度），以便稳定区分不同策略的响应时间与周转时间差异。
- 每个子进程记录首次执行时间 `first_run` 与完成时间 `finish`，打印 `resp = first_run - t0`、`turn = finish - t0`，并将两者编码为 `(int)((resp << 16) | (turn & 0xFFFF))` 通过 `exit()` 返回父进程。
- 父进程回收全部子进程后输出汇总指标：`makespan`、`avg_resp`、`avg_turn`。
````

#### 实现迭代过程

本模块经历了 2 次迭代：

- **第一次迭代**：`default_sched_fifo.c` 一次编译通过，但初版 `schedbench.c` 的工作量设为 `{60000, 10000, 30000, 10000, 20000}`，在 QEMU 中总耗时仅 `makespan = 70 ms`（仅 7 个 10ms 时钟滴答），接近时钟分辨率下限，难以充分反映时间片轮转与步长权重的长期差异。
- **第二次迭代**：将 `workloads` 等比放大 40 倍至 `{2400000, 400000, 1200000, 400000, 800000}`，总耗时提升至约 `2.1s`（约 40 余个时间片），三类调度算法在响应时间与周转时间上的特征差异清晰显现。

#### 定量对比分析与适用范围

在 QEMU 同一工作负载下（`child 0→4` 工作量 `{2400000, 400000, 1200000, 400000, 800000}`，优先级 `{1, 5, 2, 4, 3}`，切换前执行 `make clean`）测得如下数据：

| 调度算法 | makespan (ms) | avg_resp (ms) | avg_turn (ms) | 各子进程 `(resp, turn)` ms（child 0→4） |
| :--- | :---: | :---: | :---: | :--- |
| **FIFO (FCFS)** | 2130 | 1118 | 1542 | `(10, 990)`, `(990, 1150)`, `(1150, 1640)`, `(1640, 1800)`, `(1800, 2130)` |
| **RR** | 2120 | 100 | 1350 | `(0, 2120)`, `(50, 810)`, `(100, 1620)`, `(150, 860)`, `(200, 1340)` |
| **Stride** | 2160 | 100 | 1196 | `(200, 2160)`, `(150, 660)`, `(100, 1410)`, `(50, 680)`, `(0, 1070)` |

**定量结论与对比分析：**

1. **FIFO 护航效应显著**：总完成时间（`makespan`）三者基本一致（约 2.12~2.16s），但 FIFO 下长任务 `child 0` 独占 CPU 运行至 `990ms`，导致后续短任务 `child 1/3` 分别等待 `990ms` 与 `1640ms` 才首次响应，平均响应时间高达 `1118ms`、平均周转时间 `1542ms`。
2. **RR 显著改善响应性**：抢占式时间片轮转将平均响应时间从 `1118ms` 降至 `100ms`（**降低 91.1%**），所有进程在 `200ms` 内均获得首次执行，杜绝饥饿；因不区分优先级，平均周转时间为 `1350ms`（较 FIFO 降低 **12.5%**）。
3. **Stride 兼顾响应性与加权周转**：在保持 `avg_resp = 100ms` 的同时，高优先级短任务 `child 1`（prio 5）与 `child 3`（prio 4）率先在 `660ms` / `680ms` 完成，使平均周转时间降至 `1196ms`（较 FIFO **降低 22.4%**，较 RR **降低 11.4%**）。`makespan` 略增 `40ms` 源于斜堆维护与更多次上下文切换的轻微开销。

| 调度算法 | 优点 | 缺点 | 适用场景 |
| :--- | :--- | :--- | :--- |
| **FIFO** | 实现最简、上下文切换开销最低 | 存在严重护航效应、响应时间差、不支持优先级 | 纯批处理、任务时长相近且无交互要求的后台作业 |
| **RR** | 公平、无饥饿、交互响应好 | 无法区分进程优先级，高优先级任务无额外带宽 | 通用分时操作系统、交互式桌面或均等权重的服务请求 |
| **Stride** | 响应性好、可确定性地按权重精确分配 CPU | 优先队列（斜堆）维护与调参开销略高 | 需要服务质量（QoS）、多租户/容器按权重隔离 CPU 的场景 |

---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

**测试截图：**

模块二 Round Robin 注入测试（`[Test RR Scheduler] PASS`）与默认用户程序运行结果：

![RR 注入测试](./images/lab6_rr_unit.png)

`priority` 程序在 RR 调度器下的运行输出：

![RR priority 运行](./images/lab6_rr_test.png)

说明：模块二只实现 RR 时，注入脚本会同时调用 Stride 调度器测试，因此本地验证 RR 时在临时副本中为空缺的 Stride 模块提供了占位符号并跳过 Stride 断言，确认 RR 的初始化、入队、选取、时钟节拍和出队全部通过。模块三（Stride）合并后，注入测试与完整 `make grade` 全部通过（`Total Score: 60/60`）；下图为 Stride 调度下 `priority` 程序的运行输出。

**模块三（Stride Scheduling）与完整 `make grade` 验证输出（2410550-杨博）：**

```text
lab6 injection complete
priority:                (1.0s)
  -check result:                               -RR Scheduler:                             OK
  -Stride Scheduler:                         OK
OK
  -check output:                             OK
Total Score: 60/60
```

**QEMU 运行 `priority`（默认 `stride_scheduler`）输出：**

```text
sched class: stride_scheduler
++ setup timer interrupts
kernel_execve: pid = 2, name = "priority".
set priority to 6
main: fork ok,now need to wait pids.
set priority to 5
set priority to 4
set priority to 3
set priority to 2
set priority to 1
child pid 7, acc 1480000, time 2010
child pid 6, acc 1220000, time 2010
child pid 5, acc 976000, time 2010
child pid 4, acc 724000, time 2010
child pid 3, acc 492000, time 2010
main: pid 3, acc 492000, time 2010
main: pid 4, acc 724000, time 2010
main: pid 5, acc 976000, time 2010
main: pid 6, acc 1220000, time 2010
main: pid 7, acc 1480000, time 2010
main: wait pids over
sched result: 1 1 2 2 3
all user-mode processes have quit.
init check memory pass.
```

![Stride priority 运行](./images/lab6_stride_test.png)

**Challenge 1：`schedbench` 在 FIFO / RR / Stride 下的 QEMU 对比输出（2410550-杨博）：**

- **FIFO (`make clean && make "DEFS=-DSCHED_FIFO -DTEST=schedbench -DTESTSTART=_binary_obj___user_schedbench_out_start -DTESTSIZE=_binary_obj___user_schedbench_out_size"`)**：

```text
sched class: FIFO_scheduler
++ setup timer interrupts
kernel_execve: pid = 2, name = "schedbench".
set priority to 10
schedbench: start t0=0
set priority to 1
child 0 (pid 3, work 2400000, prio 1): first=10, finish=990, resp=10, turn=990
set priority to 5
child 1 (pid 4, work 400000, prio 5): first=990, finish=1150, resp=990, turn=1150
set priority to 2
child 2 (pid 5, work 1200000, prio 2): first=1150, finish=1640, resp=1150, turn=1640
set priority to 4
child 3 (pid 6, work 400000, prio 4): first=1640, finish=1800, resp=1640, turn=1800
set priority to 3
child 4 (pid 7, work 800000, prio 3): first=1800, finish=2130, resp=1800, turn=2130
schedbench summary: makespan=2130 ms, avg_resp=1118 ms, avg_turn=1542 ms
all user-mode processes have quit.
init check memory pass.
```

- **RR (`make clean && make "DEFS=-DSCHED_RR -DTEST=schedbench -DTESTSTART=_binary_obj___user_schedbench_out_start -DTESTSIZE=_binary_obj___user_schedbench_out_size"`)**：

```text
sched class: RR_scheduler
++ setup timer interrupts
kernel_execve: pid = 2, name = "schedbench".
set priority to 10
schedbench: start t0=0
set priority to 1
set priority to 5
set priority to 2
set priority to 4
set priority to 3
child 1 (pid 4, work 400000, prio 5): first=50, finish=810, resp=50, turn=810
child 3 (pid 6, work 400000, prio 4): first=150, finish=860, resp=150, turn=860
child 4 (pid 7, work 800000, prio 3): first=200, finish=1340, resp=200, turn=1340
child 2 (pid 5, work 1200000, prio 2): first=100, finish=1620, resp=100, turn=1620
child 0 (pid 3, work 2400000, prio 1): first=0, finish=2120, resp=0, turn=2120
schedbench summary: makespan=2120 ms, avg_resp=100 ms, avg_turn=1350 ms
all user-mode processes have quit.
init check memory pass.
```

- **Stride (`make clean && make build-schedbench`)**：

```text
sched class: stride_scheduler
++ setup timer interrupts
kernel_execve: pid = 2, name = "schedbench".
set priority to 10
schedbench: start t0=0
set priority to 3
set priority to 4
set priority to 2
set priority to 5
set priority to 1
child 1 (pid 4, work 400000, prio 5): first=150, finish=660, resp=150, turn=660
child 3 (pid 6, work 400000, prio 4): first=50, finish=680, resp=50, turn=680
child 4 (pid 7, work 800000, prio 3): first=0, finish=1070, resp=0, turn=1070
child 2 (pid 5, work 1200000, prio 2): first=100, finish=1410, resp=100, turn=1410
child 0 (pid 3, work 2400000, prio 1): first=200, finish=2160, resp=200, turn=2160
schedbench summary: makespan=2160 ms, avg_resp=100 ms, avg_turn=1196 ms
all user-mode processes have quit.
init check memory pass.
```

---

## 六、实验总结与收获

### 对操作系统的理解

**1. 本实验的重要知识点及与 OS 原理的对应关系**

- **调度器框架与策略分离**：本实验用 `struct sched_class` 的五个函数指针（`init/enqueue/dequeue/pick_next/proc_tick`）把通用调度流程与具体算法解耦，`sched.c` 只依赖统一接口。OS 原理中的“调度器/调度策略”模块化思想与此一致；差异在于本实验只有一个全局 `__rq`、单核，OS 原理中通常每个 CPU 有独立运行队列，并需要负载均衡与核间同步。
- **时间片轮转（RR）**：本实验每个进程 `time_slice = MAX_TIME_SLICE`（5 个 tick），时钟中断调用 `sched_class_proc_tick` 递减时间片，耗尽置 `need_resched`，在 trap 返回用户态前触发 `schedule()`，进程重新入队尾。对应 OS 原理的时间片轮转调度；OS 原理中时间片大小会动态调整，并有优先级/多级反馈队列。
- **Stride 比例调度**：每个进程按 `pass = BIG_STRIDE / priority` 增长 stride，每次选 stride 最小的进程运行，长期 CPU 时间与优先级成正比。对应 OS 原理中的加权公平调度（如 CFS 用 `vruntime` 加红黑树）；本实验用 32 位整数和斜堆实现，是简化的确定性方案。
- **进程状态与调度衔接**：`PROC_RUNNABLE/SLEEPING/ZOMBIE`、`wakeup_proc` 入队、`schedule` 中切换 `current`/页表/`switch_to`，以及时钟中断触发抢占，对应 OS 原理中的就绪/阻塞/运行状态转换与抢占式调度。OS 原理中还有等待队列、优先级继承、实时调度等更复杂机制。
- **系统调用与特权级（前序实验）**：用户程序通过 `ecall` 从 U 态进入 S 态，`__alltraps` 保存 trapframe，`syscall` 按调用号分发，`sret` 返回用户态；这与 OS 原理中“用户态/内核态隔离 + 系统调用接口”相对应，但本实验没有完整的权限检查与用户指针验证（仅部分 `user_mem_check`）。

**2. OS 原理中重要但本实验未覆盖的知识点**

- 多处理器调度（SMP）：每核独立运行队列、负载均衡、CPU 亲和性、IPI 核间唤醒。
- 优先级反转与优先级继承、实时调度（EDF/RM）。
- 多级反馈队列、CFS 的 vruntime 红黑树实现（Challenge 2 仅为可选）。
- 完整的按需分页与页面置换（swap）；本实验缺页处理与 COW 只在 Challenge 中部分实现。
- 文件系统与 I/O 调度、信号与进程间通信、完整的同步原语（信号量、管程）和死锁处理。
- 用户态线程、内核线程与用户进程的完整模型差异，以及进程创建后的资源限制（cgroup 等）。

### AI 协作开发的经验

- 四段式提示词（PROMPT/RELY/GUARANTEE/SPECIFICATION）能显著减少 AI 猜错接口和文件位置；把真实的 `struct sched_class`、`run_queue`、`proc_struct` 字段和函数签名放进 `[RELY]`，把每个函数的 Pre/Post-Condition 和边界情况写进 `[SPECIFICATION]`，生成代码更贴近工程。
- 必须用测试结果反推问题：RR 的 `max_time_slice` 初始化和 `dequeue` 清 `rq`、Stride 的 `skew_heap` 比较函数返回 `-1/0/1` 约定、`BIG_STRIDE` 溢出比较、`priority` 运行结果，都是通过注入测试与 QEMU 实际运行发现并修正的。
- 分模块迭代比一次性让 AI 写全部代码更可靠；每次只改标记处并保留已有模块，出错时先看断言/输出和代码行号，再修改提示词，而不是盲目重写。
- 还要注意环境适配问题（GCC 15 的 `-Wint-conversion`、`entry.S` 恒等映射、ld 参数），这些不是算法本身的问题，但会阻断测试，需要单独排查并在报告中说明。

---
