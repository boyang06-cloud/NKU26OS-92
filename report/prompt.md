# 模块一

## 任务一：更新进程控制块初始化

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

## 任务二：更新时钟中断处理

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

# 模块二

````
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


# 模块三：Stride Scheduling 调度算法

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

# Challenge 1：FIFO 调度算法与多调度器定量对比基准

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
