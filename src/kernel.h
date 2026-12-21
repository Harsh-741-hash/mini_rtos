#ifndef KERNEL_H
#define KERNEL_H

/* For the kernel's own files. Programs should not include this. */

#include "task.h"

extern task_t *volatile current_task;

/* Puts the current task to sleep until another one wakes it through the same
   list, or the timeout runs out. Call it inside a critical section with the
   state from critical_enter(); it leaves the critical section.
   Returns false if the timeout ran out. */
bool task_wait(list_node_t *waiters, uint32_t timeout, uint32_t state);

/* Wakes the most urgent waiting task, or among equals the one that has waited
   longest. Returns NULL if there is none. Call with interrupts off. */
task_t *task_wake_one(list_node_t *waiters);

#endif
