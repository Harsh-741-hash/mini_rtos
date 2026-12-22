#ifndef TASK_H
#define TASK_H

#include "list.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TICK_HZ 1000u

/* A higher number is more urgent. Priority 0 belongs to the idle task. */
#define TASK_PRIORITIES 8

/* Of these, 16 hold the saved registers, up to 23 at the far end are kept free
   to catch overflows, and the rest is room for the task's calls. */
#define TASK_MIN_STACK_WORDS 96

/* The longest delay. Anything more would look like the past. */
#define TASK_MAX_DELAY 0x7FFFFFFEu

/* Timeouts for the calls that wait for something. Any other value is a number
   of ticks, counted as in task_delay(). Anything but NO_WAIT is for tasks only,
   outside critical sections. */
#define NO_WAIT      0u
#define WAIT_FOREVER 0xFFFFFFFFu

/* The caller owns this memory, but only the kernel should touch the fields. */
typedef struct task {
    uint32_t *sp; /* must stay first: the assembly in task.c relies on it */
    list_node_t node;      /* in a ready list or the delayed list */
    list_node_t wait_node; /* in the list of whatever it waits for */
    const char *name;
    uint32_t *stack;  /* its lowest address, where an overflow arrives */
    uint32_t guard;   /* address of the protected 32 bytes in the stack */
    list_node_t *waiters; /* the list that wait_node is in */
    void *wait_item;      /* used by queues and events */
    struct task *next_task;   /* the one created before it */
    struct mutex *held;       /* the mutexes it owns */
    struct mutex *blocked_on; /* the mutex it waits for */
    uint32_t wake_tick;
    uint8_t priority;      /* may be raised while it holds a mutex */
    uint8_t base_priority; /* as given to task_create() */
    bool is_ready;
    bool is_delayed;
    bool is_waiting;
    bool timed_out; /* how the last wait ended */
} task_t;

/* Adds a task with a priority from 1 to TASK_PRIORITIES - 1. All tasks must be
   created before kernel_start(), and an entry function must never return.

   The task_t and the stack must be static or global: kernel_start() reuses
   main's stack for interrupts, so main's local variables are lost. */
void task_create(task_t *task, const char *name, void (*entry)(void *),
                 void *arg, unsigned priority, uint32_t *stack,
                 size_t stack_words);

/* Runs the most urgent task. Among equals, the first one created. */
__attribute__((noreturn)) void kernel_start(void);

/* Lets other tasks of the same priority go first. More urgent ones never have
   to wait for this, and less urgent ones do not get a turn from it. */
void task_yield(void);

/* The next two put the task to sleep, so they must not be called from an
   interrupt handler or inside a critical section. */

/* Sleeps for at least this many full ticks, and less than one tick more unless
   something else keeps the CPU busy. 0 is the same as task_yield(). */
void task_delay(uint32_t ticks);

/* For work that repeats at a fixed rate:

       uint32_t last_wake = tick_count();
       for (;;) {
           task_delay_until(&last_wake, 10);
           ...
       }

   Adds period to *last_wake and sleeps until that tick, so the time spent
   working does not add up. If that tick has already come, it returns false
   without sleeping. */
bool task_delay_until(uint32_t *last_wake, uint32_t period);

/* How many words of its stack a task has never used so far. */
size_t task_stack_unused(const task_t *task);

/* Ticks since kernel_start(). Wraps to 0 after about 49 days. */
uint32_t tick_count(void);

#endif
