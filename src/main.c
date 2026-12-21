/* Demo: an urgent task that reports four times a second, and a less urgent one
   that keeps the CPU busy in between without delaying it. */

#include "task.h"
#include "uart.h"

#define STACK_WORDS 128

static task_t report_task, busy_task;
static uint32_t report_stack[STACK_WORDS], busy_stack[STACK_WORDS];
static volatile uint32_t work_done;

static void report(void *arg)
{
    (void)arg;
    uint32_t last_wake = tick_count();

    for (;;) {
        task_delay_until(&last_wake, TICK_HZ / 4);
        uart_puts("tick ");
        uart_put_hex(tick_count());
        uart_puts("  work done ");
        uart_put_hex(work_done);
        uart_puts("\n");
    }
}

static void work(void *arg)
{
    (void)arg;
    for (;;) {
        work_done++;
    }
}

int main(void)
{
    uart_init();
    uart_puts("Mini RTOS: boot ok\n");

    task_create(&busy_task, "busy", work, 0, 1, busy_stack, STACK_WORDS);
    task_create(&report_task, "report", report, 0, 2, report_stack, STACK_WORDS);
    kernel_start();
}
