/* A task switch or a tick must never cut into another interrupt handler, even
   a low-priority one. The UART transmit interrupt is triggered by software. */

#include "task.h"
#include "test.h"

#define STACK_WORDS    128
#define SCB_ICSR       (*(volatile uint32_t *)0xE000ED04u)
#define ICSR_PENDSTSET (1u << 26)

#define NVIC_ISER0     (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0     (*(volatile uint32_t *)0xE000E200u)
#define NVIC_IPR3      (*(volatile uint8_t *)0xE000E403u) /* of interrupt 3 */
#define UART1_TX_BIT   (1u << 3)
#define LOW_PRIORITY   0x80u /* lower than the default 0, above the kernel's */

static task_t checker, other;
static uint32_t checker_stack[STACK_WORDS], other_stack[STACK_WORDS];
static volatile uint32_t other_runs, handler_runs;

void UART1_TX_Handler(void)
{
    uint32_t runs_before = other_runs;
    uint32_t ticks_before = tick_count();

    /* One thing at a time: a tick and a yield together switch twice. */
    if (handler_runs == 0) {
        task_yield();
    } else {
        while ((SCB_ICSR & ICSR_PENDSTSET) == 0) {
            /* wait for a tick to be due */
        }
    }
    CHECK(other_runs == runs_before);
    CHECK(tick_count() == ticks_before);
    handler_runs++;
}

static void trigger_handler(void)
{
    NVIC_ISPR0 = UART1_TX_BIT;
    __asm__ volatile("dsb\n isb");
}

static void run_checker(void *arg)
{
    (void)arg;
    NVIC_IPR3 = LOW_PRIORITY;
    NVIC_ISER0 = UART1_TX_BIT;

    /* Start straight after a tick, so that the next one is not due yet. */
    uint32_t ticks_before = tick_count();
    while (tick_count() == ticks_before) {
    }

    uint32_t runs_before = other_runs;
    trigger_handler();
    CHECK(handler_runs == 1);
    CHECK(other_runs != runs_before); /* the switch came right after */

    ticks_before = tick_count();
    trigger_handler();
    CHECK(handler_runs == 2);
    CHECK(tick_count() == ticks_before + 1); /* and so did the tick */
    test_pass();
}

static void run_other(void *arg)
{
    (void)arg;
    for (;;) {
        other_runs++;
        task_yield();
    }
}

int main(void)
{
    test_start();
    task_create(&checker, "checker", run_checker, 0, 1, checker_stack, STACK_WORDS);
    task_create(&other, "other", run_other, 0, 1, other_stack, STACK_WORDS);
    kernel_start();
}
