/* Creates the same task twice, which would tie a knot in the ready list. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static task_t task;
static uint32_t stacks[2][STACK_WORDS];

static void run(void *arg)
{
    (void)arg;
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "first", run, 0, 1, stacks[0], STACK_WORDS);
    task_create(&task, "second", run, 0, 1, stacks[1], STACK_WORDS);
    kernel_start();
}
