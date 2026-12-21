/* Demo: two tasks that never give up the CPU, and still both run. */

#include "task.h"
#include "uart.h"

#define STACK_WORDS 128

static task_t task_a, task_b;
static uint32_t stack_a[STACK_WORDS], stack_b[STACK_WORDS];

static void print_twice_a_second(const char *text, uint32_t first_tick)
{
    uint32_t next = first_tick;

    for (;;) {
        /* Busy waiting, with no task_yield(): only the tick can switch away.
           The subtraction still works when the counter wraps. */
        while ((int32_t)(tick_count() - next) < 0) {
        }
        next += TICK_HZ / 2;
        uart_puts(text);
    }
}

static void run_a(void *arg)
{
    (void)arg;
    print_twice_a_second("task a\n", 0);
}

static void run_b(void *arg)
{
    (void)arg;
    print_twice_a_second("      task b\n", TICK_HZ / 4);
}

int main(void)
{
    uart_init();
    uart_puts("Mini RTOS: boot ok\n");

    task_create(&task_a, "a", run_a, 0, stack_a, STACK_WORDS);
    task_create(&task_b, "b", run_b, 0, stack_b, STACK_WORDS);
    kernel_start();
}
