/* Tasks and context switching.

   Tasks run on the process stack (PSP), one stack each. Interrupt handlers
   and the kernel's exception code share the main stack (MSP). */

#include "task.h"

#include "board.h"
#include "fault.h"

#define SCB_ICSR        (*(volatile uint32_t *)0xE000ED04u)
#define SCB_SHPR3       (*(volatile uint32_t *)0xE000ED20u)

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018u)

#define ICSR_PENDSVSET  (1u << 28)
/* A chip may have fewer than 8 priority bits; it then ignores the low ones. */
#define LOWEST_PRIORITY      0xFFu
#define SHPR3_PENDSV_LOWEST  (LOWEST_PRIORITY << 16)
#define SHPR3_SYSTICK_LOWEST (LOWEST_PRIORITY << 24)

#define SYST_CSR_ENABLE    (1u << 0)
#define SYST_CSR_TICKINT   (1u << 1)
#define SYST_CSR_CPU_CLOCK (1u << 2)

#define XPSR_THUMB      (1u << 24)

/* Not static, because the assembly below refers to it by name. */
task_t *volatile current_task;

/* Tasks form a ring in the order they were created. */
static task_t *last_task;
static int started;

static volatile uint32_t ticks;

/* Tasks start with this as their return address. */
static void task_returned(void)
{
    kernel_panic("task returned: ", current_task->name);
}

void task_create(task_t *task, const char *name, void (*entry)(void *),
                 void *arg, uint32_t *stack, size_t stack_words)
{
    if (started) {
        kernel_panic("task created after kernel_start: ", name);
    }
    if (stack_words < TASK_MIN_STACK_WORDS) {
        kernel_panic("stack too small: ", name);
    }

    /* Stacks grow down, and the CPU expects 8-byte alignment. */
    uint32_t *sp = (uint32_t *)((uintptr_t)(stack + stack_words) & ~(uintptr_t)7);

    /* Build the stack of a task that was switched out just before its first
       instruction, so starting a task is the same as resuming one.
       These eight are what the CPU restores by itself. */
    *--sp = XPSR_THUMB;                     /* xPSR */
    *--sp = (uint32_t)entry & ~1u;          /* PC */
    *--sp = (uint32_t)task_returned;        /* LR */
    *--sp = 0;                              /* R12 */
    *--sp = 0;                              /* R3 */
    *--sp = 0;                              /* R2 */
    *--sp = 0;                              /* R1 */
    *--sp = (uint32_t)arg;                  /* R0, the first argument */

    /* And these are what PendSV_Handler restores: R11 down to R4. */
    for (int i = 0; i < 8; i++) {
        *--sp = 0;
    }

    task->sp = sp;
    task->name = name;

    if (last_task == NULL) {
        task->next = task;
        current_task = task;
    } else {
        task->next = last_task->next;
        last_task->next = task;
    }
    last_task = task;
}

/* Main is finished with its stack, so start it again from the top. This has
   to be assembly: C code may be keeping things on the stack being reset. */
__attribute__((naked, noreturn)) static void start_first_task(void)
{
    __asm__ volatile(
        "ldr  r0, =_estack     \n"
        "msr  msp, r0          \n"
        "cpsie i               \n" /* SVC faults if interrupts are off */
        "svc  0                \n"
        ".ltorg                \n");
}

void kernel_start(void)
{
    if (current_task == NULL) {
        kernel_panic("no tasks", "");
    }
    started = 1;

    /* A switch must wait until every other interrupt handler is done, and the
       tick must not hold up handlers that matter more. */
    SCB_SHPR3 |= SHPR3_PENDSV_LOWEST | SHPR3_SYSTICK_LOWEST;

    /* Hold back PendSV until the first task is in place: an interrupt that is
       already waiting may ask for a switch. SVC_Handler undoes this. */
    __asm__ volatile("msr basepri, %0" : : "r"(LOWEST_PRIORITY));

    start_first_task();
}

/* Called from SVC_Handler, which the tick cannot interrupt. Any earlier, and a
   tick could ask for a switch before there is a task to switch from. */
__attribute__((used)) static void start_tick(void)
{
    SYST_RVR = CPU_CLOCK_HZ / TICK_HZ - 1; /* it counts down to 0 inclusive */
    SYST_CVR = 0;
    SYST_CSR = SYST_CSR_CPU_CLOCK | SYST_CSR_TICKINT | SYST_CSR_ENABLE;
}

/* Only an exception return can load a whole task state at once, so the first
   task is started from inside one. */
__attribute__((naked)) void SVC_Handler(void)
{
    __asm__ volatile(
        "bl    start_tick         \n" /* LR is lost, but is set again below */
        "ldr   r1, =current_task  \n"
        "ldr   r1, [r1]           \n"
        "ldr   r0, [r1]           \n" /* r0 = current_task->sp */
        "ldmia r0!, {r4-r11}      \n"
        "msr   psp, r0            \n"
        "mov   r0, #0             \n"
        "msr   basepri, r0        \n" /* task switches are safe from here on */
        "ldr   lr, =0xFFFFFFFD    \n" /* return to a task, using PSP */
        "bx    lr                 \n"
        ".ltorg                   \n");
}

/* The switch itself happens in PendSV, once this handler has finished. */
void SysTick_Handler(void)
{
    ticks++;
    SCB_ICSR = ICSR_PENDSVSET;
}

uint32_t tick_count(void)
{
    return ticks;
}

void task_yield(void)
{
    SCB_ICSR = ICSR_PENDSVSET;

    /* Make sure the switch happens here and not a few instructions later. */
    __asm__ volatile("dsb\n isb" : : : "memory");
}

__attribute__((used)) static void pick_next_task(void)
{
    current_task = current_task->next;
}

/* The CPU has already saved R0-R3, R12, LR, PC and xPSR on the task's stack.
   Save the rest, change tasks, and do the same in reverse. */
__attribute__((naked)) void PendSV_Handler(void)
{
    __asm__ volatile(
        "mrs   r0, psp            \n"
        "stmdb r0!, {r4-r11}      \n"
        "ldr   r1, =current_task  \n"
        "ldr   r1, [r1]           \n"
        "str   r0, [r1]           \n" /* current_task->sp = r0 */

        "push  {r3, lr}           \n" /* r3 only keeps MSP 8-byte aligned */
        "bl    pick_next_task     \n"
        "pop   {r3, lr}           \n"

        "ldr   r1, =current_task  \n"
        "ldr   r1, [r1]           \n"
        "ldr   r0, [r1]           \n"
        "ldmia r0!, {r4-r11}      \n"
        "msr   psp, r0            \n"
        "bx    lr                 \n"
        ".ltorg                   \n");
}
