/* A task returns on purpose. The kernel must stop and name it. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static task_t good, bad;
static uint32_t good_stack[STACK_WORDS], bad_stack[STACK_WORDS];

static void runs_forever(void *arg)
{
    (void)arg;
    for (;;) {
        task_yield();
    }
}

static void returns(void *arg)
{
    (void)arg;
    task_yield();
}

int main(void)
{
    test_start();
    task_create(&good, "good", runs_forever, 0, 1, good_stack, STACK_WORDS);
    task_create(&bad, "bad", returns, 0, 1, bad_stack, STACK_WORDS);
    kernel_start();
}
