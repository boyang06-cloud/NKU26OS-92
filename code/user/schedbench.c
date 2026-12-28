//lab6 challenge1 2410550
#include <ulib.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define TOTAL 5

// 固定工作量的忙等待循环，用于模拟 CPU 计算耗时
static void
spin_delay(void)
{
    int i;
    volatile int j = 0;
    for (i = 0; i != 200; ++i)
    {
        j = !j;
    }
}

// 调度器定量对比基准：创建 5 个不同工作量与优先级的子进程，统计并汇总响应时间、周转时间和 makespan
int
main(void)
{
    // 长任务最先到达以暴露 FIFO 的护航效应（convoy effect），同时分配不同优先级以体现 Stride 差异
    // 规模约为 2~2.5 秒总耗时（约 40~50 个时间片），以便清晰区分三种调度策略
    const unsigned int workloads[TOTAL] = {2400000, 400000, 1200000, 400000, 800000};
    const uint32_t priorities[TOTAL] = {1, 5, 2, 4, 3};
    int pids[TOTAL];
    int status[TOTAL];
    memset(pids, 0, sizeof(pids));
    memset(status, 0, sizeof(status));

    lab6_setpriority(10);
    unsigned int t0 = gettime_msec();
    cprintf("schedbench: start t0=%d\n", t0);

    for (int i = 0; i < TOTAL; i++)
    {
        if ((pids[i] = fork()) == 0)
        {
            lab6_setpriority(priorities[i]);
            unsigned int first_run = gettime_msec();
            unsigned int iter;
            for (iter = 0; iter < workloads[i]; iter++)
            {
                spin_delay();
            }
            unsigned int finish = gettime_msec();
            unsigned int resp = first_run - t0;
            unsigned int turn = finish - t0;
            cprintf("child %d (pid %d, work %d, prio %d): first=%d, finish=%d, resp=%d, turn=%d\n",
                    i, getpid(), workloads[i], priorities[i], first_run, finish, resp, turn);
            exit((int)((resp << 16) | (turn & 0xFFFF)));
        }
        if (pids[i] < 0)
        {
            goto failed;
        }
    }

    unsigned int sum_resp = 0;
    unsigned int sum_turn = 0;
    for (int i = 0; i < TOTAL; i++)
    {
        waitpid(pids[i], &status[i]);
        unsigned int resp = ((unsigned int)status[i]) >> 16;
        unsigned int turn = ((unsigned int)status[i]) & 0xFFFF;
        sum_resp += resp;
        sum_turn += turn;
    }

    unsigned int makespan = gettime_msec() - t0;
    cprintf("schedbench summary: makespan=%d ms, avg_resp=%d ms, avg_turn=%d ms\n",
            makespan, sum_resp / TOTAL, sum_turn / TOTAL);
    return 0;

failed:
    for (int i = 0; i < TOTAL; i++)
    {
        if (pids[i] > 0)
        {
            kill(pids[i]);
        }
    }
    panic("FAIL: schedbench\n");
}
