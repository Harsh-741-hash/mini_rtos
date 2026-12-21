#include "semaphore.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS  128
#define WAITERS      4
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART0_TX_BIT (1u << 1)

static task_t main_task, waiter_tasks[WAITERS];
static uint32_t main_stack[STACK_WORDS], waiter_stacks[WAITERS][STACK_WORDS];

/* They start waiting in this order, one tick apart. The most urgent must be
   woken first, and the two equal ones in the order in which they came. */
static const unsigned waiter_priority[WAITERS] = {3, 5, 4, 5};
static const uint32_t expected_order[WAITERS] = {1, 3, 2, 0};

static semaphore_t counter, event;
static volatile uint32_t woken[WAITERS];
static volatile uint32_t woken_count;

void UART0_TX_Handler(void)
{
    CHECK(semaphore_give(&event));
}

static void run_waiter(void *arg)
{
    task_delay((uint32_t)arg);
    CHECK(semaphore_take(&event, WAIT_FOREVER));
    woken[woken_count++] = (uint32_t)arg;
    for (;;) {
        task_delay(1000);
    }
}

static void run_main(void *arg)
{
    (void)arg;

    /* Counting, up to the maximum and down to nothing. */
    CHECK(semaphore_take(&counter, NO_WAIT));
    CHECK(!semaphore_take(&counter, NO_WAIT));
    CHECK(semaphore_give(&counter));
    CHECK(semaphore_give(&counter));
    CHECK(semaphore_give(&counter));
    CHECK(!semaphore_give(&counter));
    CHECK(semaphore_take(&counter, 5));
    CHECK(semaphore_take(&counter, WAIT_FOREVER));
    CHECK(semaphore_take(&counter, NO_WAIT));

    /* Giving up after the timeout, like task_delay(). */
    uint32_t start = tick_count();
    CHECK(!semaphore_take(&counter, 5));
    CHECK(tick_count() == start + 6);

    /* The timeout must have left nothing behind: a later give has no waiter,
       so it has to count. */
    CHECK(semaphore_give(&counter));
    CHECK(semaphore_take(&counter, NO_WAIT));

    /* That took 6 ticks, so by now all the waiters are waiting. They are more
       urgent than this task, so each must run before the give that wakes it
       returns. The last one is woken from an interrupt handler. */
    CHECK(woken_count == 0);
    for (uint32_t i = 0; i < WAITERS; i++) {
        if (i < WAITERS - 1) {
            CHECK(semaphore_give(&event));
        } else {
            NVIC_ISER0 = UART0_TX_BIT;
            NVIC_ISPR0 = UART0_TX_BIT;
            __asm__ volatile("dsb\n isb");
        }
        CHECK(woken_count == i + 1);
        CHECK(woken[i] == expected_order[i]);
    }
    CHECK(!semaphore_take(&event, NO_WAIT)); /* all were handed over */
    test_pass();
}

int main(void)
{
    test_start();
    semaphore_init(&counter, 1, 3);
    semaphore_init(&event, 0, 1);
    task_create(&main_task, "main", run_main, 0, 1, main_stack, STACK_WORDS);
    for (uint32_t i = 0; i < WAITERS; i++) {
        task_create(&waiter_tasks[i], "waiter", run_waiter, (void *)i,
                    waiter_priority[i], waiter_stacks[i], STACK_WORDS);
    }
    kernel_start();
}
