/* An interrupt handler uses a call that may wait. It is not a task, so it cannot
   sleep, and the kernel must stop. This time it would not even have to wait, but
   the mistake must show up at once and not only on the day that it does. */

#include "semaphore.h"
#include "task.h"
#include "test.h"

#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART1_TX_BIT (1u << 3)

static task_t task;
static uint32_t stack[TASK_MIN_STACK_WORDS * 2];
static semaphore_t semaphore;

void UART1_TX_Handler(void)
{
    semaphore_take(&semaphore, 1);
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
    semaphore_init(&semaphore, 1, 1);
    task_create(&task, "victim", run, 0, 1, stack, TASK_MIN_STACK_WORDS * 2);
    kernel_start();
}
