#ifndef SCHED_H
#define SCHED_H

#include "task.h"

/* Decides which task runs. This part knows nothing about the CPU, so it is
   also tested on the PC. Callers must keep interrupts off.

   At least one task must always be ready; the idle task sees to that. */

void sched_init(void);

/* Puts a task behind the others of its priority. */
void sched_make_ready(task_t *task);

/* Takes a ready task out until wake_tick, which must be 1 to 0x7FFFFFFF ticks
   ahead of now. */
void sched_delay(task_t *task, uint32_t wake_tick);

/* Takes a ready task out until sched_wake_one() picks it from this list. With
   has_timeout it also wakes at wake_tick, and then timed_out is set. */
void sched_wait(task_t *task, list_node_t *waiters, bool has_timeout,
                uint32_t wake_tick);

/* Makes the most urgent task in the list ready, or among equals the one that
   has waited longest. Returns NULL if the list is empty. */
task_t *sched_wake_one(list_node_t *waiters);

/* Makes this waiting task ready, wherever it is in its list. */
void sched_wake(task_t *task);

/* The task that sched_wake_one() would pick, or NULL. */
task_t *sched_first_waiting(const list_node_t *waiters);

/* The one after it in the same list, or NULL. */
task_t *sched_next_waiting(const task_t *task);

/* Changes a task's priority and moves it to its new place in whatever list it
   is in. It goes behind its new equals when raised and ahead of them when
   lowered, so a running task does not lose its turn. */
void sched_set_priority(task_t *task, unsigned priority);

/* Makes every task ready whose wake_tick has come. Call once for each tick. */
void sched_wake_due(uint32_t now);

/* Moves a task behind the others of its priority, if it is ready. */
void sched_rotate(task_t *task);

/* The task that should be running: the first one of the highest priority. */
task_t *sched_next(void);

#endif
