/* Times the tick against a separate timer on the board, which counts down once
   per CPU clock cycle. */

#include "board.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS   128
#define TICKS         100u
#define CYCLES        (TICKS * (CPU_CLOCK_HZ / TICK_HZ))

#define TIMER0_CTRL   (*(volatile uint32_t *)0x40000000u)
#define TIMER0_VALUE  (*(volatile uint32_t *)0x40000004u)
#define TIMER0_RELOAD (*(volatile uint32_t *)0x40000008u)

static task_t task;
static uint32_t stack[STACK_WORDS];

static uint32_t wait_for_next_tick(void)
{
    uint32_t now = tick_count();
    while (tick_count() == now) {
    }
    return TIMER0_VALUE;
}

static void run(void *arg)
{
    (void)arg;
    TIMER0_RELOAD = 0xFFFFFFFFu;
    TIMER0_VALUE = 0xFFFFFFFFu;
    TIMER0_CTRL = 1;

    uint32_t start = wait_for_next_tick();
    for (uint32_t i = 1; i < TICKS; i++) {
        wait_for_next_tick();
    }
    uint32_t cycles = start - wait_for_next_tick();

    /* Within 0.01%, which leaves room for the polling loop. */
    CHECK(cycles > CYCLES - CYCLES / 10000);
    CHECK(cycles < CYCLES + CYCLES / 10000);
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "timer", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
