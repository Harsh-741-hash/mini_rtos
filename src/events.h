#ifndef EVENTS_H
#define EVENTS_H

#include "task.h"

/* Up to 32 flags that tasks can wait for, any of them or all together. Unlike a
   semaphore, one call can wake several tasks, and setting a flag twice is the
   same as setting it once. */
typedef struct {
    uint32_t flags;
    list_node_t waiters;
} events_t;

/* Options for events_wait(). Combine them with |. */
#define EVENTS_ANY   0u        /* one of the wanted flags is enough */
#define EVENTS_ALL   (1u << 0) /* all of them must be set at the same time */
#define EVENTS_CLEAR (1u << 1) /* clear the ones that ended the wait */

void events_init(events_t *events);

/* Sets flags and wakes every task that now has what it waits for. All of them
   see the same flags, and only then are any cleared. Interrupt handlers can use
   this and events_clear(). */
void events_set(events_t *events, uint32_t flags);
void events_clear(events_t *events, uint32_t flags);

/* Waits up to timeout ticks, which can also be NO_WAIT or WAIT_FOREVER. Returns
   those of the wanted flags that were set, or 0 if it was not enough in time.
   Interrupt handlers may only use NO_WAIT. */
uint32_t events_wait(events_t *events, uint32_t wanted, uint32_t options,
                     uint32_t timeout);

#endif
