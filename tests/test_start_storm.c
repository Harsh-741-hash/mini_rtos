/* Interrupts kernel_start() again and again and asks for a task switch each time.
   Wherever an interrupt lands, the kernel must not switch before the first task
   is really running. run.py repeats this with different spacings, so that every
   part of the startup gets hit. */

#include "task.h"
#include "test.h"

#define STACK_WORDS      128
#define NVIC_ISER0       (*(volatile uint32_t *)0xE000E100u)
#define TIMER0_BIT       (1u << 8)

#define TIMER0_CTRL      (*(volatile uint32_t *)0x40000000u)
#define TIMER0_VALUE     (*(volatile uint32_t *)0x40000004u)
#define TIMER0_RELOAD    (*(volatile uint32_t *)0x40000008u)
#define TIMER0_INTCLEAR  (*(volatile uint32_t *)0x4000000Cu)
#define CTRL_ENABLE      (1u << 0)
#define CTRL_IRQ         (1u << 3)

static task_t tasks[2];
static uint32_t stacks[2][STACK_WORDS];
static volatile uint32_t interrupts;
static volatile uint32_t ran[2];

void TIMER0_Handler(void)
{
    TIMER0_INTCLEAR = 1;
    interrupts++;
    task_yield();

    uint32_t psp;
    __asm__ volatile("mrs %0, psp" : "=r"(psp));
    if (psp != 0) {
        TIMER0_CTRL = 0; /* a task is running now, so leave it alone */
    } else {
        /* Not always the same, so that it cannot keep step with a loop. */
        TIMER0_VALUE = TEST_PARAMETER + interrupts % 3;
    }
}

static void worker(void *arg)
{
    uint32_t me = (uint32_t)arg;

    CHECK(interrupts > 0);
    ran[me] = 1;
    while (!ran[1 - me]) {
        task_yield();
    }
    test_pass();
}

int main(void)
{
    test_start();
    for (uint32_t id = 0; id < 2; id++) {
        task_create(&tasks[id], "worker", worker, (void *)id, 1, stacks[id],
                    STACK_WORDS);
    }

    __asm__ volatile("msr psp, %0" : : "r"(0));
    NVIC_ISER0 = TIMER0_BIT;
    TIMER0_RELOAD = 1000;
    TIMER0_VALUE = 20;
    TIMER0_CTRL = CTRL_IRQ | CTRL_ENABLE;
    kernel_start();
}
