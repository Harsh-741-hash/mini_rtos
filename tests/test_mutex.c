/* Only one task at a time may be between lock and unlock, even when it yields
   or sleeps there. */

#include "mutex.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define TASKS       4
#define ROUNDS      500

static const unsigned priority[TASKS] = {1, 1, 2, 3};

static task_t tasks[TASKS];
static uint32_t stacks[TASKS][STACK_WORDS];
static mutex_t mutex;
static volatile uint32_t inside; /* a task's number plus one */
static volatile uint32_t total;
static volatile uint32_t finished;

static void worker(void *arg)
{
    uint32_t me = (uint32_t)arg;

    for (uint32_t round = 0; round < ROUNDS; round++) {
        mutex_lock(&mutex);
        CHECK(inside == 0);
        inside = me + 1;

        uint32_t copy = total;
        if (round % 4 == me) {
            task_delay(1);
        } else {
            task_yield();
        }
        total = copy + 1; /* loses count if anyone else got in */

        CHECK(inside == me + 1);
        inside = 0;
        mutex_unlock(&mutex);

        if (round % 3 == 0) {
            task_delay(round % 5);
        }
    }

    mutex_lock(&mutex);
    finished++;
    if (finished == TASKS) {
        CHECK(total == TASKS * ROUNDS);
        test_pass();
    }
    mutex_unlock(&mutex);
    for (;;) {
        task_delay(1000);
    }
}

int main(void)
{
    test_start();
    mutex_init(&mutex);
    for (uint32_t i = 0; i < TASKS; i++) {
        task_create(&tasks[i], "worker", worker, (void *)i, priority[i],
                    stacks[i], STACK_WORDS);
    }
    kernel_start();
}
