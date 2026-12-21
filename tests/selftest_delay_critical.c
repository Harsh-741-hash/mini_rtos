/* Sleeps inside a critical section, where no other task could take over. The
   kernel must stop instead of carrying on with a task that should be asleep. */

#include "critical.h"
#include "task.h"
#include "test.h"

static task_t task;
static uint32_t stack[TASK_MIN_STACK_WORDS * 2];

static void run(void *arg)
{
    (void)arg;
    critical_enter();
    task_delay(1);
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "sleeper", run, 0, 1, stack, TASK_MIN_STACK_WORDS * 2);
    kernel_start();
}
