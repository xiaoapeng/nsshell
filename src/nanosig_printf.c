#include <limits.h>
#include <stdarg.h>

#include <nanosig/ns_formatio.h>
#include <nsshell/nanosig.h>

struct nsshell_output_stream {
    /* nanosig passes the address of this first member to the write callback. */
    struct ns_stream_function stream;
    nsshell_t *shell;
    int written;
    bool write_failed;
};

static void write_to_shell(void *stream, const uint8_t *data, size_t size)
{
    struct nsshell_output_stream *output = stream;
    if (output->write_failed) {
        return;
    }
    if (size > (size_t)(INT_MAX - output->written) ||
        nsshell_write(output->shell, data, size) != size) {
        output->write_failed = true;
        return;
    }
    output->written += (int)size;
}

int nsshell_printf(nsshell_t *shell, const char *format, ...)
{
    if (shell == NULL || shell->write == NULL || format == NULL) {
        return -1;
    }

    struct nsshell_output_stream output = {.shell = shell};
    uint8_t cache[64];
    ns_stream_function_init(&output.stream, write_to_shell, cache, sizeof(cache));

    va_list args;
    va_start(args, format);
    (void)ns_stream_vprintf(&output.stream.base, format, args);
    va_end(args);
    ns_stream_finish(&output.stream.base);

    return output.write_failed ? -1 : output.written;
}
