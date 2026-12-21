#ifndef TASK_H
#define TASK_H

#include <stddef.h>
#include <stdint.h>

/* 16 words hold the saved registers; the rest is room for the task's calls. */
#define TASK_MIN_STACK_WORDS 64

/* The caller owns this memory, but only the kernel should touch the fields. */
typedef struct task {
    uint32_t *sp; /* must stay first: the assembly in task.c relies on it */
    struct task *next;
    const char *name;
} task_t;

/* Adds a task. All tasks must be created before kernel_start(), and an entry
   function must never return.

   The task_t and the stack must be static or global: kernel_start() reuses
   main's stack for interrupts, so main's local variables are lost. */
void task_create(task_t *task, const char *name, void (*entry)(void *),
                 void *arg, uint32_t *stack, size_t stack_words);

/* Runs the first task that was created. Never returns. */
__attribute__((noreturn)) void kernel_start(void);

/* Lets the next task run. Returns when this task gets its turn again. */
void task_yield(void);

#endif
