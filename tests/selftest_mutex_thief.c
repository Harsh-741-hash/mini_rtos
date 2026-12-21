/* A task unlocks a mutex that another task holds. The kernel must stop. */

#include "mutex.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static task_t owner, thief;
static uint32_t owner_stack[STACK_WORDS], thief_stack[STACK_WORDS];
static mutex_t mutex;

static void run_owner(void *arg)
{
    (void)arg;
    mutex_lock(&mutex);
    for (;;) {
        task_delay(10);
    }
}

static void run_thief(void *arg)
{
    (void)arg;
    mutex_unlock(&mutex);
    test_pass();
}

int main(void)
{
    test_start();
    mutex_init(&mutex);
    task_create(&owner, "owner", run_owner, 0, 2, owner_stack, STACK_WORDS);
    task_create(&thief, "thief", run_thief, 0, 1, thief_stack, STACK_WORDS);
    kernel_start();
}
