#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <assert.h>
#include <error.h>

/* Lab 5 syscall implementations are exercises; report unsupported calls. */
static int sys_unimplemented(uint64_t arg[]) { return -E_UNIMP; }
#define sys_exit sys_unimplemented
#define sys_fork sys_unimplemented
#define sys_wait sys_unimplemented
#define sys_exec sys_unimplemented
#define sys_yield sys_unimplemented
#define sys_kill sys_unimplemented
#define sys_getpid sys_unimplemented
#define sys_putc sys_unimplemented
#define sys_pgdir sys_unimplemented

static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]              sys_exit,
    [SYS_fork]              sys_fork,
    [SYS_wait]              sys_wait,
    [SYS_exec]              sys_exec,
    [SYS_yield]             sys_yield,
    [SYS_kill]              sys_kill,
    [SYS_getpid]            sys_getpid,
    [SYS_putc]              sys_putc,
    [SYS_pgdir]             sys_pgdir,
};

#define NUM_SYSCALLS        ((sizeof(syscalls)) / (sizeof(syscalls[0])))

//lab5 function1 YOUR CODE
