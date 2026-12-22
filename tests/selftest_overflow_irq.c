/* The task itself just fits, but the registers that the CPU saves for an
   interrupt do not. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

__attribute__((aligned(32))) static uint32_t stack[STACK_WORDS];
static task_t task;

/* Moves the stack pointer to 8 bytes above the guard, which is the second 32
   bytes of the stack, and waits there for a tick. */
__attribute__((naked)) static void run(__attribute__((unused)) void *arg)
{
    __asm__ volatile(
        "ldr  r0, =stack + 72  \n"
        "mov  sp, r0           \n"
        "b    .                \n"
        ".ltorg                \n");
}

int main(void)
{
    test_start();
    task_create(&task, "full", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
