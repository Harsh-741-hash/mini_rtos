/* The kernel stops while there are still characters in the send buffer. They must
   come out before the error message. run.py reads slowly, so the buffer fills. */

#include "critical.h"
#include "mutex.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 128

static task_t task;
static uint32_t stack[STACK_WORDS];
static mutex_t mutex;

static void run(void *arg)
{
    (void)arg;
    for (int i = 0; i < 80000; i++) {
        uart_putc((char)('0' + i % 10));
    }
    uart_puts("last words\n");
    mutex_unlock(&mutex);
    test_pass();
}

int main(void)
{
    test_start();
    uart_send_by_interrupt();
    mutex_init(&mutex);
    task_create(&task, "hasty", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
