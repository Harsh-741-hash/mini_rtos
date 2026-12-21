#ifndef SEMAPHORE_H
#define SEMAPHORE_H

#include "task.h"

/* Counts available things: events that happened, or free slots. */
typedef struct {
    uint32_t count;
    uint32_t max;
    list_node_t waiters;
} semaphore_t;

void semaphore_init(semaphore_t *semaphore, uint32_t initial, uint32_t max);

/* Takes one, waiting up to timeout ticks for it. The timeout can also be
   NO_WAIT or WAIT_FOREVER. Returns false if there was none in time.
   Interrupt handlers may only use NO_WAIT. */
bool semaphore_take(semaphore_t *semaphore, uint32_t timeout);

/* Adds one, or hands it straight to a waiting task. Returns false if the count
   is already at its maximum. Never waits, so interrupt handlers can use it. */
bool semaphore_give(semaphore_t *semaphore);

#endif
