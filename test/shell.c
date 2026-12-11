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

int main(void)
{
    nsshell_t shell;
    capture_t io = {0};
    static const nsshell_command_t commands[] = {
        {"echo", "test arguments", check_echo},
    };
    CHECK(nsshell_init(&shell, commands, 1, NULL, capture, &io, &io) == 0);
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
    return EXIT_SUCCESS;
}
