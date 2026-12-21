/* Interrupts ask for a task switch before any task is running: first in main,
   then at the very moment the kernel starts. Neither may break anything. */

#include "task.h"
#include "test.h"

#define STACK_WORDS  128
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART0_RX_BIT (1u << 0)

static task_t tasks[2];
static uint32_t stacks[2][STACK_WORDS];
static volatile uint32_t handler_runs;
static volatile uint32_t task_ran[2];

void UART0_RX_Handler(void)
{
    handler_runs++;
    task_yield();
}

static void worker(void *arg)
{
    uint32_t me = (uint32_t)arg;

    CHECK(handler_runs == 2);
    task_ran[me] = 1;
    while (!task_ran[1 - me]) {
        task_yield();
    }
    test_pass();
}

int main(void)
{
    test_start();

    NVIC_ISER0 = UART0_RX_BIT;
    NVIC_ISPR0 = UART0_RX_BIT;
    __asm__ volatile("dsb\n isb");
    CHECK(handler_runs == 1);

    for (uint32_t id = 0; id < 2; id++) {
        task_create(&tasks[id], "worker", worker, (void *)id, 1, stacks[id],
                    STACK_WORDS);
    }

    __asm__ volatile("cpsid i");
    NVIC_ISPR0 = UART0_RX_BIT;
    kernel_start();
}
