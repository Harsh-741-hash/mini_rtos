#ifndef MUTEX_H
#define MUTEX_H

#include "task.h"

/* Lets one task at a time use something. Unlike a semaphore it has an owner.
   While a more urgent task waits for it, the owner runs at that task's
   priority, so that tasks in between cannot hold both of them up.

   This does not prevent deadlock: if two tasks each hold a mutex that the
   other one wants, neither can go on. The kernel then stops and names them.
   Always lock several in the same order. */
typedef struct mutex {
    task_t *owner;
    list_node_t waiters;
    struct mutex *next_held; /* the next one held by the same owner */
} mutex_t;

void mutex_init(mutex_t *mutex);

/* Waits as long as it takes. For tasks only, and not twice by the same one. */
void mutex_lock(mutex_t *mutex);

/* Only the owner may unlock. If tasks are waiting, the most urgent becomes the
   new owner at once. */
void mutex_unlock(mutex_t *mutex);

#endif
