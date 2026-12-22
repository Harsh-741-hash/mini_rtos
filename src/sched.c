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

static task_t *waiting_task_of(list_node_t *node)
{
    return (task_t *)(void *)((char *)node - offsetof(task_t, wait_node));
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
    task->is_delayed = false;
    task->is_waiting = false;
}

static void remove_from_ready(task_t *task)
{
    list_remove(&task->node);
    if (list_is_empty(&ready[task->priority])) {
        ready_bits &= ~(1u << task->priority);
    }
    task->is_ready = false;
}

static void add_to_delayed(task_t *task, uint32_t wake_tick)
{
    task->wake_tick = wake_tick;
    task->is_delayed = true;

    /* Tasks that wake on the same tick stay in the order they came. */
    list_node_t *position = delayed.next;
    while (position != &delayed
           && !is_after(task_of(position)->wake_tick, wake_tick)) {
        position = position->next;
    }
    list_insert_before(position, &task->node);
}

void sched_delay(task_t *task, uint32_t wake_tick)
{
    remove_from_ready(task);
    add_to_delayed(task, wake_tick);
}

/* Most urgent first, and behind those of the same priority. */
static void add_to_waiters(task_t *task)
{
    list_node_t *position = task->waiters->next;
    while (position != task->waiters
           && waiting_task_of(position)->priority >= task->priority) {
        position = position->next;
    }
    list_insert_before(position, &task->wait_node);
}

void sched_wait(task_t *task, list_node_t *waiters, bool has_timeout,
                uint32_t wake_tick)
{
    remove_from_ready(task);
    task->is_waiting = true;
    task->timed_out = false;
    task->waiters = waiters;
    add_to_waiters(task);

    if (has_timeout) {
        add_to_delayed(task, wake_tick);
    }
}

task_t *sched_first_waiting(const list_node_t *waiters)
{
    return list_is_empty(waiters) ? NULL : waiting_task_of(waiters->next);
}

task_t *sched_next_waiting(const task_t *task)
{
    list_node_t *next = task->wait_node.next;
    return next == task->waiters ? NULL : waiting_task_of(next);
}

void sched_wake(task_t *task)
{
    list_remove(&task->wait_node);
    if (task->is_delayed) {
        list_remove(&task->node); /* the timeout no longer matters */
    }
    sched_make_ready(task);
}

task_t *sched_wake_one(list_node_t *waiters)
{
    task_t *task = sched_first_waiting(waiters);
    if (task != NULL) {
        sched_wake(task);
    }
    return task;
}

void sched_wake_due(uint32_t now)
{
    while (!list_is_empty(&delayed)) {
        task_t *first = task_of(delayed.next);
        if (is_after(first->wake_tick, now)) {
            break;
        }
        list_remove(&first->node);
        if (first->is_waiting) {
            list_remove(&first->wait_node); /* it gave up */
            first->timed_out = true;
        }
        sched_make_ready(first);
    }
}

void sched_set_priority(task_t *task, unsigned priority)
{
    bool lowered = priority < task->priority;

    if (priority == task->priority) {
        return;
    }
    if (task->is_ready) {
        remove_from_ready(task);
        task->priority = (uint8_t)priority;
        sched_make_ready(task);
        if (lowered) {
            list_remove(&task->node);
            list_insert_before(ready[priority].next, &task->node);
        }
        return;
    }
    /* The delayed list is sorted by time, so there is nothing to move there. */
    task->priority = (uint8_t)priority;
    if (task->is_waiting) {
        list_remove(&task->wait_node);
        add_to_waiters(task);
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
