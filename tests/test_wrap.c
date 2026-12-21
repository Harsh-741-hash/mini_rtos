/* Delays must keep working while the tick counter wraps from its maximum to 0.
   Both tasks sleep most of the time, so this also needs the idle task. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

extern volatile uint32_t kernel_ticks; /* in task.c */

static task_t slow, fast;
static uint32_t slow_stack[STACK_WORDS], fast_stack[STACK_WORDS];
static volatile uint32_t fast_wakes;

static void run_fast(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t start = tick_count();
        task_delay(1);
        CHECK(tick_count() - start == 2);
        fast_wakes++;
    }
}

static void run_slow(void *arg)
{
    (void)arg;
    uint32_t start = tick_count();
    CHECK(start > 0xFFFFFFF0u);

    task_delay(20); /* wakes after the wrap, while "fast" wakes on both sides */
    CHECK(tick_count() == start + 21);
    CHECK(tick_count() < 100);
    CHECK(fast_wakes == 10);
    test_pass();
}

int main(void)
{
    test_start();
    kernel_ticks = 0xFFFFFFF8u;
    task_create(&slow, "slow", run_slow, 0, 1, slow_stack, STACK_WORDS);
    task_create(&fast, "fast", run_fast, 0, 2, fast_stack, STACK_WORDS);
    kernel_start();
}
