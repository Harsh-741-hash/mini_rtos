#ifndef QUEUE_H
#define QUEUE_H

#include "task.h"

/* Passes items of one fixed size from task to task, or from an interrupt to a
   task, first in, first out. Items are copied, so the sender can reuse its own
   variable straight away. */
typedef struct {
    uint8_t *buffer;
    size_t item_size;
    uint32_t capacity;
    uint32_t count;
    uint32_t first; /* index of the oldest item */
    list_node_t senders;
    list_node_t receivers;
} queue_t;

/* The buffer must hold capacity * item_size bytes. Copying happens with
   interrupts off, so keep items small; send a pointer to anything large. */
void queue_init(queue_t *queue, void *buffer, size_t item_size,
                uint32_t capacity);

/* Both wait up to timeout ticks, which can also be NO_WAIT or WAIT_FOREVER,
   and return false if the queue stayed full or empty all that time.
   Interrupt handlers may only use NO_WAIT. */
bool queue_send(queue_t *queue, const void *item, uint32_t timeout);
bool queue_receive(queue_t *queue, void *item, uint32_t timeout);

#endif
