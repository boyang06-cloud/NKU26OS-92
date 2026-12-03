#include <stdio.h>
#include <ulib.h>

#define DATA_LEN 2048

static int cow_data[DATA_LEN] = {100, 200, 300, 400};
static int cow_bss[DATA_LEN];
static const int ro_magic = 0x12345678;

static void
test_basic_cow_isolation(void)
{
    int i, pid, code = 0;
    volatile int stack_var = 42;

    for (i = 0; i < DATA_LEN; i++) {
        cow_bss[i] = i + 1000;
    }

    pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        assert(cow_data[0] == 100 && cow_data[3] == 400);
        assert(cow_bss[0] == 1000 && cow_bss[DATA_LEN - 1] == 1000 + DATA_LEN - 1);
        assert(stack_var == 42);

        // 触发 .data、.bss 多页与用户栈的 COW 拷贝
        cow_data[0] = 999;
        cow_data[DATA_LEN - 1] = 888;
        cow_bss[0] = 777;
        cow_bss[DATA_LEN - 1] = 666;
        stack_var = 24;

        assert(cow_data[0] == 999 && cow_data[DATA_LEN - 1] == 888);
        assert(cow_bss[0] == 777 && cow_bss[DATA_LEN - 1] == 666);
        assert(stack_var == 24);
        exit(0);
    }

    assert(waitpid(pid, &code) == 0 && code == 0);
    // 父进程视角的数据应保持原值，随后写入触发 ref==1 原地升级
    assert(cow_data[0] == 100 && cow_data[DATA_LEN - 1] == 0);
    assert(cow_bss[0] == 1000 && cow_bss[DATA_LEN - 1] == 1000 + DATA_LEN - 1);
    assert(stack_var == 42);

    cow_data[0] = 555;
    cow_bss[DATA_LEN - 1] = 444;
    stack_var = 84;
    assert(cow_data[0] == 555 && cow_bss[DATA_LEN - 1] == 444 && stack_var == 84);
}

static void
test_three_way_cow(void)
{
    int pid, gpid, code = 0;
    cow_data[10] = 1111;

    pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        gpid = fork();
        assert(gpid >= 0);
        if (gpid == 0) {
            // 3 进程共享页，孙进程写入：ref 3 -> 2
            assert(cow_data[10] == 1111);
            cow_data[10] = 3333;
            assert(cow_data[10] == 3333);
            exit(0);
        }
        assert(waitpid(gpid, &code) == 0 && code == 0);
        // 子进程写入：ref 2 -> 1
        assert(cow_data[10] == 1111);
        cow_data[10] = 2222;
        assert(cow_data[10] == 2222);
        exit(0);
    }

    assert(waitpid(pid, &code) == 0 && code == 0);
    // 父进程写入：ref == 1 原地升级
    assert(cow_data[10] == 1111);
    cow_data[10] = 1234;
    assert(cow_data[10] == 1234);
}

static void
test_rodata_write_protect(void)
{
    int pid, code = 0;

    pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        volatile int *ro_ptr = (volatile int *)&ro_magic;
        *ro_ptr = 0xdeadbeef;
        panic("FAIL: write to rodata succeeded!\n");
    }

    assert(waitpid(pid, &code) == 0 && code != 0);
    assert(ro_magic == 0x12345678);
}

int
main(void)
{
    cprintf("Starting COW test...\n");
    test_basic_cow_isolation();
    cprintf("basic cow isolation pass.\n");
    test_three_way_cow();
    cprintf("three-way cow pass.\n");
    test_rodata_write_protect();
    cprintf("rodata write protect pass.\n");
    cprintf("cowtest pass.\n");
    return 0;
}
