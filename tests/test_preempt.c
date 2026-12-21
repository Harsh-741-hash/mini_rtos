/* Neither task ever yields, so each can only see the other make progress if
   the tick switches between them. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define TURNS       20

static task_t tasks[2];
static uint32_t stacks[2][STACK_WORDS];
static volatile uint32_t progress[2];
static volatile uint32_t finished;

static void worker(void *arg)
{
    uint32_t me = (uint32_t)arg;
    uint32_t turns_seen = 0;
    uint32_t last = progress[1 - me];

    while (turns_seen < TURNS) {
        progress[me]++;
        if (progress[1 - me] != last) {
            last = progress[1 - me];
            turns_seen++;
        }
    }

    if (me == 0) {
        finished = 1;
        for (;;) {
            progress[me]++; /* keep going so that the other task can finish */
        }
    }
    while (!finished) {
        progress[me]++;
    }
    CHECK(tick_count() >= TURNS);
    test_pass();
}

int main(void)
{
    test_start();
    for (uint32_t id = 0; id < 2; id++) {
        task_create(&tasks[id], "worker", worker, (void *)id, 1, stacks[id],
                    STACK_WORDS);
    }
    kernel_start();
}
