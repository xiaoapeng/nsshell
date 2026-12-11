#include <string.h>

#include <nanosig/nanosig_module.h>
#include <nsshell/nsshell.h>

static void write_text(nsshell_t *shell, const char *text)
{
    (void)nsshell_write(shell, text, strlen(text));
}

static int cmd_echo(nsshell_t *shell, int argc, const char *const argv[], void *context)
{
    (void)context;
    write_text(shell, "echo:");
    for (int index = 1; index < argc; ++index) {
        write_text(shell, " [");
        write_text(shell, argv[index]);
        write_text(shell, "]");
    }
    write_text(shell, "\r\n");
    return 0;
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
