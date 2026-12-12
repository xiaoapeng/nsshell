#include <nanosig/nanosig_module.h>
#include <nsshell/nanosig.h>

static int cmd_echo(nsshell_t *shell, int argc, const char *const argv[], void *context)
{
    (void)context;
    if (nsshell_printf(shell, "echo:") < 0) {
        return -1;
    }
    for (int index = 1; index < argc; ++index) {
        if (nsshell_printf(shell, " [%s]", argv[index]) < 0) {
            return -1;
        }
    }
    return nsshell_printf(shell, "\r\n") < 0 ? -1 : 0;
}

static const nsshell_command_t commands[] = {
    {.name = "echo", .description = "print the parsed arguments", .handler = cmd_echo},
};

static int echo_init(void)
{
    return nsshell_register_commands(commands, sizeof(commands) / sizeof(commands[0])) == 0
               ? NS_OK : NS_E_INVAL;
}

static void echo_deinit(void)
{
    nsshell_unregister_commands(commands, sizeof(commands) / sizeof(commands[0]));
}

ns_biz_module_export(echo_init, echo_deinit);
