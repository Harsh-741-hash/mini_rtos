/* Faults on purpose. The report must name the address of bad_instruction.

   An undefined instruction is used because the CPU always stops exactly on
   it. A bad memory write can be reported a few instructions late. */

#include "test.h"

__attribute__((naked, noinline)) void bad_instruction(void)
{
    __asm__ volatile("udf 0");
}

int main(void)
{
    test_start();
    bad_instruction();
    test_pass();
}
