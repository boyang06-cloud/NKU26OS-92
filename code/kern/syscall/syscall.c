#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <error.h>
#include <vmm.h>

//lab5 function1 2411210
// 进程控制属于模块四；弱引用允许该模块尚未实现时保持可编译。
extern int do_yield(void) __attribute__((weak));
extern int do_kill(int pid) __attribute__((weak));

static int sys_exit(uint64_t arg[]) { return do_exit((int)arg[0]); }
static int sys_fork(uint64_t arg[])
{
    // 模块三完成用户地址空间复制前，不允许触发旧版 copy_mm 的断言。
    if (current->mm != NULL) return -E_UNIMP;
    return do_fork(0, current->tf->gpr.sp, current->tf);
}
static int sys_wait(uint64_t arg[]) { return do_wait((int)arg[0], (int *)arg[1]); }
static int sys_exec(uint64_t arg[])
{
    return do_execve((const char *)arg[0], (size_t)arg[1],
                     (unsigned char *)arg[2], (size_t)arg[3]);
}
static int sys_yield(uint64_t arg[]) { return do_yield ? do_yield() : -E_UNIMP; }
static int sys_kill(uint64_t arg[]) { return do_kill ? do_kill((int)arg[0]) : -E_UNIMP; }
static int sys_getpid(uint64_t arg[]) { return current->pid; }
static int sys_putc(uint64_t arg[]) { cputchar((int)arg[0]); return 0; }
static void dump_user_pgdir(pde_t *table, int level, uintptr_t base)
{
    for (size_t i = 0; i < 512; i++) {
        pte_t pte = table[i];
        if (!(pte & PTE_V)) continue;
        uintptr_t va = base | ((uintptr_t)i << (12 + 9 * level));
        if (va >= USERTOP) break;
        if (pte & (PTE_R | PTE_W | PTE_X)) {
            if (pte & PTE_U) cprintf("va %p pte %p level %d\n", va, pte, level);
        } else if (level > 0) {
            dump_user_pgdir(page2kva(pde2page(pte)), level - 1, va);
        }
    }
}
static int sys_pgdir(uint64_t arg[])
{
    dump_user_pgdir(current->mm != NULL ? current->mm->pgdir : boot_pgdir_va, 2, 0);
    return 0;
}

static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit] = sys_exit, [SYS_fork] = sys_fork, [SYS_wait] = sys_wait,
    [SYS_exec] = sys_exec, [SYS_yield] = sys_yield, [SYS_kill] = sys_kill,
    [SYS_getpid] = sys_getpid, [SYS_putc] = sys_putc, [SYS_pgdir] = sys_pgdir,
};

void syscall(void)
{
    struct trapframe *tf = current->tf;
    uintptr_t num = tf->gpr.a0;
    uint64_t arg[] = {tf->gpr.a1, tf->gpr.a2, tf->gpr.a3,
                      tf->gpr.a4, tf->gpr.a5};
    int ret = -E_INVAL;
    if (num < sizeof(syscalls) / sizeof(syscalls[0]) && syscalls[num] != NULL)
        ret = syscalls[num](arg);
    // exec 成功会重置当前 trapframe；其返回值仍应放在新现场的 a0。
    tf->gpr.a0 = ret;
}
