#include "events.h"

#include "critical.h"
#include "fault.h"
#include "kernel.h"
#include "sched.h"

/* A waiting task leaves this on its own stack, with a pointer to it in
   wait_item. Whoever sets the flags fills in the result. */
typedef struct {
    uint32_t wanted;
    uint32_t options;
    uint32_t result;
} request_t;

/* The wanted flags that are set, or 0 if they are not enough. */
static uint32_t match(uint32_t flags, uint32_t wanted, uint32_t options)
{
    uint32_t found = flags & wanted;
    if ((options & EVENTS_ALL) && found != wanted) {
        return 0;
    }
    return found;
}

void events_init(events_t *events)
{
    events->flags = 0;
    list_init(&events->waiters);
}

void events_set(events_t *events, uint32_t flags)
{
    uint32_t state = critical_enter();
    uint32_t used = 0;
    bool woken = false;

    events->flags |= flags;

    task_t *task = sched_first_waiting(&events->waiters);
    while (task != NULL) {
        task_t *next = sched_next_waiting(task); /* waking takes it out */
        request_t *request = task->wait_item;

        request->result = match(events->flags, request->wanted, request->options);
        if (request->result != 0) {
            if (request->options & EVENTS_CLEAR) {
                used |= request->result;
            }
            sched_wake(task);
            woken = true;
        }
        task = next;
    }
    events->flags &= ~used;

    if (woken) {
        task_request_switch();
    }
    critical_exit(state);
}

void events_clear(events_t *events, uint32_t flags)
{
    uint32_t state = critical_enter();
    events->flags &= ~flags;
    critical_exit(state);
}

uint32_t events_wait(events_t *events, uint32_t wanted, uint32_t options,
                     uint32_t timeout)
{
    if (wanted == 0) {
        kernel_panic("waiting for no events at all", "");
    }

    uint32_t state = critical_enter();
    task_check_can_wait(timeout, state);

    uint32_t found = match(events->flags, wanted, options);
    if (found != 0) {
        if (options & EVENTS_CLEAR) {
            events->flags &= ~found;
        }
        critical_exit(state);
        return found;
    }
    if (timeout == NO_WAIT) {
        critical_exit(state);
        return 0;
    }

    request_t request = {wanted, options, 0};
    current_task->wait_item = &request;
    return task_wait(&events->waiters, timeout, state) ? request.result : 0;
}
