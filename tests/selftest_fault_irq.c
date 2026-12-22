/* An interrupt handler crashes. The report must blame the handler, and not the
   task that happened to be running. */

#include "task.h"
#include "test.h"

#define STACK_WORDS  128
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART1_TX_BIT (1u << 3)

static task_t task;
static uint32_t stack[STACK_WORDS];

void UART1_TX_Handler(void)
{
    __asm__ volatile("udf #0");
}

static void run(void *arg)
{
    (void)arg;
    NVIC_ISER0 = UART1_TX_BIT;
    NVIC_ISPR0 = UART1_TX_BIT;
    __asm__ volatile("dsb\n isb");
    test_pass();
}

int main(void)
{
    test_start();
    task_create(&task, "innocent", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
