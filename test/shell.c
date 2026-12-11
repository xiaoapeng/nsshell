#include <nsshell/nsshell.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

typedef struct {
    char output[8192];
    char last_arg[80];
    size_t length;
    size_t max_write;
    unsigned int calls;
    int argc;
} capture_t;

static size_t capture(void *context, const void *data, size_t size)
{
    capture_t *io = context;
    if (io->max_write != 0 && size > io->max_write) {
        size = io->max_write;
    }
    CHECK(size < sizeof(io->output) - io->length);
    memcpy(io->output + io->length, data, size);
    io->length += size;
    io->output[io->length] = '\0';
    return size;
}

static int check_echo(nsshell_t *shell, int argc, const char *const argv[], void *context)
{
    capture_t *io = context;
    ++io->calls;
    io->argc = argc;
    if (argc > 1) {
        snprintf(io->last_arg, sizeof(io->last_arg), "%s", argv[1]);
    }
    CHECK(nsshell_write(shell, "executed\r\n", 10) == 10);
    return 0;
}

static void send(nsshell_t *shell, const char *input)
{
    CHECK(nsshell_feed(shell, input, strlen(input)) == strlen(input));
}

static void test_editor(void)
{
    nsshell_t shell;
    capture_t io = {0};
    static const nsshell_command_t commands[] = {
        {"echo", "test arguments", check_echo},
    };
    CHECK(nsshell_register_commands(commands, 1) == 0);
    CHECK(nsshell_init(&shell, NULL, capture, &io, &io) == 0);
    CHECK(io.length == 0);
    io.max_write = 2;
    nsshell_prompt(&shell);
    CHECK(strstr(io.output, "nsshell> ") != NULL);
    io.max_write = 0;

    send(&shell, "help\r\n");
    CHECK(strstr(io.output, "echo - test arguments") != NULL);
    CHECK(io.calls == 0);

    send(&shell, "ec\t \"hello world\"\r");
    send(&shell, "\n");
    CHECK(io.calls == 1 && io.argc == 2);
    CHECK(strcmp(io.last_arg, "hello world") == 0);

    send(&shell, "echo xz\x1b");
    send(&shell, "[Dy\r");
    CHECK(io.calls == 2 && strcmp(io.last_arg, "xyz") == 0);

    send(&shell, "echo bad\x03");
    send(&shell, "echo foX\x7f" "o\n");
    CHECK(io.calls == 3 && strcmp(io.last_arg, "foo") == 0);

    send(&shell, "echo a\\ b\n");
    CHECK(io.calls == 4 && strcmp(io.last_arg, "a b") == 0);
    send(&shell, "echo \"unfinished\n");
    send(&shell, "missing\n");
    CHECK(io.calls == 4);
    CHECK(strstr(io.output, "unknown command: missing") != NULL);

    char long_line[512];
    memcpy(long_line, "echo ", 5);
    memset(long_line + 5, 'a', sizeof(long_line) - 6);
    long_line[sizeof(long_line) - 1] = '\n';
    CHECK(nsshell_feed(&shell, long_line, sizeof(long_line)) == sizeof(long_line));
    CHECK(io.calls == 4);
    send(&shell, "echo ready\n");
    CHECK(io.calls == 5 && strcmp(io.last_arg, "ready") == 0);
    send(&shell, "echo &\n");
    CHECK(io.calls == 6 && io.argc == 2 && strcmp(io.last_arg, "&") == 0);
    nsshell_unregister_commands(commands, 1);
}

static void test_shared_registry(void)
{
    static const nsshell_command_t diagnostics[] = {
        {"status", "show status", check_echo},
        {"uptime", "show uptime", check_echo},
    };
    static const nsshell_command_t console[] = {
        {"echo", "print arguments", check_echo},
    };
    static const nsshell_command_t same_name[] = {
        {"status", "other status", check_echo},
    };
    nsshell_t first, second;
    capture_t first_io = {0}, second_io = {0};

    CHECK(nsshell_init(&first, NULL, capture, &first_io, &first_io) == 0);
    CHECK(nsshell_register_commands(diagnostics, 2) == 0);
    CHECK(nsshell_init(&second, NULL, capture, &second_io, &second_io) == 0);
    CHECK(nsshell_register_commands(console, 1) == 0);

    nsshell_unregister_commands(same_name, 1);
    send(&first, "st\t\n");
    send(&second, "status\n");
    send(&second, "echo second\n");
    CHECK(first_io.calls == 1);
    CHECK(second_io.calls == 2 && strcmp(second_io.last_arg, "second") == 0);
    send(&first, "help status\n");
    CHECK(strstr(first_io.output, "status - show status") != NULL);

    nsshell_unregister_commands(diagnostics, 2);
    nsshell_unregister_commands(diagnostics, 2);
    const size_t output_start = first_io.length;
    send(&first, "help\n");
    CHECK(strstr(first_io.output + output_start, "echo - print arguments") != NULL);
    CHECK(strstr(first_io.output + output_start, "status - show status") == NULL);
    CHECK(strstr(first_io.output + output_start, "uptime - show uptime") == NULL);
    send(&first, "st\t\n");
    CHECK(strstr(first_io.output + output_start, "unknown command: st\r\n") != NULL);
    send(&second, "status\n");
    send(&second, "uptime\n");
    CHECK(first_io.calls == 1 && second_io.calls == 2);
    send(&second, "ec\t alive\n");
    CHECK(second_io.calls == 3 && strcmp(second_io.last_arg, "alive") == 0);

    CHECK(nsshell_register_commands(diagnostics, 2) == 0);
    send(&first, "uptime\n");
    CHECK(first_io.calls == 2);
    nsshell_unregister_commands(diagnostics, 2);
    nsshell_unregister_commands(console, 1);
}

static void test_registration_failure(void)
{
    static const nsshell_command_t existing[] = {
        {"echo", "existing command", check_echo},
    };
    static const nsshell_command_t duplicate_existing[] = {
        {"first", NULL, check_echo},
        {"echo", NULL, check_echo},
    };
    static const nsshell_command_t duplicate_in_batch[] = {
        {"other", NULL, check_echo},
        {"other", NULL, check_echo},
    };
    static const nsshell_command_t reserved_name[] = {
        {"before_help", NULL, check_echo},
        {"help", NULL, check_echo},
    };
    static const nsshell_command_t invalid_entry[] = {
        {"before_invalid", NULL, check_echo},
        {"bad", NULL, NULL},
    };
    nsshell_t shell;
    capture_t io = {0};

    CHECK(nsshell_register_commands(existing, 1) == 0);
    CHECK(nsshell_register_commands(NULL, 1) == -1);
    CHECK(nsshell_register_commands(existing, 0) == -1);
    CHECK(nsshell_register_commands(duplicate_existing, 2) == -1);
    CHECK(nsshell_register_commands(duplicate_in_batch, 2) == -1);
    CHECK(nsshell_register_commands(reserved_name, 2) == -1);
    CHECK(nsshell_register_commands(invalid_entry, 2) == -1);

    CHECK(nsshell_init(&shell, NULL, capture, &io, &io) == 0);
    send(&shell, "first\nother\nbefore_help\nbefore_invalid\n");
    CHECK(io.calls == 0);
    send(&shell, "echo still_here\n");
    CHECK(io.calls == 1 && strcmp(io.last_arg, "still_here") == 0);
    nsshell_unregister_commands(existing, 1);
}

static void test_registry_capacity(void)
{
    static const nsshell_command_t extra[] = {
        {"extra_a", NULL, check_echo},
        {"extra_b", NULL, check_echo},
    };
    char names[NSSHELL_MAX_COMMANDS][16];
    nsshell_command_t commands[NSSHELL_MAX_COMMANDS];
    for (size_t index = 0; index < NSSHELL_MAX_COMMANDS; ++index) {
        CHECK(snprintf(names[index], sizeof(names[index]), "cmd_%zu", index) > 0);
        commands[index] = (nsshell_command_t){names[index], NULL, check_echo};
    }
    nsshell_t shell;
    capture_t io = {0};
    CHECK(nsshell_init(&shell, NULL, capture, &io, &io) == 0);
    CHECK(nsshell_register_commands(commands, NSSHELL_MAX_COMMANDS - 1) == 0);
    CHECK(nsshell_register_commands(extra, 2) == -1);
    send(&shell, "extra_a\n");
    CHECK(io.calls == 0);
    CHECK(nsshell_register_commands(commands + NSSHELL_MAX_COMMANDS - 1, 1) == 0);
    CHECK(nsshell_register_commands(extra, 1) == -1);

    nsshell_unregister_commands(commands, NSSHELL_MAX_COMMANDS - 1);
    CHECK(nsshell_register_commands(extra, 2) == 0);
    send(&shell, "extra_a\nextra_b\n");
    CHECK(io.calls == 2);
    nsshell_unregister_commands(extra, 2);
    nsshell_unregister_commands(commands + NSSHELL_MAX_COMMANDS - 1, 1);
}

int main(void)
{
    test_editor();
    test_shared_registry();
    test_registration_failure();
    test_registry_capacity();
    return EXIT_SUCCESS;
}
