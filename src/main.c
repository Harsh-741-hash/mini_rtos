/* Demo: two tasks take turns printing. */

#include "task.h"
#include "uart.h"

#define STACK_WORDS 128

static task_t task_a, task_b;
static uint32_t stack_a[STACK_WORDS], stack_b[STACK_WORDS];

static void print_three_times(void *arg)
{
    for (char count = '1'; count <= '3'; count++) {
        uart_puts(arg);
        uart_puts(": ");
        uart_putc(count);
        uart_puts("\n");
        task_yield();
    }

    for (;;) {
        task_yield();
    }
}

int main(void)
{
    uart_init();
    uart_puts("Mini RTOS: boot ok\n");

    task_create(&task_a, "a", print_three_times, "task a", stack_a, STACK_WORDS);
    task_create(&task_b, "b", print_three_times, "task b", stack_b, STACK_WORDS);
    kernel_start();
}
