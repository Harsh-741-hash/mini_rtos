/* Demo: type something. The UART interrupt puts each character in a queue, and
   the echo task sleeps until there is one. A second task prints the time. A
   mutex keeps their lines from getting mixed up. */

#include "mutex.h"
#include "queue.h"
#include "task.h"
#include "uart.h"

#define STACK_WORDS 128

static task_t clock_task, echo_task;
static uint32_t clock_stack[STACK_WORDS], echo_stack[STACK_WORDS];

static mutex_t output;
static queue_t typed;
static char typed_buffer[16];

static void show_clock(void *arg)
{
    (void)arg;
    uint32_t last_wake = tick_count();

    for (;;) {
        task_delay_until(&last_wake, 5 * TICK_HZ);
        mutex_lock(&output);
        uart_puts("[tick ");
        uart_put_hex(tick_count());
        uart_puts("]\n");
        mutex_unlock(&output);
    }
}

static void echo(void *arg)
{
    (void)arg;
    for (;;) {
        char c;
        queue_receive(&typed, &c, WAIT_FOREVER);
        mutex_lock(&output);
        uart_puts("you typed: ");
        uart_putc(c);
        uart_puts("\n");
        mutex_unlock(&output);
    }
}

int main(void)
{
    uart_init();
    uart_puts("Mini RTOS: boot ok. Type something.\n");

    mutex_init(&output);
    queue_init(&typed, typed_buffer, sizeof(char), sizeof(typed_buffer));
    uart_receive_into(&typed);

    task_create(&clock_task, "clock", show_clock, 0, 1, clock_stack, STACK_WORDS);
    task_create(&echo_task, "echo", echo, 0, 2, echo_stack, STACK_WORDS);
    kernel_start();
}
