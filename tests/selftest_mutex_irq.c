/* An interrupt handler unlocks a mutex. The task it interrupted does hold that
   mutex, so the owner check alone would let it through. */

#include "mutex.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS  128
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART0_TX_BIT (1u << 1)

static task_t task;
static uint32_t stack[STACK_WORDS];
static mutex_t mutex;

void UART0_TX_Handler(void)
{
    mutex_unlock(&mutex);
}

static void run(void *arg)
{
    (void)arg;
    mutex_lock(&mutex);
    NVIC_ISER0 = UART0_TX_BIT;
    NVIC_ISPR0 = UART0_TX_BIT;
    __asm__ volatile("dsb\n isb");
    test_pass();
}

int main(void)
{
    test_start();
    mutex_init(&mutex);
    task_create(&task, "holder", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
