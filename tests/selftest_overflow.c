/* Runs out of stack through deep recursion. The memory protection must stop it
   before it damages what lies below the stack. Another task runs first, so the
   protection has to follow the switch from one stack to the other. */

#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 128
#define UNTOUCHED   0x12345678u

static struct {
    uint32_t below[256];
    uint32_t stack[STACK_WORDS];
} memory;
static task_t deep, first;
static uint32_t first_stack[STACK_WORDS];

__attribute__((noinline)) static uint32_t recurse(uint32_t depth)
{
    volatile uint32_t local = depth;
    if (depth == 0) {
        return 0;
    }
    return recurse(depth - 1) + local;
}

static void run_first(void *arg)
{
    (void)arg;
    task_delay(1000);
}

static void run_deep(void *arg)
{
    (void)arg;
    recurse(50); /* 200 or more words */
    test_pass();
}

void test_after_fault(void)
{
    for (int i = 0; i < 256; i++) {
        if (memory.below[i] != UNTOUCHED) {
            uart_puts("memory below the stack was damaged\n");
            return;
        }
    }
    uart_puts("memory below the stack is intact\n");
}

int main(void)
{
    test_start();
    for (int i = 0; i < 256; i++) {
        memory.below[i] = UNTOUCHED;
    }
    task_create(&deep, "deep", run_deep, 0, 1, memory.stack, STACK_WORDS);
    task_create(&first, "first", run_first, 0, 2, first_stack, STACK_WORDS);
    kernel_start();
}
