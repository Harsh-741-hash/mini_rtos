/* Priority inversion, and the cure. A low-priority task holds a lock that a
   high-priority task needs, and a medium-priority task keeps the CPU busy.

   Round 0 uses a semaphore as the lock. It has no owner, so nobody can tell
   that "low" is holding up "high", and "medium" delays them both.
   Round 1 uses a mutex. "low" inherits the high priority and gets it done.

   make timeline draws both rounds from the trace at the end. */

#include "mutex.h"
#include "semaphore.h"
#include "task.h"
#include "test.h"
#include "trace.h"
#include "uart.h"

#define STACK_WORDS   128
#define ROUND_TICKS   200
#define MEDIUM_TICKS  50

static task_t low, medium, high;
static uint32_t low_stack[STACK_WORDS], medium_stack[STACK_WORDS];
static uint32_t high_stack[STACK_WORDS];

static semaphore_t semaphore;
static mutex_t mutex;
static volatile uint32_t medium_done[2]; /* tick */
static trace_entry_t trace[64];

static void lock(uint32_t round)
{
    if (round == 0) {
        semaphore_take(&semaphore, WAIT_FOREVER);
    } else {
        mutex_lock(&mutex);
    }
}

static void unlock(uint32_t round)
{
    if (round == 0) {
        semaphore_give(&semaphore);
    } else {
        mutex_unlock(&mutex);
    }
}

static void sleep_until_round(uint32_t round, uint32_t offset)
{
    uint32_t wake = round * ROUND_TICKS;
    task_delay_until(&wake, ROUND_TICKS + offset);
}

static void run_low(void *arg)
{
    (void)arg;
    for (uint32_t round = 0; round < 2; round++) {
        sleep_until_round(round, 0);
        lock(round);
        trace_mark("gets the lock");
        for (volatile uint32_t work = 0; work < 40000; work++) {
            /* a fixed amount of work, some ticks long, however often this
               task is interrupted */
        }
        trace_mark("gives it back");
        unlock(round);
    }
    for (;;) {
        task_delay(1000);
    }
}

static void run_high(void *arg)
{
    uint32_t waited[2];
    (void)arg;

    for (uint32_t round = 0; round < 2; round++) {
        sleep_until_round(round, 2);
        uint32_t start = tick_count();
        trace_mark("wants it");
        lock(round);
        trace_mark("gets it");
        waited[round] = tick_count() - start;
        if (round == 0) {
            CHECK(medium_done[0] != 0); /* overtaken by a less urgent task */
        } else {
            CHECK(medium_done[1] == 0); /* not this time */
        }
        unlock(round);
    }

    uart_puts("ticks waited with a semaphore: ");
    uart_put_dec(waited[0]);
    uart_puts(", with a mutex: ");
    uart_put_dec(waited[1]);
    uart_puts("\n");
    CHECK(waited[0] >= MEDIUM_TICKS);
    CHECK(waited[1] < MEDIUM_TICKS / 2);

    task_delay(ROUND_TICKS); /* "medium" must still get its turn in the end */
    CHECK(medium_done[1] != 0);
    CHECK(low.priority == 1);
    trace_print();
    test_pass();
}

static void run_medium(void *arg)
{
    (void)arg;
    for (uint32_t round = 0; round < 2; round++) {
        sleep_until_round(round, 3);
        uint32_t start = tick_count();
        while (tick_count() - start < MEDIUM_TICKS) {
        }
        medium_done[round] = tick_count();
    }
    for (;;) {
        task_delay(1000);
    }
}

int main(void)
{
    test_start();
    trace_start(trace, 64);
    semaphore_init(&semaphore, 1, 1);
    mutex_init(&mutex);
    task_create(&low, "low", run_low, 0, 1, low_stack, STACK_WORDS);
    task_create(&medium, "medium", run_medium, 0, 2, medium_stack, STACK_WORDS);
    task_create(&high, "high", run_high, 0, 3, high_stack, STACK_WORDS);
    kernel_start();
}
