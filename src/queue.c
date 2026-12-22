/* A waiting task leaves a pointer to its item in wait_item, and whoever wakes it
   does the copying. The item is then settled before the task runs again, so no
   third task can get in between.

   It follows that receivers only wait while the queue is empty, and senders
   only while it is full. */

#include "queue.h"

#include "critical.h"
#include "fault.h"
#include "kernel.h"

static void copy(void *to, const void *from, size_t size)
{
    uint8_t *t = to;
    const uint8_t *f = from;
    while (size-- > 0) {
        *t++ = *f++;
    }
}

static void put_last(queue_t *queue, const void *item)
{
    uint32_t index = queue->first + queue->count;
    if (index >= queue->capacity) {
        index -= queue->capacity;
    }
    copy(queue->buffer + index * queue->item_size, item, queue->item_size);
    queue->count++;
}

static void take_first(queue_t *queue, void *item)
{
    copy(item, queue->buffer + queue->first * queue->item_size, queue->item_size);
    queue->first++;
    if (queue->first == queue->capacity) {
        queue->first = 0;
    }
    queue->count--;
}

void queue_init(queue_t *queue, void *buffer, size_t item_size,
                uint32_t capacity)
{
    if (item_size == 0 || capacity == 0) {
        kernel_panic("bad queue size", "");
    }
    queue->buffer = buffer;
    queue->item_size = item_size;
    queue->capacity = capacity;
    queue->count = 0;
    queue->first = 0;
    list_init(&queue->senders);
    list_init(&queue->receivers);
}

bool queue_send(queue_t *queue, const void *item, uint32_t timeout)
{
    uint32_t state = critical_enter();
    task_check_can_wait(timeout, state);

    task_t *receiver = task_wake_one(&queue->receivers);
    if (receiver != NULL) {
        copy(receiver->wait_item, item, queue->item_size);
        critical_exit(state);
        return true;
    }
    if (queue->count < queue->capacity) {
        put_last(queue, item);
        critical_exit(state);
        return true;
    }
    if (timeout == NO_WAIT) {
        critical_exit(state);
        return false;
    }
    /* Only read from, so dropping the const is safe. */
    current_task->wait_item = (void *)(uintptr_t)item;
    return task_wait(&queue->senders, timeout, state);
}

bool queue_receive(queue_t *queue, void *item, uint32_t timeout)
{
    uint32_t state = critical_enter();
    task_check_can_wait(timeout, state);

    if (queue->count > 0) {
        take_first(queue, item);
        /* That made room for a waiting sender. */
        task_t *sender = task_wake_one(&queue->senders);
        if (sender != NULL) {
            put_last(queue, sender->wait_item);
        }
        critical_exit(state);
        return true;
    }
    if (timeout == NO_WAIT) {
        critical_exit(state);
        return false;
    }
    current_task->wait_item = item;
    return task_wait(&queue->receivers, timeout, state);
}
