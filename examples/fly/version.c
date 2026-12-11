#include <nanosig/nanosig_module.h>
#include <nsshell/nsshell.h>

static int cmd_version(nsshell_t *shell, int argc, const char *const argv[], void *context)
{
    (void)argc;
    (void)argv;
    (void)context;
    static const char version[] = "nsshell 0.1.0\r\n";
    (void)nsshell_write(shell, version, sizeof(version) - 1u);
    return 0;
}

static const nsshell_command_t commands[] = {
    {.name = "version", .description = "show the console version", .handler = cmd_version},
};

static int version_init(void)
{
    return nsshell_register_commands(commands, sizeof(commands) / sizeof(commands[0])) == 0
               ? NS_OK : NS_E_INVAL;
}

static void version_deinit(void)
{
    nsshell_unregister_commands(commands, sizeof(commands) / sizeof(commands[0]));
}

ns_biz_module_export(version_init, version_deinit);
