/* An urgent task runs the moment it wakes, and nothing less urgent runs while
   it is busy. Equal tasks share what is left. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static task_t urgent, equal[2];
static uint32_t urgent_stack[STACK_WORDS], equal_stack[2][STACK_WORDS];
static volatile uint32_t runs[2];

static void run_equal(void *arg)
{
    for (;;) {
        runs[(uint32_t)arg]++;
    }
}

static void run_urgent(void *arg)
{
    (void)arg;
    CHECK(runs[0] == 0 && runs[1] == 0); /* created last, but goes first */

    for (int round = 0; round < 20; round++) {
        uint32_t start = tick_count();
        uint32_t before[2] = {runs[0], runs[1]};

        task_delay(5);

        /* The others never give up the CPU, so waking late would show. */
        CHECK(tick_count() == start + 6);
        CHECK(runs[0] != before[0]);
        CHECK(runs[1] != before[1]);
    }

    uint32_t before[2] = {runs[0], runs[1]};
    uint32_t start = tick_count();
    while (tick_count() - start < 10) {
        task_yield(); /* must not let less urgent tasks in */
    }
    CHECK(runs[0] == before[0]);
    CHECK(runs[1] == before[1]);
    test_pass();
}

int main(void)
{
    test_start();
    for (uint32_t id = 0; id < 2; id++) {
        task_create(&equal[id], "equal", run_equal, (void *)id, 1,
                    equal_stack[id], STACK_WORDS);
    }
    task_create(&urgent, "urgent", run_urgent, 0, TASK_PRIORITIES - 1,
                urgent_stack, STACK_WORDS);
    kernel_start();
}
