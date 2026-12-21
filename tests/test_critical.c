/* Critical sections must hold back the tick and task switches, also when they
   are nested, and let them through at the outermost exit. */

#include "critical.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS   128
#define SCB_ICSR      (*(volatile uint32_t *)0xE000ED04u)
#define ICSR_PENDSTSET (1u << 26)

static task_t checker, other;
static uint32_t checker_stack[STACK_WORDS], other_stack[STACK_WORDS];
static volatile uint32_t other_runs;

static uint32_t interrupts_off(void)
{
    uint32_t primask;
    __asm__ volatile("mrs %0, primask" : "=r"(primask));
    return primask;
}

static void run_checker(void *arg)
{
    (void)arg;
    CHECK(!interrupts_off());

    /* First a tick. */
    uint32_t outer = critical_enter();
    uint32_t ticks_before = tick_count();
    CHECK(interrupts_off());

    uint32_t inner = critical_enter();
    while ((SCB_ICSR & ICSR_PENDSTSET) == 0) {
        /* wait for a tick to be due */
    }
    critical_exit(inner);
    CHECK(interrupts_off()); /* the inner exit must let nothing through */
    CHECK(tick_count() == ticks_before);
    critical_exit(outer);
    CHECK(!interrupts_off());
    CHECK(tick_count() == ticks_before + 1);

    /* Then a switch, straight after a tick so that another is not due. If both
       came at once there would be two switches, ending up back here. */
    ticks_before = tick_count();
    while (tick_count() == ticks_before) {
    }
    outer = critical_enter();
    uint32_t runs_before = other_runs;
    inner = critical_enter();
    task_yield();
    critical_exit(inner);
    CHECK(other_runs == runs_before);
    critical_exit(outer);
    CHECK(other_runs != runs_before);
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
