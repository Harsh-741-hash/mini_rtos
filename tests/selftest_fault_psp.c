/* The same fault as selftest_fault, but on the process stack, which is where
   tasks will run. The report must read its registers from that stack. */

#include "test.h"

#include <stdint.h>

#define STACK_WORDS 64

__attribute__((aligned(8))) static uint32_t process_stack[STACK_WORDS];

__attribute__((naked, noinline)) void bad_instruction(void)
{
    __asm__ volatile("udf 0");
}

int main(void)
{
    test_start();
    __asm__ volatile(
        "msr  psp, %0          \n"
        "msr  control, %1      \n" /* 2 = use the process stack */
        "isb                   \n"
        "b    bad_instruction  \n"
        : : "r"(&process_stack[STACK_WORDS]), "r"(2));
    test_pass();
}
