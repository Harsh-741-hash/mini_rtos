/* Two tasks take turns in a known order, and the trace must show exactly that,
   with times that agree with the tick. */

#include "task.h"
#include "test.h"
#include "trace.h"

#define STACK_WORDS 128
#define CAPACITY    8

static task_t urgent, other;
static uint32_t urgent_stack[STACK_WORDS], other_stack[STACK_WORDS];
static trace_entry_t trace[CAPACITY + 1];

static void run_urgent(void *arg)
{
    (void)arg;
    trace_mark("hello");
    task_delay(10);
    task_delay(20);
    trace_stop();
    trace_mark("not recorded");

    static const struct {
        const task_t *task;
        const char *mark;
        uint32_t tick;
    } expected[] = {
        {&urgent, NULL, 0}, {&urgent, "hello", 0}, {&other, NULL, 0},
        {&urgent, NULL, 11}, {&other, NULL, 11}, {&urgent, NULL, 32},
    };
    for (uint32_t i = 0; i < 6; i++) {
        CHECK(trace[i].task == expected[i].task);
        CHECK((trace[i].mark == NULL) == (expected[i].mark == NULL));
        CHECK(trace[i].time / 1000 == expected[i].tick);
        CHECK(i == 0 || trace[i].time >= trace[i - 1].time);
    }
    CHECK(trace[6].task == NULL);

    /* It starts with whoever is running, and never writes past its buffer. */
    trace_start(trace, CAPACITY);
    for (int i = 0; i < 20; i++) {
        trace_mark("again");
    }
    CHECK(trace[0].task == &urgent && trace[0].mark == NULL);
    CHECK(trace[CAPACITY - 1].mark != NULL);
    CHECK(trace[CAPACITY].task == NULL);
    trace_print(); /* run.py checks this */
    test_pass();
}

static void run_other(void *arg)
{
    (void)arg;
    for (;;) {
    }
}

int main(void)
{
    test_start();
    trace_start(trace, CAPACITY);
    task_create(&urgent, "urgent", run_urgent, 0, 2, urgent_stack, STACK_WORDS);
    task_create(&other, "other", run_other, 0, 1, other_stack, STACK_WORDS);
    kernel_start();
}
