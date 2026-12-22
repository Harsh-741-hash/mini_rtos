/* As on a chip without memory protection: the task overflows its stack and
   comes back. The next task switch must find the damage it left. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define MPU_CTRL    (*(volatile uint32_t *)0xE000ED94u)

static struct {
    uint32_t below[256];
    uint32_t stack[STACK_WORDS];
} memory;
static task_t careless, other;
static uint32_t other_stack[STACK_WORDS];

__attribute__((noinline)) static void use_too_much(void)
{
    volatile uint32_t local[STACK_WORDS];
    for (int i = 0; i < STACK_WORDS; i++) {
        local[i] = 0;
    }
    (void)local[0];
}

static void run_careless(void *arg)
{
    (void)arg;
    MPU_CTRL = 0;
    __asm__ volatile("dsb\n isb");

    use_too_much();
    task_yield();
    test_pass();
}

static void run_other(void *arg)
{
    (void)arg;
    for (;;) {
        task_yield();
    }
}

int main(void)
{
    test_start();
    task_create(&careless, "careless", run_careless, 0, 1, memory.stack, STACK_WORDS);
    task_create(&other, "other", run_other, 0, 1, other_stack, STACK_WORDS);
    kernel_start();
}
