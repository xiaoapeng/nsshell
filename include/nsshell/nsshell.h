#ifndef NSSHELL_NSSHELL_H
#define NSSHELL_NSSHELL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    NSSHELL_LINE_CAPACITY = 128,
    NSSHELL_MAX_ARGS = 12,
    NSSHELL_MAX_COMMANDS = 32
};

typedef struct nsshell nsshell_t;
typedef size_t (*nsshell_write_fn)(void *context, const void *data, size_t size);
typedef int (*nsshell_command_fn)(nsshell_t *shell, int argc,
                                  const char *const argv[], void *context);

typedef struct {
    const char *name;
    const char *description;
    nsshell_command_fn handler;
} nsshell_command_t;

/* The caller owns the instance, prompt, and callback contexts. */
struct nsshell {
    const char *prompt;
    nsshell_write_fn write;
    void *write_context;
    void *command_context;
    size_t length;
    size_t cursor;
    uint8_t escape_state;
    uint8_t escape_length;
    uint8_t escape_parameter;
    bool skip_lf;
    bool line_overflow;
    char line[NSSHELL_LINE_CAPACITY];
};

/*
 * Register a nonempty array for all shell instances. Keep the array and its
 * strings alive and immutable until unregistering it. Names are unique and
 * "help" is reserved. Returns 0 on success or -1 on invalid input, a duplicate
 * name, or exhausted capacity. A rejected array leaves the registry unchanged.
 * Serialize registration and removal with nsshell_feed() on all instances.
 */
int nsshell_register_commands(const nsshell_command_t *commands, size_t count);

/* Pass the same array and count as registration. An absent array has no effect. */
void nsshell_unregister_commands(const nsshell_command_t *commands, size_t count);

/*
 * Initialize without output. A NULL prompt selects "nsshell> ".
 * Returns 0 on success or -1 on invalid arguments.
 */
int nsshell_init(nsshell_t *shell, const char *prompt, nsshell_write_fn write,
                 void *write_context, void *command_context);

void nsshell_prompt(nsshell_t *shell);

/*
 * Consume a byte span and return the number consumed. Commands execute
 * synchronously, return 0 for success, and may call nsshell_write().
 * argv and its strings are valid during the callback; argv[argc] is NULL.
 * Drive each instance from one execution context.
 */
size_t nsshell_feed(nsshell_t *shell, const void *data, size_t size);

/*
 * The transport reports how many bytes it accepts. Positive partial writes
 * are retried within this call. A zero write stops output and the remaining
 * bytes stay with the caller. The editor does not queue echo or prompt output.
 */
size_t nsshell_write(nsshell_t *shell, const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
