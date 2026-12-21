/* Tasks and context switching.

   Tasks run on the process stack (PSP), one stack each. Interrupt handlers
   and the kernel's exception code share the main stack (MSP). */

#include "task.h"

#include "board.h"
#include "critical.h"
#include "fault.h"
#include "kernel.h"
#include "sched.h"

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

static bool started;
static bool sched_initialised;

/* Not static, so that a test can start it just below the wrap. */
volatile uint32_t kernel_ticks;

_Static_assert(CPU_CLOCK_HZ / TICK_HZ - 1 <= 0xFFFFFFu, "SysTick has 24 bits");

/* Tasks start with this as their return address. */
static void task_returned(void)
{
    kernel_panic("task returned: ", current_task->name);
}

static void add_task(task_t *task, const char *name, void (*entry)(void *),
                     void *arg, unsigned priority, uint32_t *stack,
                     size_t stack_words)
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
    task->priority = (uint8_t)priority;

    if (!sched_initialised) {
        sched_init();
        sched_initialised = true;
    }
    sched_make_ready(task);
}

void task_create(task_t *task, const char *name, void (*entry)(void *),
                 void *arg, unsigned priority, uint32_t *stack,
                 size_t stack_words)
{
    if (priority < 1 || priority >= TASK_PRIORITIES) {
        kernel_panic("priority out of range: ", name);
    }
    add_task(task, name, entry, arg, priority, stack, stack_words);
}

/* Runs when nothing else can. WFI stops the CPU until the next interrupt. */
static void idle(void *arg)
{
    (void)arg;
    for (;;) {
        __asm__ volatile("wfi");
    }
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
    static task_t idle_task;
    static uint32_t idle_stack[TASK_MIN_STACK_WORDS];

    add_task(&idle_task, "idle", idle, NULL, 0, idle_stack, TASK_MIN_STACK_WORDS);
    started = true;

    /* As soon as current_task is set, an interrupt can ask for a switch. Hold
       back PendSV until that task is really running; SVC_Handler undoes this. */
    __asm__ volatile("msr basepri, %0\n isb" : : "r"(LOWEST_PRIORITY));
    current_task = sched_next();

    /* A switch must wait until every other interrupt handler is done, and the
       tick must not hold up handlers that matter more. */
    SCB_SHPR3 |= SHPR3_PENDSV_LOWEST | SHPR3_SYSTICK_LOWEST;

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

/* Asks PendSV to switch if a different task should be running now. PendSV
   itself waits until interrupts are on and no other handler is active. */
static void request_switch(void)
{
    if (sched_next() != current_task) {
        SCB_ICSR = ICSR_PENDSVSET;
        __asm__ volatile("dsb");
    }
}

void SysTick_Handler(void)
{
    uint32_t state = critical_enter();
    kernel_ticks++;
    sched_wake_due(kernel_ticks);
    sched_rotate(current_task); /* its turn is over */
    request_switch();
    critical_exit(state);
}

uint32_t tick_count(void)
{
    return kernel_ticks;
}

void task_yield(void)
{
    uint32_t state = critical_enter();
    if (current_task != NULL) { /* an interrupt may come before the start */
        sched_rotate(current_task);
        request_switch();
    }
    critical_exit(state);
}

/* Stops the kernel if the caller cannot be put to sleep. The state is from the
   critical_enter() that the caller has just done. */
static void check_can_sleep(uint32_t state)
{
    uint32_t exception;
    __asm__ volatile("mrs %0, ipsr" : "=r"(exception));

    if (current_task == NULL) {
        kernel_panic("cannot sleep before kernel_start", "");
    }
    if (state != 0 || exception != 0) {
        kernel_panic("cannot sleep in a critical section or interrupt: ",
                     current_task->name);
    }
}

bool task_wait(list_node_t *waiters, uint32_t timeout, uint32_t state)
{
    check_can_sleep(state);
    if (timeout > TASK_MAX_DELAY && timeout != WAIT_FOREVER) {
        kernel_panic("timeout too long: ", current_task->name);
    }

    task_t *self = current_task;
    sched_wait(self, waiters, timeout != WAIT_FOREVER, kernel_ticks + timeout + 1);
    request_switch();
    critical_exit(state); /* sleeps here */
    return !self->timed_out;
}

task_t *task_wake_one(list_node_t *waiters)
{
    task_t *task = sched_wake_one(waiters);
    if (task != NULL) {
        request_switch();
    }
    return task;
}

void task_delay(uint32_t ticks)
{
    if (ticks == 0) {
        task_yield();
        return;
    }

    uint32_t state = critical_enter();
    check_can_sleep(state);
    if (ticks > TASK_MAX_DELAY) {
        kernel_panic("delay too long: ", current_task->name);
    }
    /* This tick is already partly over, so it does not count as a full one. */
    sched_delay(current_task, kernel_ticks + ticks + 1);
    request_switch();
    critical_exit(state);
}

bool task_delay_until(uint32_t *last_wake, uint32_t period)
{
    uint32_t state = critical_enter();
    check_can_sleep(state);
    if (period > TASK_MAX_DELAY) {
        kernel_panic("delay too long: ", current_task->name);
    }

    *last_wake += period;
    bool in_time = (int32_t)(*last_wake - kernel_ticks) > 0;
    if (in_time) {
        sched_delay(current_task, *last_wake);
        request_switch();
    }
    critical_exit(state);
    return in_time;
}

__attribute__((used)) static void pick_next_task(void)
{
    uint32_t state = critical_enter();
    current_task = sched_next();
    critical_exit(state);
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
