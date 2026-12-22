/* Two urgent tasks wait for flags in different ways while a less urgent one, and
   an interrupt, set them. Whatever a call wakes has run before it returns. */

#include "events.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS  128
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART1_TX_BIT (1u << 3)

static task_t first, second, setter;
static uint32_t first_stack[STACK_WORDS], second_stack[STACK_WORDS];
static uint32_t setter_stack[STACK_WORDS];
static events_t events;
static volatile uint32_t first_step, second_step;

void UART1_TX_Handler(void)
{
    events_set(&events, 0x20);
}

static void run_first(void *arg)
{
    (void)arg;
    CHECK(events_wait(&events, 0x03, EVENTS_ALL | EVENTS_CLEAR, WAIT_FOREVER) == 0x03);
    first_step = 1;
    CHECK(events_wait(&events, 0x0C, EVENTS_ANY | EVENTS_CLEAR, WAIT_FOREVER) == 0x04);
    first_step = 2;

    uint32_t start = tick_count();
    CHECK(events_wait(&events, 0x30, EVENTS_ANY | EVENTS_CLEAR, 5) == 0);
    CHECK(tick_count() - start == 6); /* 5 full ticks */
    first_step = 3;
    CHECK(events_wait(&events, 0x30, EVENTS_ANY | EVENTS_CLEAR, 1000) == 0x20);
    first_step = 4;
    for (;;) {
        task_delay(1000);
    }
}

static void run_second(void *arg)
{
    (void)arg;
    CHECK(events_wait(&events, 0x04, EVENTS_ANY, WAIT_FOREVER) == 0x04);
    second_step = 1;
    for (;;) {
        task_delay(1000);
    }
}

static void run_setter(void *arg)
{
    (void)arg;

    /* All: one of two flags is not enough. */
    events_set(&events, 0x01);
    CHECK(first_step == 0);
    events_set(&events, 0x02);
    CHECK(first_step == 1);
    CHECK(events_wait(&events, 0x03, EVENTS_ANY, NO_WAIT) == 0);

    /* One flag wakes both tasks, although the first of them clears it. */
    CHECK(second_step == 0);
    events_set(&events, 0x04);
    CHECK(first_step == 2 && second_step == 1);
    CHECK(events_wait(&events, 0x04, EVENTS_ANY, NO_WAIT) == 0);

    /* A timeout, then a flag from an interrupt. */
    task_delay(10);
    CHECK(first_step == 3);
    NVIC_ISER0 = UART1_TX_BIT;
    NVIC_ISPR0 = UART1_TX_BIT;
    __asm__ volatile("dsb\n isb");
    CHECK(first_step == 4);

    /* Flags set earlier need no waiting, and only the wanted ones are cleared. */
    events_set(&events, 0x140);
    CHECK(events_wait(&events, 0x100, EVENTS_ANY, 5) == 0x100);
    CHECK(events_wait(&events, 0x180, EVENTS_ANY | EVENTS_CLEAR, 5) == 0x100);
    CHECK(events_wait(&events, 0x100, EVENTS_ANY, NO_WAIT) == 0);
    CHECK(events_wait(&events, 0xC0, EVENTS_ALL | EVENTS_CLEAR, NO_WAIT) == 0);
    CHECK(events_wait(&events, 0x40, EVENTS_ANY, NO_WAIT) == 0x40);
    events_clear(&events, 0x40);
    CHECK(events_wait(&events, 0xFFFFFFFFu, EVENTS_ANY, NO_WAIT) == 0);
    test_pass();
}

int main(void)
{
    test_start();
    events_init(&events);
    task_create(&first, "first", run_first, 0, 3, first_stack, STACK_WORDS);
    task_create(&second, "second", run_second, 0, 2, second_stack, STACK_WORDS);
    task_create(&setter, "setter", run_setter, 0, 1, setter_stack, STACK_WORDS);
    kernel_start();
}
