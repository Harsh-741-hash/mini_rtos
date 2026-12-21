/* Faults on purpose with a stack pointer outside RAM. The report must still
   come out, without trying to read registers from that stack. */

#include "test.h"

int main(void)
{
    test_start();
    __asm__ volatile(
        "movs r0, #2           \n" /* use PSP, as tasks will */
        "ldr  r1, =0x60000000  \n" /* nothing is mapped here */
        "msr  psp, r1          \n"
        "msr  control, r0      \n"
        "isb                   \n"
        "udf  0                \n"
        ".ltorg                \n"
        : : : "r0", "r1");
    test_pass();
}
