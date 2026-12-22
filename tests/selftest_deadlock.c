/* Three tasks each hold one mutex and want the next one's. The last of them
   closes the circle, and the kernel must stop and show it. */

#include "mutex.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define TASKS       3

static task_t tasks[TASKS];
static uint32_t stacks[TASKS][STACK_WORDS];
static mutex_t mutexes[TASKS];

static void run(void *arg)
{
    uint32_t me = (uint32_t)arg;

    mutex_lock(&mutexes[me]);
    task_delay(5 + 5 * me); /* until every task has its first one */
    mutex_lock(&mutexes[(me + 1) % TASKS]);
    test_pass();
}

int main(void)
{
    static const char *const names[TASKS] = {"red", "green", "blue"};

    test_start();
    for (uint32_t i = 0; i < TASKS; i++) {
        mutex_init(&mutexes[i]);
        task_create(&tasks[i], names[i], run, (void *)i, 1 + i, stacks[i], STACK_WORDS);
    }
    kernel_start();
}
