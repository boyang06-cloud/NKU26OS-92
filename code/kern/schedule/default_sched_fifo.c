#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

//lab6 challenge1 2410550
// Challenge 1: 非抢占式 FIFO (FCFS) 调度算法
// 按入队先后顺序调度，运行中的进程不因时钟中断被抢占，直到退出、阻塞或主动 yield

// 初始化 FIFO 运行队列
static void
FIFO_init(struct run_queue *rq)
{
    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_run_pool = NULL;
}

// 将进程插入运行队列尾部，并同步队列指针与进程计数
static void
FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(list_empty(&(proc->run_link)) && proc->rq == NULL);
    list_add_before(&(rq->run_list), &(proc->run_link));
    proc->time_slice = rq->max_time_slice;
    proc->rq = rq;
    rq->proc_num++;
}

// 将进程从运行队列摘下，清空 proc->rq 并减少进程计数
static void
FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(!list_empty(&(proc->run_link)) && proc->rq == rq && rq->proc_num > 0);
    list_del_init(&(proc->run_link));
    proc->rq = NULL;
    rq->proc_num--;
}

// 选择队首进程运行，队列为空时返回 NULL
static struct proc_struct *
FIFO_pick_next(struct run_queue *rq)
{
    list_entry_t *le = list_next(&(rq->run_list));
    if (le != &(rq->run_list))
    {
        return le2proc(le, run_link);
    }
    return NULL;
}

// 非抢占式 FIFO 不在时钟中断中触发抢占，保持为空操作
static void
FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // 非抢占式 FCFS：不因时间片耗尽触发重调度
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
