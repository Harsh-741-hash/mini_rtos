/* Prints what the CPU was doing when it hit a fault, then stops.

   MemManage, BusFault and UsageFault are left disabled, so all of them
   arrive here as a HardFault. CFSR still says which one it was. */

#include "fault.h"
#include "kernel.h"
#include "uart.h"

#include <stdint.h>

#define SCB_CFSR (*(volatile uint32_t *)0xE000ED28u)
#define SCB_HFSR (*(volatile uint32_t *)0xE000ED2Cu)
#define SCB_MMFAR (*(volatile uint32_t *)0xE000ED34u)
#define SCB_BFAR (*(volatile uint32_t *)0xE000ED38u)

#define CFSR_MSTKERR   (1u << 4)  /* the MPU refused to save the registers */
#define CFSR_MMARVALID (1u << 7)
#define CFSR_STKERR    (1u << 12) /* there was no memory to save them in */
#define CFSR_BFARVALID (1u << 15)

/* Pushed by the CPU itself on every exception, in this order. */
typedef struct {
    uint32_t r0, r1, r2, r3, r12, lr, pc, xpsr;
} exception_frame_t;

extern uint32_t _estack[];
#define RAM_START 0x20000000u

static void print_reg(const char *name, uint32_t value)
{
    uart_puts(name);
    uart_put_hex(value);
    uart_puts("\n");
}

/* A bad stack pointer may be the cause of the fault. Reading through it
   would fault again and lock up the CPU, so check it first. */
static int frame_is_readable(uint32_t sp)
{
    return (sp & 3u) == 0 && sp >= RAM_START
        && sp <= (uint32_t)_estack - sizeof(exception_frame_t);
}

__attribute__((used))
static void fault_report(uint32_t sp)
{
    uint32_t cfsr = SCB_CFSR;

    uart_init(); /* the fault may have come before main set it up */
    uart_puts("\n*** FAULT ***\n");

    if (current_task != NULL) {
        uart_puts("task  ");
        uart_puts(current_task->name);
        uart_puts("\n");
    }
    if (((cfsr & CFSR_MMARVALID) && task_is_stack_overflow(SCB_MMFAR))
        || ((cfsr & CFSR_MSTKERR) && task_is_stack_overflow(sp))) {
        uart_puts("stack overflow\n");
    }

    if (!frame_is_readable(sp)) {
        print_reg("bad stack pointer: ", sp);
    } else if (cfsr & (CFSR_MSTKERR | CFSR_STKERR)) {
        uart_puts("the registers could not be saved\n");
    } else {
        const exception_frame_t *frame = (const exception_frame_t *)sp;
        print_reg("pc    ", frame->pc);
        print_reg("lr    ", frame->lr);
        print_reg("xpsr  ", frame->xpsr);
    }

    print_reg("cfsr  ", cfsr);
    print_reg("hfsr  ", SCB_HFSR);
    if (cfsr & CFSR_MMARVALID) {
        print_reg("mmfar ", SCB_MMFAR);
    }
    if (cfsr & CFSR_BFARVALID) {
        print_reg("bfar  ", SCB_BFAR);
    }

    fault_stop();
}

__attribute__((weak)) void fault_stop(void)
{
    for (;;) {
    }
}

void kernel_panic(const char *why, const char *who)
{
    __asm__ volatile("cpsid i"); /* nothing else may run from here on */

    uart_init();
    uart_puts("\n*** PANIC ***\n");
    uart_puts(why);
    uart_puts(who);
    uart_puts("\n");

    fault_stop();
    for (;;) {
    }
}

/* Naked, so the compiler adds no code that would move the stack pointer.
   Bit 2 of LR says which stack was in use when the fault happened. */
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm__ volatile(
        "tst   lr, #4        \n"
        "ite   eq            \n"
        "mrseq r0, msp       \n"
        "mrsne r0, psp       \n"
        "b     fault_report  \n");
}
