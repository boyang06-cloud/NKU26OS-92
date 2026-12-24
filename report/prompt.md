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
