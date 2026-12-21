/* run.py types 1,010 digits. QEMU delivers them much faster than a real serial
   line would, so the queue has room for 1,000 of them. Those must arrive in
   order, and the 10 that do not fit must be counted. */

#include "queue.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 128
#define CAPACITY    1000
#define EXTRA       10

static task_t task;
static uint32_t stack[STACK_WORDS];
static queue_t queue;
static char buffer[CAPACITY];

static void run(void *arg)
{
    char c;
    (void)arg;

    while (uart_receive_dropped() < EXTRA) {
        task_delay(1);
    }
    for (int i = 0; i < CAPACITY; i++) {
        CHECK(queue_receive(&queue, &c, NO_WAIT));
        CHECK(c == '0' + i % 10);
    }
    CHECK(!queue_receive(&queue, &c, 5));
    CHECK(uart_receive_dropped() == EXTRA);
    test_pass();
}

int main(void)
{
    test_start();
    queue_init(&queue, buffer, sizeof(char), CAPACITY);
    uart_receive_into(&queue);
    task_create(&task, "reader", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
