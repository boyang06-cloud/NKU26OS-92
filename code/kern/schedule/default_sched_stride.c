#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2410550
// Stride Scheduling 调度器：使用斜堆维护最小 stride 进程，按优先级分配 CPU 时间

#define USE_SKEW_HEAP 1
#define BIG_STRIDE 0x7FFFFFFF

// 比较两个斜堆节点对应进程的 stride，按 32 位有符号差值处理溢出
// 严格返回 1 / 0 / -1，以匹配 skew_heap_merge 中 comp(a, b) == -1 的判断
static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    int32_t c = (int32_t)(p->lab6_stride - q->lab6_stride);
    if (c > 0)
        return 1;
    else if (c == 0)
        return 0;
    else
        return -1;
}

// 初始化 Stride 运行队列（链表头、斜堆根、进程计数与最大时间片）
static void
stride_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// 将进程加入运行队列（默认插入斜堆），并在时间片无效时重置为最大值
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == NULL);
#if USE_SKEW_HEAP
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool, &(proc->lab6_run_pool), proc_stride_comp_f);
#else
    assert(list_empty(&(proc->run_link)));
    list_add_before(&(rq->run_list), &(proc->run_link));
#endif
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    proc->rq = rq;
    rq->proc_num++;
}

// 将进程从运行队列移除，重置斜堆节点并清空 proc->rq
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && rq->proc_num > 0);
#if USE_SKEW_HEAP
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool, &(proc->lab6_run_pool), proc_stride_comp_f);
    skew_heap_init(&(proc->lab6_run_pool));
#else
    assert(!list_empty(&(proc->run_link)));
    list_del_init(&(proc->run_link));
#endif
    proc->rq = NULL;
    rq->proc_num--;
}

// 选出当前 stride 最小的进程，并按 BIG_STRIDE / priority 更新其 stride
// 队列为空返回 NULL；对 priority == 0 与整数除法结果为 0 的情况做兜底
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
#if USE_SKEW_HEAP
    if (rq->lab6_run_pool == NULL)
    {
        return NULL;
    }
    struct proc_struct *p = le2proc(rq->lab6_run_pool, lab6_run_pool);
#else
    list_entry_t *le = list_next(&(rq->run_list));
    if (le == &(rq->run_list))
    {
        return NULL;
    }
    struct proc_struct *p = le2proc(le, run_link);
    while ((le = list_next(le)) != &(rq->run_list))
    {
        struct proc_struct *q = le2proc(le, run_link);
        if ((int32_t)(p->lab6_stride - q->lab6_stride) > 0)
        {
            p = q;
        }
    }
#endif
    uint32_t step = (p->lab6_priority == 0) ? BIG_STRIDE : (BIG_STRIDE / p->lab6_priority);
    if (step == 0)
    {
        step = 1;
    }
    p->lab6_stride += step;
    return p;
}

// 处理时钟节拍：递减当前进程剩余时间片，耗尽时置位 need_resched
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0)
    {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
