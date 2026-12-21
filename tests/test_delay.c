/* Measures delays with a separate timer on the board, which counts down once
   per CPU clock cycle. */

#include "board.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS   128
#define TICK_CYCLES   (CPU_CLOCK_HZ / TICK_HZ)

#define TIMER0_CTRL   (*(volatile uint32_t *)0x40000000u)
#define TIMER0_VALUE  (*(volatile uint32_t *)0x40000004u)
#define TIMER0_RELOAD (*(volatile uint32_t *)0x40000008u)

static task_t task, peer;
static uint32_t stack[STACK_WORDS], peer_stack[STACK_WORDS];
static volatile uint32_t peer_runs;

static void run_peer(void *arg)
{
    (void)arg;
    for (;;) {
        peer_runs++;
        task_yield();
    }
}

static void busy_cycles(uint32_t cycles)
{
    uint32_t start = TIMER0_VALUE;
    while (start - TIMER0_VALUE < cycles) {
    }
}

static void wait_for_tick(void)
{
    uint32_t now = tick_count();
    while (tick_count() == now) {
    }
}

static void check_length(uint32_t ticks, uint32_t tenths_into_tick)
{
    wait_for_tick();
    busy_cycles(tenths_into_tick * TICK_CYCLES / 10);

    uint32_t start = TIMER0_VALUE;
    task_delay(ticks);
    uint32_t cycles = start - TIMER0_VALUE;

    CHECK(cycles >= ticks * TICK_CYCLES);
    CHECK(cycles < (ticks + 1) * TICK_CYCLES + TICK_CYCLES / 50);
}

static void run(void *arg)
{
    (void)arg;
    TIMER0_RELOAD = 0xFFFFFFFFu;
    TIMER0_VALUE = 0xFFFFFFFFu;
    TIMER0_CTRL = 1;

    /* Starting early or late in a tick must not make a delay too short. */
    for (uint32_t tenths = 0; tenths < 10; tenths++) {
        check_length(1, tenths);
        check_length(3, tenths);
    }

    /* No delay at all still lets an equal task run. */
    wait_for_tick();
    uint32_t runs_before = peer_runs;
    uint32_t ticks_before = tick_count();
    task_delay(0);
    CHECK(peer_runs != runs_before);
    CHECK(tick_count() == ticks_before);

    /* A fixed rate stays fixed, however long the work takes each time. */
    uint32_t start = tick_count();
    uint32_t last_wake = start;
    for (uint32_t i = 1; i <= 20; i++) {
        busy_cycles((i % 8) * TICK_CYCLES);
        CHECK(task_delay_until(&last_wake, 10));
        CHECK(tick_count() == start + 10 * i);
    }

    /* Too late: say so, do not sleep, and keep to the original schedule. */
    start = last_wake;
    while (tick_count() - start < 25) {
    }
    CHECK(!task_delay_until(&last_wake, 10));
    CHECK(!task_delay_until(&last_wake, 10));
    CHECK(tick_count() == start + 25);
    CHECK(task_delay_until(&last_wake, 10));
    CHECK(tick_count() == start + 30);
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "timed", run, 0, 1, stack, STACK_WORDS);
    task_create(&peer, "peer", run_peer, 0, 1, peer_stack, STACK_WORDS);
    kernel_start();
}
