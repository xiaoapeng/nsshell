#include "mid/console.h"

#include <nsshell/nanosig.h>
#include <nsshell/rtt.h>

#include <string.h>

static nsshell_t shell;
static nsshell_nanosig_t input;

static void write_text(nsshell_t *instance, const char *text)
{
    (void)nsshell_write(instance, text, strlen(text));
}

static int cmd_version(nsshell_t *instance, int argc, const char *const argv[], void *context)
{
    (void)argc;
    (void)argv;
    (void)context;
    write_text(instance, "nsshell 0.1.0\r\n");
    return 0;
}

static int cmd_echo(nsshell_t *instance, int argc, const char *const argv[], void *context)
{
    (void)context;
    write_text(instance, "echo:");
    for (int index = 1; index < argc; ++index) {
        write_text(instance, " [");
        write_text(instance, argv[index]);
        write_text(instance, "]");
    }
    write_text(instance, "\r\n");
    return 0;
}

int console_init(ns_loop_t *loop)
{
    static const nsshell_command_t commands[] = {
        {"version", "show the console version", cmd_version},
        {"echo", "print the parsed arguments", cmd_echo},
    };

    if (nsshell_init(&shell, commands, sizeof(commands) / sizeof(commands[0]), NULL,
                     nsshell_rtt_write, NULL, NULL) != 0) {
        return NS_E_INVAL;
    }
    int status = nsshell_nanosig_init(&input, loop, &shell, nsshell_rtt_read, NULL, 10000u);
    if (status == NS_OK) {
        status = nsshell_nanosig_start(&input);
        if (status == NS_OK) {
            nsshell_prompt(&shell);
        } else {
            (void)nsshell_nanosig_deinit(&input);
        }
    }
    return status;
}

int console_deinit(void)
{
    return nsshell_nanosig_deinit(&input);
}
