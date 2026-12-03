# Lab 4：进程管理

需要安装 GNU Make、RISC-V 交叉编译工具链（`riscv64-unknown-elf-gcc`）和 `qemu-system-riscv64`，并确保它们位于 `PATH` 中。

在项目根目录执行：

```bash
cd code
make -j4       # 编译内核
make qemu      # 在 QEMU 中运行
```

退出 QEMU：先按 `Ctrl+A`，再按 `X`。
