/* Two urgent tasks print more than fits into the pipe to run.py, which does not
   read anything for a while. They must sleep during that time, so that a less
   urgent task gets the CPU, and not a single character may be lost. */

#include "critical.h"
#include "semaphore.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS  128
#define PER_TASK     60000 /* the pipe holds 65,536 */
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART1_TX_BIT (1u << 3)

static task_t letters, digits, background, checker;
static uint32_t letters_stack[STACK_WORDS], digits_stack[STACK_WORDS];
static uint32_t background_stack[STACK_WORDS], checker_stack[STACK_WORDS];
static semaphore_t finished;
static volatile uint32_t progress;

static void print(void *arg)
{
    char first = *(const char *)arg;
    uint32_t before = progress;

    for (int i = 0; i < PER_TASK; i++) {
        uart_putc((char)(first + i % 10));
    }
    CHECK(progress - before > 1000);
    semaphore_give(&finished);
    for (;;) {
        task_delay(1000);
    }
}

static void run_background(void *arg)
{
    (void)arg;
    for (;;) {
        progress++;
    }
}

/* More than the buffer holds, from code that cannot sleep. */
void UART1_TX_Handler(void)
{
    for (int i = 0; i < 1000; i++) {
        uart_putc('+');
    }
}

static void run_checker(void *arg)
{
    (void)arg;
    CHECK(semaphore_take(&finished, WAIT_FOREVER));
    CHECK(semaphore_take(&finished, WAIT_FOREVER));

    uart_puts("\n");
    uint32_t state = critical_enter();
    for (int i = 0; i < 1000; i++) {
        uart_putc('-');
    }
    critical_exit(state);
    NVIC_ISER0 = UART1_TX_BIT;
    NVIC_ISPR0 = UART1_TX_BIT;
    __asm__ volatile("dsb\n isb");
    uart_puts("\n");
    test_pass();
}

int main(void)
{
    static const char first_letter = 'a', first_digit = '0';

    test_start();
    uart_send_by_interrupt();
    semaphore_init(&finished, 0, 2);
    task_create(&letters, "letters", print, (void *)(uintptr_t)&first_letter, 2,
                letters_stack, STACK_WORDS);
    task_create(&digits, "digits", print, (void *)(uintptr_t)&first_digit, 2,
                digits_stack, STACK_WORDS);
    task_create(&background, "background", run_background, 0, 1, background_stack,
                STACK_WORDS);
    task_create(&checker, "checker", run_checker, 0, 3, checker_stack, STACK_WORDS);
    kernel_start();
}
