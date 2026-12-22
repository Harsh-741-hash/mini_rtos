#ifndef TRACE_H
#define TRACE_H

#include "task.h"

/* Records when each task starts to run, to draw a timeline with
   tools/timeline.py. */

typedef struct {
    uint32_t time; /* in microseconds */
    const task_t *task;
    const char *mark; /* NULL for a task switch */
} trace_entry_t;

/* Starts recording, and forgets anything recorded before. When the buffer is
   full, the rest is only counted. Can be called before kernel_start(). */
void trace_start(trace_entry_t *buffer, uint32_t capacity);
void trace_stop(void);

/* Adds a note at this point in time. The text is not copied, so it must stay
   where it is. Interrupt handlers can use this too; their notes show up at the
   task they interrupted. */
void trace_mark(const char *text);

/* Stops recording and prints everything to the UART. */
void trace_print(void);

#endif
