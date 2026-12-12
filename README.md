# nsshell

给嵌入式应用用的 C11 命令行。交互行为参考 [ehshell](https://github.com/xiaoapeng/ehshell)，包括行编辑、ANSI 光标键、Tab 补全、引号、反斜杠转义、内置 `help` 和 Ctrl+C 清空输入。

各终端共享命令注册表，会话存储和输出回调由应用提供。注册表最多容纳 32 条应用命令，`help` 为内置命令。输入行最多 127 字节，每个命令含命令名最多 12 项。命令回调同步执行，应尽快返回。输出回调应采用非阻塞 I/O，返回实际接收的字节数。核心在输出返回 0 时结束本次写入。

## 构建

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

作为子目录使用时，先添加 nsshell，再链接 `nsshell::core`。应用调用 `nsshell_init()` 配置终端，用 `nsshell_prompt()` 输出首个提示符，通过 `nsshell_feed()` 提交收到的字节。命令可以用 `nsshell_write()` 输出结果。

## 命令注册

模块持有自己的 `static const nsshell_command_t` 数组，在初始化时调用 `nsshell_register_commands(commands, count)`。登记成功返回 `0`。条目无效、命令重名或表满时返回 `-1`，整批命令均不加入。终端可以在命令登记之前创建。

模块退出时调用 `nsshell_unregister_commands(commands, count)`，传回登记时的数组和条目数。数组和字符串在注销前须保持有效。登记、注销和各终端的输入处理需串行化。FLY 示例将 [RTT 终端](examples/fly/console.c)、[`version` 命令](examples/fly/version.c)和 [`echo` 命令](examples/fly/echo.c)放在各自的模块中。

## nanosig

先提供 `nanosig` CMake 目标，再设置 `NSSHELL_WITH_NANOSIG=ON` 并添加 nsshell 子目录。应用链接 `nsshell::nanosig`，将会话、非阻塞读取回调和现有 `ns_loop_t` 交给 `nsshell_nanosig_init()`，然后调用 `nsshell_nanosig_start()`。适配器每次定时回调最多读取 32 字节。

链接 `nsshell::nanosig` 后，命令可用 `<nsshell/nanosig.h>` 里的 `nsshell_printf(shell, "value=%d\r\n", value)` 输出。它用 nanosig 的流格式化，并通过当前会话的写回调发送。成功返回终端实际接收的字节数。参数无效或写入中断时返回 `-1`，已发送的内容会保留。单次格式化输出的字节数须在 `int` 范围内。格式支持和平台限制沿用 nanosig，例如裸机后端会省略需要超过 16 个数字的整数转换。用法见 [`echo` 命令](examples/fly/echo.c)。

在同一个 loop 线程初始化和清理。在 loop 销毁前调用 `nsshell_nanosig_deinit()`，适配器存储需要保留到待处理回调排空或 loop 销毁。参见 [头文件契约](include/nsshell/nanosig.h) 和 [FLY RTT 示例](examples/fly/console.c)。
