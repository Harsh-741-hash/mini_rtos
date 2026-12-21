/* Asks for a stack that is too small. The kernel must refuse. */

#include "task.h"
#include "test.h"

static task_t task;
static uint32_t stack[TASK_MIN_STACK_WORDS];

static void never_runs(void *arg)
{
    (void)arg;
    test_fail("the task ran\n");
}

int main(void)
{
    test_start();
    task_create(&task, "tiny", never_runs, 0, 1, stack, TASK_MIN_STACK_WORDS - 1);
    test_pass();
}
