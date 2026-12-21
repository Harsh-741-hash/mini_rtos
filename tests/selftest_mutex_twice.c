/* A task locks a mutex it already holds, and would wait for itself forever. The
   kernel must stop. */

#include "mutex.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static task_t task;
static uint32_t stack[STACK_WORDS];
static mutex_t mutex;

static void run(void *arg)
{
    (void)arg;
    mutex_lock(&mutex);
    mutex_lock(&mutex);
    test_pass();
}

int main(void)
{
    test_start();
    mutex_init(&mutex);
    task_create(&task, "greedy", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
