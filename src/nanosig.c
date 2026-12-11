#include <nsshell/nanosig.h>

enum {
    ADAPTER_EMPTY,
    ADAPTER_TIMER_ONLY,
    ADAPTER_STOPPED,
    ADAPTER_RUNNING
};

static void poll_input(void *user_data, const void *payload)
{
    (void)payload;
    nsshell_nanosig_t *adapter = user_data;
    if (adapter->state != ADAPTER_RUNNING) {
        return;
    }

    unsigned char data[32];
    size_t size = adapter->read(adapter->read_context, data, sizeof(data));
    if (size > 0 && size <= sizeof(data)) {
        (void)nsshell_feed(adapter->shell, data, size);
    }
}

int nsshell_nanosig_init(nsshell_nanosig_t *adapter, ns_loop_t *loop, nsshell_t *shell,
                        nsshell_read_fn read, void *read_context, ns_time_us_t poll_us)
{
    if (adapter == NULL || loop == NULL || shell == NULL || read == NULL) {
        return NS_E_INVAL;
    }
    if (adapter->state != ADAPTER_EMPTY) {
        return NS_E_EXISTS;
    }

    int status = ns_timer_init(&adapter->timer, poll_us, NS_TIMER_ATTR_REPEAT);
    if (status != NS_OK) {
        return status;
    }
    adapter->state = ADAPTER_TIMER_ONLY;

    status = ns_signal_connect(&adapter->timer.signal, poll_input, loop, adapter,
                               &adapter->connection);
    if (status != NS_OK) {
        (void)nsshell_nanosig_deinit(adapter);
        return status;
    }

    adapter->shell = shell;
    adapter->read = read;
    adapter->read_context = read_context;
    adapter->state = ADAPTER_STOPPED;
    return NS_OK;
}

int nsshell_nanosig_start(nsshell_nanosig_t *adapter)
{
    if (adapter == NULL) {
        return NS_E_INVAL;
    }
    if (adapter->state == ADAPTER_RUNNING) {
        return NS_OK;
    }
    if (adapter->state != ADAPTER_STOPPED) {
        return NS_E_INVAL;
    }

    int status = ns_timer_start(&adapter->timer);
    if (status == NS_OK) {
        adapter->state = ADAPTER_RUNNING;
    }
    return status;
}

int nsshell_nanosig_stop(nsshell_nanosig_t *adapter)
{
    if (adapter == NULL) {
        return NS_E_INVAL;
    }
    if (adapter->state == ADAPTER_STOPPED) {
        return NS_OK;
    }
    if (adapter->state != ADAPTER_RUNNING) {
        return NS_E_INVAL;
    }

    int status = ns_timer_cancel(&adapter->timer);
    if (status == NS_OK) {
        adapter->state = ADAPTER_STOPPED;
    }
    return status;
}

int nsshell_nanosig_deinit(nsshell_nanosig_t *adapter)
{
    if (adapter == NULL) {
        return NS_E_INVAL;
    }
    if (adapter->state == ADAPTER_EMPTY) {
        return NS_OK;
    }

    if (adapter->state != ADAPTER_TIMER_ONLY) {
        int status = nsshell_nanosig_stop(adapter);
        if (status != NS_OK) {
            return status;
        }
        status = ns_signal_disconnect(&adapter->connection);
        if (status != NS_OK) {
            return status;
        }
        adapter->state = ADAPTER_TIMER_ONLY;
    }

    int status = ns_timer_deinit(&adapter->timer);
    if (status == NS_OK) {
        adapter->state = ADAPTER_EMPTY;
    }
    return status;
}
