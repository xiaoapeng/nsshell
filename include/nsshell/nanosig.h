#ifndef NSSHELL_NANOSIG_H
#define NSSHELL_NANOSIG_H

#include <stddef.h>

#include <nanosig/nanosig_status.h>
#include <nanosig/nanosig_timer.h>
#include <nsshell/nsshell.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Nonblocking read that returns the byte count (zero when no input is ready). */
typedef size_t (*nsshell_read_fn)(void *context, void *data, size_t capacity);

/* Caller-owned storage. Zero-initialize before its first use. */
typedef struct nsshell_nanosig {
    ns_timer_t timer;
    ns_connection_t connection;
    nsshell_t *shell;
    nsshell_read_fn read;
    void *read_context;
    unsigned int state;
} nsshell_nanosig_t;

/*
 * Call lifecycle functions on the loop's owning thread, outside read/write
 * and command callbacks. Initialize the shell and nanosig before attaching.
 * The read callback may write at most capacity bytes and must return promptly.
 * The adapter makes one bounded read per timer tick. Use nsshell_prompt()
 * separately to display the first prompt.
 */
int nsshell_nanosig_init(nsshell_nanosig_t *adapter, ns_loop_t *loop, nsshell_t *shell,
                        nsshell_read_fn read, void *read_context, ns_time_us_t poll_us);

int nsshell_nanosig_start(nsshell_nanosig_t *adapter);

/* A pending tick is ignored while stopped. It may run early after restart. */
int nsshell_nanosig_stop(nsshell_nanosig_t *adapter);

/*
 * Call before destroying the loop or shutting nanosig down. A queued slot can
 * still reference the adapter after deinit. Keep the adapter storage alive
 * and do not reinitialize it until the loop drains the queued slots or is
 * destroyed. A deinitialized adapter does not access the shell or transport.
 */
int nsshell_nanosig_deinit(nsshell_nanosig_t *adapter);

/*
 * Format text with nanosig and write it through the given shell's transport.
 * Returns the number of bytes accepted by the transport, or -1 on invalid
 * input or a transport write that cannot complete. A failure can leave an
 * already accepted prefix in the terminal.
 * Output length must fit in int. Conversions and platform limits follow nanosig.
 * Call from the shell's owning execution context, as with nsshell_write().
 */
int nsshell_printf(nsshell_t *shell, const char *format, ...);

#ifdef __cplusplus
}
#endif

#endif
