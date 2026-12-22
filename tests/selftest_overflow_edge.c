/* The worst case for an overflow: the stack pointer is at the very bottom of
   the guard. The MPU stops the write, but the CPU then saves 32 bytes of
   registers below the guard. They must still land inside the task's stack. */

#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 128
#define UNTOUCHED   0x12345678u

__attribute__((aligned(32))) static struct {
    uint32_t below[64];
    uint32_t stack[STACK_WORDS];
} memory;
task_t edge_task; /* not static, because the assembly refers to it by name */

__attribute__((naked)) static void run(__attribute__((unused)) void *arg)
{
    __asm__ volatile(
        "ldr  r0, =edge_task  \n"
        "ldr  r0, [r0, %0]    \n" /* the guard's lowest address */
        "mov  sp, r0          \n"
        "str  r0, [sp]        \n"
        "b    .               \n"
        ".ltorg               \n"
        : : "i"(offsetof(task_t, guard)));
}

void test_after_fault(void)
{
    for (int i = 0; i < 64; i++) {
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
    for (int i = 0; i < 64; i++) {
        memory.below[i] = UNTOUCHED;
    }
    task_create(&edge_task, "edge", run, 0, 1, memory.stack, STACK_WORDS);
    kernel_start();
}
