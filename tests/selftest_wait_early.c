/* Waits for a queue before any task exists. The kernel must notice before it
   writes to the task that is not there, which would hit the vector table. */

#include "queue.h"
#include "test.h"
#include "uart.h"

#define VECTORS 48

static queue_t queue;
static uint32_t buffer[1];
static uint32_t copy[VECTORS];

static uint32_t vector(uintptr_t index)
{
    return *(volatile uint32_t *)(index * 4);
}

void test_after_fault(void)
{
    for (uintptr_t i = 0; i < VECTORS; i++) {
        if (vector(i) != copy[i]) {
            uart_puts("the vector table was damaged\n");
            return;
        }
    }
    uart_puts("the vector table is intact\n");
}

int main(void)
{
    uint32_t item;

    test_start();
    for (uintptr_t i = 0; i < VECTORS; i++) {
        copy[i] = vector(i);
    }
    queue_init(&queue, buffer, sizeof(item), 1);
    queue_receive(&queue, &item, 5);
    test_pass();
}
