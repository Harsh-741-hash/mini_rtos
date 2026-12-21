/* Every register must survive a context switch. Three tasks fill R0-R12 with
   different values, switch, and compare. */

#include "task.h"
#include "test.h"

#define TASKS       3
#define STACK_WORDS 128
#define ROUNDS      1000

static task_t tasks[TASKS];
static uint32_t stacks[TASKS][STACK_WORDS];
static volatile uint32_t finished;

/* Returns 1 if every register came back unchanged. Written in assembly so
   that the compiler cannot save or reuse any of them behind our back.
   Each register holds base + its own number; R0 is base itself. */
__attribute__((naked, noinline)) static int
registers_survive(__attribute__((unused)) uint32_t base)
{
    __asm__ volatile(
        "push  {r4-r11, lr}       \n"
        "sub   sp, #4             \n"
        "ldr   r1, =0xE000ED04    \n" /* ICSR */
        "mov   r2, #0x10000000    \n" /* request PendSV */
        "add   r3, r0, #3         \n"
        "add   r4, r0, #4         \n"
        "add   r5, r0, #5         \n"
        "add   r6, r0, #6         \n"
        "add   r7, r0, #7         \n"
        "add   r8, r0, #8         \n"
        "add   r9, r0, #9         \n"
        "add   r10, r0, #10       \n"
        "add   r11, r0, #11       \n"
        "add   r12, r0, #12       \n"

        "str   r2, [r1]           \n"
        "dsb                      \n"
        "isb                      \n" /* the other tasks run here */

        /* Subtract each register's own number: all should equal R0 again.
           R1 collects any bits that differ. */
        "sub   r3, #3             \n"
        "eor   r1, r3, r0         \n"
        "sub   r4, #4             \n"
        "eor   r4, r0             \n"
        "orr   r1, r4             \n"
        "sub   r5, #5             \n"
        "eor   r5, r0             \n"
        "orr   r1, r5             \n"
        "sub   r6, #6             \n"
        "eor   r6, r0             \n"
        "orr   r1, r6             \n"
        "sub   r7, #7             \n"
        "eor   r7, r0             \n"
        "orr   r1, r7             \n"
        "sub   r8, #8             \n"
        "eor   r8, r0             \n"
        "orr   r1, r8             \n"
        "sub   r9, #9             \n"
        "eor   r9, r0             \n"
        "orr   r1, r9             \n"
        "sub   r10, #10           \n"
        "eor   r10, r0            \n"
        "orr   r1, r10            \n"
        "sub   r11, #11           \n"
        "eor   r11, r0            \n"
        "orr   r1, r11            \n"
        "sub   r12, #12           \n"
        "eor   r12, r0            \n"
        "orr   r1, r12            \n"

        "cmp   r1, #0             \n"
        "ite   eq                 \n"
        "moveq r0, #1             \n"
        "movne r0, #0             \n"
        "add   sp, #4             \n"
        "pop   {r4-r11, pc}       \n"
        ".ltorg                   \n");
}

static void worker(void *arg)
{
    uint32_t id = (uint32_t)arg;

    for (uint32_t round = 0; round < ROUNDS; round++) {
        /* A different value for every task and every round. */
        CHECK(registers_survive(((id + 1) << 24) + (round << 8)));
    }

    finished++;
    while (finished < TASKS) {
        task_yield();
    }
    test_pass();
}

int main(void)
{
    test_start();
    for (uint32_t id = 0; id < TASKS; id++) {
        task_create(&tasks[id], "worker", worker, (void *)id, 1, stacks[id],
                    STACK_WORDS);
    }
    kernel_start();
}
