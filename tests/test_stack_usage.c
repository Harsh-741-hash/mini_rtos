/* The report of unused stack must follow what the task really used. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 256
#define ARRAY_WORDS 120

static task_t task;
static uint32_t stack[STACK_WORDS];

__attribute__((noinline)) static void use_some(void)
{
    volatile uint32_t local[ARRAY_WORDS];
    for (int i = 0; i < ARRAY_WORDS; i++) {
        local[i] = 0;
    }
    (void)local[0];
}

static void run(void *arg)
{
    (void)arg;
    size_t before = task_stack_unused(&task);
    CHECK(before < STACK_WORDS);
    CHECK(before > STACK_WORDS / 2);

    use_some();
    size_t after = task_stack_unused(&task);
    CHECK(STACK_WORDS - after > ARRAY_WORDS);
    CHECK(STACK_WORDS - after < ARRAY_WORDS + 80);

    /* It reports the most ever used, so returning does not change it. */
    CHECK(task_stack_unused(&task) == after);
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "user", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
