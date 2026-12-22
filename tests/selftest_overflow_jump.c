/* A large local array moves the stack pointer right past the guard without
   touching it. The memory protection cannot see that, but the next task switch
   must notice where the stack pointer is. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128

static struct {
    uint32_t below[512];
    uint32_t stack[STACK_WORDS];
} memory;
static task_t jumper, other;
static uint32_t other_stack[STACK_WORDS];

__attribute__((noinline)) static void jump_over_guard(void)
{
    volatile uint32_t local[2 * STACK_WORDS];
    local[0] = 1;
    task_yield();
    (void)local[0];
}

static void run_jumper(void *arg)
{
    (void)arg;
    jump_over_guard();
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
    task_create(&jumper, "jumper", run_jumper, 0, 1, memory.stack, STACK_WORDS);
    task_create(&other, "other", run_other, 0, 1, other_stack, STACK_WORDS);
    kernel_start();
}
