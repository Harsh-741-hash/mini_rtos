#include "semaphore.h"

#include "critical.h"
#include "fault.h"
#include "kernel.h"

void semaphore_init(semaphore_t *semaphore, uint32_t initial, uint32_t max)
{
    if (max == 0 || initial > max) {
        kernel_panic("bad semaphore count", "");
    }
    semaphore->count = initial;
    semaphore->max = max;
    list_init(&semaphore->waiters);
}

bool semaphore_take(semaphore_t *semaphore, uint32_t timeout)
{
    uint32_t state = critical_enter();
    task_check_can_wait(timeout, state);

    if (semaphore->count > 0) {
        semaphore->count--;
        critical_exit(state);
        return true;
    }
    if (timeout == NO_WAIT) {
        critical_exit(state);
        return false;
    }
    return task_wait(&semaphore->waiters, timeout, state);
}

bool semaphore_give(semaphore_t *semaphore)
{
    uint32_t state = critical_enter();
    bool given = true;

    /* A waiting task gets it directly and the count stays 0. Raising the count
       instead would let another task take it before the waiting one runs. */
    if (task_wake_one(&semaphore->waiters) == NULL) {
        if (semaphore->count < semaphore->max) {
            semaphore->count++;
        } else {
            given = false;
        }
    }
    critical_exit(state);
    return given;
}
