/* Prints what the CPU was doing when it hit a fault, then stops.

   MemManage, BusFault and UsageFault are left disabled, so all of them
   arrive here as a HardFault. CFSR still says which one it was. */

#include "fault.h"
#include "kernel.h"
#include "mutex.h"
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

/* The low bits of xPSR say which exception was active, or 0 for a task. The
   board's interrupts are numbered from 0 but come after the CPU's exceptions. */
#define XPSR_EXCEPTION  0x1FFu
#define FIRST_INTERRUPT 16u

static void print_reg(const char *name, uint32_t value)
{
    uart_puts(name);
    uart_put_hex(value);
    uart_puts("\n");
}

/* A bad stack pointer may be the cause of the fault. Reading through it
   would fault again and lock up the CPU, so check it first. */
static bool frame_is_readable(uint32_t sp)
{
    return (sp & 3u) == 0 && sp >= RAM_START
        && sp <= (uint32_t)_estack - sizeof(exception_frame_t);
}

/* An interrupt handler is not the fault of the task that it interrupted. */
static void print_culprit(uint32_t exception)
{
    if (exception >= FIRST_INTERRUPT) {
        uart_puts("in    interrupt ");
        uart_put_dec(exception - FIRST_INTERRUPT);
        uart_puts("\n");
    } else if (exception != 0) {
        uart_puts("in    exception ");
        uart_put_dec(exception);
        uart_puts("\n");
    }
    if (current_task != NULL) {
        uart_puts(exception != 0 ? "over  " : "task  ");
        uart_puts(current_task->name);
        uart_puts("\n");
    }
}

__attribute__((used))
static void fault_report(uint32_t sp)
{
    uint32_t cfsr = SCB_CFSR;
    const exception_frame_t *frame = (const exception_frame_t *)sp;
    bool readable = frame_is_readable(sp);
    bool saved = readable && (cfsr & (CFSR_MSTKERR | CFSR_STKERR)) == 0;
    bool overflow = ((cfsr & CFSR_MMARVALID) && task_is_stack_overflow(SCB_MMFAR))
        || ((cfsr & CFSR_MSTKERR) && task_is_stack_overflow(sp));

    uart_init(); /* the fault may have come before main set it up */
    uart_puts("\n*** FAULT ***\n");

    /* If a task's stack is full, the task is to blame, even if it was a task
       switch that ran into the end. */
    print_culprit(saved && !overflow ? frame->xpsr & XPSR_EXCEPTION : 0);
    if (overflow) {
        uart_puts("stack overflow\n");
    }

    if (!readable) {
        print_reg("bad stack pointer: ", sp);
    } else if (!saved) {
        uart_puts("the registers could not be saved\n");
    } else {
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

static void start_panic(void)
{
    __asm__ volatile("cpsid i"); /* nothing else may run from here on */

    uart_init();
    uart_puts("\n*** PANIC ***\n");
}

__attribute__((noreturn)) static void stop(void)
{
    fault_stop();
    for (;;) {
    }
}

void kernel_panic(const char *why, const char *who)
{
    start_panic();
    uart_puts(why);
    uart_puts(who);
    uart_puts("\n");
    stop();
}

void kernel_panic_deadlock(const task_t *task, const mutex_t *wanted)
{
    const task_t *first = task;

    start_panic();
    uart_puts("deadlock\n");
    do {
        const task_t *owner = wanted->owner;
        uart_puts(task->name);
        uart_puts(" waits for a mutex held by ");
        uart_puts(owner->name);
        uart_puts("\n");
        task = owner;
        wanted = owner->blocked_on;
    } while (task != first);
    stop();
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
