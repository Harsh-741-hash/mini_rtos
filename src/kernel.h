#ifndef KERNEL_H
#define KERNEL_H

/* For the kernel's own files. Programs should not include this. */

#include "task.h"

extern task_t *volatile current_task;

/* Asks for a switch if a different task should be running now. It happens as
   soon as interrupts are on and no interrupt handler is active. */
void task_request_switch(void);

/* True if this address is where the current task's stack overflows to. */
bool task_is_stack_overflow(uint32_t address);

/* Microseconds since the start, for the trace. Wraps after about 71 minutes.
   Call with interrupts off. */
uint32_t task_time_us(void);

/* Tells the trace that current_task has changed. */
void trace_switch(void);

/* True inside any interrupt or exception handler. */
bool task_in_interrupt(void);

/* True if the caller can be put to sleep. */
bool task_can_sleep(uint32_t state);

/* Stops the kernel if the caller cannot be put to sleep. The state is from the
   critical_enter() that the caller has just done. */
void task_check_can_sleep(uint32_t state);

/* The same for a call with a timeout, unless that is NO_WAIT. Calls check this
   first, even if they then do not have to wait. Otherwise a mistake would only
   show up on the day that they do. */
void task_check_can_wait(uint32_t timeout, uint32_t state);

/* Puts the current task to sleep until another one wakes it through the same
   list, or the timeout runs out. Call it inside a critical section with the
   state from critical_enter(); it leaves the critical section.
   Returns false if the timeout ran out. Use task_check_can_wait() before. */
bool task_wait(list_node_t *waiters, uint32_t timeout, uint32_t state);

/* Wakes the most urgent waiting task, or among equals the one that has waited
   longest. Returns NULL if there is none. Call with interrupts off. */
task_t *task_wake_one(list_node_t *waiters);

#endif
