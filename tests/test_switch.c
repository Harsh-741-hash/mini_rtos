/* Two tasks must take strict turns, each with its own argument, stack and
   local variables. The tick is turned off, so only task_yield() switches. */

#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define SYST_CSR    (*(volatile uint32_t *)0xE000E010u)
#define ROUNDS      5000 /* per task, so 10,000 switches in all */

static task_t tasks[2];
/* One word off 8-byte alignment, which task_create has to correct. */
__attribute__((aligned(8))) static uint32_t stacks[2][STACK_WORDS + 2];

static volatile uint32_t turn;
static volatile uint32_t switches;

static void check_cpu_state(uint32_t id)
{
    uint32_t control, ipsr, sp;
    __asm__ volatile("mrs %0, control" : "=r"(control));
    __asm__ volatile("mrs %0, ipsr" : "=r"(ipsr));
    __asm__ volatile("mrs %0, psp" : "=r"(sp));

    CHECK(control == 2); /* privileged, on the process stack */
    CHECK(ipsr == 0);    /* not inside an exception */
    CHECK(sp > (uint32_t)&stacks[id][0]);
    CHECK(sp <= (uint32_t)&stacks[id][STACK_WORDS + 1]);
}

__attribute__((used)) static void worker(void *arg, uint32_t first_sp)
{
    uint32_t id = (uint32_t)arg;
    volatile uint32_t rounds = 0;

    SYST_CSR = 0;
    CHECK(id < 2);
    CHECK(first_sp % 8 == 0);

    while (rounds < ROUNDS) {
        CHECK(turn == id);
        check_cpu_state(id);
        turn = 1 - id;
        rounds++;
        switches++;
        task_yield();
    }

    /* Task 0 finishes first and hands over to task 1 for its last check. */
    if (id == 0) {
        CHECK(switches == 2 * ROUNDS);
        test_pass();
    }
    test_fail("task 1 finished before task 0\n");
}

/* Notes the stack pointer before compiled code has a chance to move it. */
__attribute__((naked)) static void
worker_entry(__attribute__((unused)) void *arg)
{
    __asm__ volatile(
        "mov r1, sp  \n"
        "b   worker  \n");
}

int main(void)
{
    test_start();
    for (uint32_t id = 0; id < 2; id++) {
        task_create(&tasks[id], "worker", worker_entry, (void *)id, 1, &stacks[id][1],
                    STACK_WORDS);
    }

    /* kernel_start must cope with interrupts being off. */
    __asm__ volatile("cpsid i");
    kernel_start();
}
