#include <nanosig/nanosig_loop.h>
#include <nanosig/nanosig_module.h>
#include <nanosig/ns_debug.h>
#include <nsshell/nanosig.h>
#include <nsshell/rtt.h>

static nsshell_t shell;
static nsshell_nanosig_t input;

static void console_deinit(void)
{
    int status = nsshell_nanosig_deinit(&input);
    if (status != NS_OK) {
        ns_errln("console cleanup failed: %d", status);
        __builtin_trap();
    }
}

static int console_init(void)
{
    ns_loop_t *loop = ns_loop_get_default();
    if (loop == NULL) {
        return NS_E_NO_LOOP;
    }
    if (nsshell_init(&shell, NULL, nsshell_rtt_write, NULL, NULL) != 0) {
        return NS_E_INVAL;
    }

    int status = nsshell_nanosig_init(&input, loop, &shell, nsshell_rtt_read, NULL, 10000u);
    if (status != NS_OK) {
        return status;
    }

    status = nsshell_nanosig_start(&input);
    if (status != NS_OK) {
        console_deinit();
        return status;
    }
    nsshell_prompt(&shell);
    return NS_OK;
}

ns_mid_module_export(console_init, console_deinit);
