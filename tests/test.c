#include "test.h"

#include "fault.h"
#include "uart.h"

#include <stdint.h>

/* Must match run.py. QEMU itself exits with 1 when it cannot start, so 1 is
   not used here. */
#define EXIT_PASS  0u
#define EXIT_FAIL  10u
#define EXIT_FAULT 11u

#define SYS_EXIT_EXTENDED        0x20
#define STOPPED_APPLICATION_EXIT 0x20026u

/* Semihosting: BKPT 0xAB asks QEMU to do something for us. On a real board
   with no debugger attached this would fault, so only the tests use it. */
__attribute__((noreturn)) static void qemu_exit(uint32_t code)
{
    uart_flush();
    uint32_t args[2] = {STOPPED_APPLICATION_EXIT, code};
    register int r0 __asm__("r0") = SYS_EXIT_EXTENDED;
    register void *r1 __asm__("r1") = args;

    __asm__ volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
    for (;;) {
    }
}

void test_start(void)
{
    uart_init();
}

/* Interrupts go off first, so no other task can add to the last line. */
void test_pass(void)
{
    __asm__ volatile("cpsid i");
    uart_puts("PASS\n");
    qemu_exit(EXIT_PASS);
}

void test_fail(const char *what)
{
    __asm__ volatile("cpsid i");
    uart_puts("FAIL ");
    uart_puts(what);
    qemu_exit(EXIT_FAIL);
}

__attribute__((weak)) void test_after_fault(void)
{
}

void fault_stop(void)
{
    test_after_fault();
    qemu_exit(EXIT_FAULT);
}
