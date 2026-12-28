#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <stdio.h>
#include <assert.h>
#include <default_sched.h>

// the list of timer
static list_entry_t timer_list;

// 模块一独立编译时，尚未提供默认调度类，沿用 Lab4 的进程链表。
#pragma weak default_sched_class
static struct sched_class *sched_class;

static struct run_queue *rq;

static inline void
sched_class_enqueue(struct proc_struct *proc)
{
    if (proc != idleproc && sched_class != NULL)
    {
        sched_class->enqueue(rq, proc);
    }
}

static inline void
sched_class_dequeue(struct proc_struct *proc)
{
    sched_class->dequeue(rq, proc);
}

static inline struct proc_struct *
sched_class_pick_next(void)
{
    return sched_class->pick_next(rq);
}

void sched_class_proc_tick(struct proc_struct *proc)
{
    if (proc != idleproc && sched_class != NULL)
    {
        sched_class->proc_tick(rq, proc);
    }
    else
    {
        // 空闲进程或尚未接入调度类时，沿用 Lab5 的节拍处理。
        proc->need_resched = 1;
    }
}

static struct run_queue __rq;

void sched_init(void)
{
    list_init(&timer_list);

//lab6 function3 & challenge1 2410550
// 编译期选择调度算法：默认 Stride，可通过 -DSCHED_RR / -DSCHED_FIFO 切换
#if defined(SCHED_RR)
    sched_class = &default_sched_class;
#elif defined(SCHED_FIFO)
    sched_class = &fifo_sched_class;
#else
    sched_class = &stride_sched_class;
#endif
    if (sched_class == NULL)
    {
        cprintf("sched class: Lab4 process list (module 1)\n");
        return;
    }

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}

void wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE)
        {
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
            if (proc != current)
            {
                sched_class_enqueue(proc);
            }
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}

// Lab4: 从当前进程之后开始查找可运行进程，至多遍历一圈。
static struct proc_struct *lab4_pick_next(void)
{
    list_entry_t *start = (current == idleproc) ? &proc_list : &current->list_link;
    list_entry_t *le = start;
    struct proc_struct *next = NULL;

    do
    {
        le = list_next(le);
        if (le != &proc_list)
        {
            struct proc_struct *proc = le2proc(le, list_link);
            if (proc->state == PROC_RUNNABLE)
            {
                next = proc;
                break;
            }
        }
    } while (le != start);
    return next;
}

// 保留 Lab4 的关中断保护，进程选择交给当前调度类。
void schedule(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        current->need_resched = 0;
        if (current->state == PROC_RUNNABLE)
        {
            sched_class_enqueue(current);
        }

        struct proc_struct *next;
        if (sched_class == NULL)
        {
            next = lab4_pick_next();
        }
        else
        {
            next = sched_class_pick_next();
            if (next != NULL)
            {
                sched_class_dequeue(next);
            }
        }
        if (next == NULL)
        {
            next = idleproc;
        }
        assert(next->state == PROC_RUNNABLE && next->rq == NULL);
        next->runs++;
        proc_run(next);
    }
    local_intr_restore(intr_flag);
}
