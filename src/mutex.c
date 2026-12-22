#include "mutex.h"

#include "critical.h"
#include "fault.h"
#include "kernel.h"
#include "sched.h"

void mutex_init(mutex_t *mutex)
{
    mutex->owner = NULL;
    mutex->next_held = NULL;
    list_init(&mutex->waiters);
}

static void set_owner(mutex_t *mutex, task_t *task)
{
    mutex->owner = task;
    mutex->next_held = task->held;
    task->held = mutex;
}

static void remove_from_held(mutex_t *mutex, task_t *task)
{
    mutex_t **link = &task->held;
    while (*link != mutex) {
        link = &(*link)->next_held;
    }
    *link = mutex->next_held;
}

/* Raises the owner to the waiting task's priority. If that owner is itself
   waiting for another mutex, the same goes for the owner of that one, and so
   on. */
static void raise_owners(mutex_t *mutex, unsigned priority)
{
    while (mutex != NULL && mutex->owner->priority < priority) {
        sched_set_priority(mutex->owner, priority);
        mutex = mutex->owner->blocked_on;
    }
}

/* The task's own priority, or that of the most urgent task still waiting for
   any of the mutexes it holds. */
static unsigned priority_needed(const task_t *task)
{
    unsigned priority = task->base_priority;

    for (const mutex_t *mutex = task->held; mutex != NULL; mutex = mutex->next_held) {
        const task_t *waiter = sched_first_waiting(&mutex->waiters);
        if (waiter != NULL && waiter->priority > priority) {
            priority = waiter->priority;
        }
    }
    return priority;
}

/* Follows the chain of owners that a task would have to wait for. If it leads
   back to that task, none of them could ever go on. Such a circle can only be
   closed by a new wait, so checking each one before it starts finds them all,
   and the chain itself always has an end. */
static void check_deadlock(const task_t *task, const mutex_t *wanted)
{
    for (const mutex_t *mutex = wanted; mutex != NULL;
         mutex = mutex->owner->blocked_on) {
        if (mutex->owner == task) {
            kernel_panic_deadlock(task, wanted);
        }
    }
}

void mutex_lock(mutex_t *mutex)
{
    uint32_t state = critical_enter();
    task_check_can_sleep(state);

    task_t *self = current_task;
    if (mutex->owner == self) {
        kernel_panic("mutex locked twice: ", self->name);
    }

    if (mutex->owner == NULL) {
        set_owner(mutex, self);
    } else {
        check_deadlock(self, mutex);
        self->blocked_on = mutex;
        sched_wait(self, &mutex->waiters, false, 0);
        raise_owners(mutex, self->priority);
        task_request_switch();
    }
    critical_exit(state); /* sleeps here if it has to, and wakes as the owner */
}

void mutex_unlock(mutex_t *mutex)
{
    uint32_t state = critical_enter();

    task_t *self = current_task;
    if (mutex->owner == NULL || mutex->owner != self) {
        kernel_panic("mutex unlocked by a task that does not hold it: ",
                     self != NULL ? self->name : "");
    }

    if (task_in_interrupt()) {
        kernel_panic("mutex unlocked in an interrupt, over ", self->name);
    }

    remove_from_held(mutex, self);
    mutex->owner = NULL;

    task_t *next = sched_wake_one(&mutex->waiters);
    if (next != NULL) {
        /* No need to raise it: nobody left in the list is more urgent. */
        next->blocked_on = NULL;
        set_owner(mutex, next);
    }

    sched_set_priority(self, priority_needed(self));
    task_request_switch();
    critical_exit(state);
}
