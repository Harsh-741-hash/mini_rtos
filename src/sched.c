#include "sched.h"

/* One list per priority. The running task stays in its list. */
static list_node_t ready[TASK_PRIORITIES];

/* Bit n is set while ready[n] has a task in it. */
static uint32_t ready_bits;

/* Sorted, so the tick only has to look at the first one. */
static list_node_t delayed;

_Static_assert(TASK_PRIORITIES <= 32, "ready_bits has one bit per priority");

static task_t *task_of(list_node_t *node)
{
    return (task_t *)(void *)((char *)node - offsetof(task_t, node));
}

/* True if tick a comes after tick b. Comparing the difference instead of the
   values keeps this right when the counter wraps, as long as the two are less
   than half its range apart. */
static bool is_after(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) > 0;
}

void sched_init(void)
{
    for (int i = 0; i < TASK_PRIORITIES; i++) {
        list_init(&ready[i]);
    }
    list_init(&delayed);
    ready_bits = 0;
}

void sched_make_ready(task_t *task)
{
    list_insert_before(&ready[task->priority], &task->node);
    ready_bits |= 1u << task->priority;
    task->is_ready = true;
}

static void remove_from_ready(task_t *task)
{
    list_remove(&task->node);
    if (list_is_empty(&ready[task->priority])) {
        ready_bits &= ~(1u << task->priority);
    }
    task->is_ready = false;
}

void sched_delay(task_t *task, uint32_t wake_tick)
{
    remove_from_ready(task);
    task->wake_tick = wake_tick;

    /* Tasks that wake on the same tick stay in the order they came. */
    list_node_t *position = delayed.next;
    while (position != &delayed
           && !is_after(task_of(position)->wake_tick, wake_tick)) {
        position = position->next;
    }
    list_insert_before(position, &task->node);
}

void sched_wake_due(uint32_t now)
{
    while (!list_is_empty(&delayed)) {
        task_t *first = task_of(delayed.next);
        if (is_after(first->wake_tick, now)) {
            break;
        }
        list_remove(&first->node);
        sched_make_ready(first);
    }
}

void sched_rotate(task_t *task)
{
    if (task->is_ready) {
        list_remove(&task->node);
        list_insert_before(&ready[task->priority], &task->node);
    }
}

task_t *sched_next(void)
{
    int highest = 31 - __builtin_clz(ready_bits);
    return task_of(ready[highest].next);
}
