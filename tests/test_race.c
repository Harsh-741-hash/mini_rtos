/* Two tasks add to the same counter. Without protection some additions are
   lost; inside a critical section none are.

   counter++ is really three steps: load, add, store. If the tick lands between
   the load and the store, the other task's additions are overwritten. */

#include "critical.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 128
#define ADDS        1000000u /* per task, for each counter */

static task_t tasks[2];
static uint32_t stacks[2][STACK_WORDS];
static volatile uint32_t unprotected;
static volatile uint32_t protected;
static volatile uint32_t finished[2];

static void worker(void *arg)
{
    uint32_t me = (uint32_t)arg;

    for (uint32_t i = 0; i < ADDS; i++) {
        unprotected++;
    }
    for (uint32_t i = 0; i < ADDS; i++) {
        uint32_t state = critical_enter();
        protected++;
        critical_exit(state);
    }

    finished[me] = 1;
    while (!finished[1 - me]) {
    }
    if (me == 1) {
        for (;;) {
        }
    }

    uart_puts("additions lost without protection: ");
    uart_put_hex(2 * ADDS - unprotected);
    uart_puts("\n");
    CHECK(unprotected < 2 * ADDS);
    CHECK(protected == 2 * ADDS);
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
