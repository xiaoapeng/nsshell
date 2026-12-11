# nsshell

给嵌入式应用用的 C11 命令行。交互行为参考 [ehshell](https://github.com/xiaoapeng/ehshell)，包括行编辑、ANSI 光标键、Tab 补全、引号、反斜杠转义、内置 `help` 和 Ctrl+C 清空输入。

核心用调用方提供的命令表和输出回调。会话存储由调用方持有，输入行最多 127 字节，每个命令含命令名最多 12 项。命令回调同步执行，应尽快返回。输出回调应采用非阻塞 I/O，返回实际接收的字节数。核心在输出返回 0 时结束本次写入。

## 构建

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

作为子目录使用时，先添加 nsshell，再链接 `nsshell::core`。应用调用 `nsshell_init()`，用 `nsshell_prompt()` 输出首个提示符，通过 `nsshell_feed()` 提交收到的字节。命令可以用 `nsshell_write()` 输出结果。

## nanosig

先提供 `nanosig` CMake 目标，再设置 `NSSHELL_WITH_NANOSIG=ON` 并添加 nsshell 子目录。应用链接 `nsshell::nanosig`，将会话、非阻塞读取回调和现有 `ns_loop_t` 交给 `nsshell_nanosig_init()`，然后调用 `nsshell_nanosig_start()`。适配器每次定时回调最多读取 32 字节。

在同一个 loop 线程初始化和清理。在 loop 销毁前调用 `nsshell_nanosig_deinit()`，适配器存储需要保留到待处理回调排空或 loop 销毁。参见 [头文件契约](include/nsshell/nanosig.h) 和 [FLY RTT 示例](examples/fly/console.c)。
