/* Runs on the PC, not in QEMU. Does a long series of random operations on the
   scheduler and on a much simpler model of it, and compares the two. */

#include "sched.h"

#include <stdio.h>
#include <stdlib.h>

#define TASKS 12 /* task 0 plays the idle task */
#define STEPS 500000

typedef struct {
    uint64_t order; /* lower goes first among equals */
    uint64_t wake;  /* 0 while ready */
} model_t;

static task_t tasks[TASKS];
static model_t model[TASKS];
static uint64_t next_order;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            exit(1);                                                      \
        }                                                                 \
    } while (0)

static task_t *model_next(void)
{
    int best = 0;
    for (int i = 1; i < TASKS; i++) {
        if (model[i].wake != 0) {
            continue;
        }
        if (tasks[i].priority > tasks[best].priority
            || (tasks[i].priority == tasks[best].priority
                && model[i].order < model[best].order)) {
            best = i;
        }
    }
    return &tasks[best];
}

/* Tasks waking on the same tick become ready in the order they fell asleep. */
static void model_wake_due(uint64_t now)
{
    for (;;) {
        int first = -1;
        for (int i = 0; i < TASKS; i++) {
            if (model[i].wake != 0 && model[i].wake <= now
                && (first < 0 || model[i].order < model[first].order)) {
                first = i;
            }
        }
        if (first < 0) {
            return;
        }
        model[first].wake = 0;
        model[first].order = next_order++;
    }
}

static void test_random(unsigned seed)
{
    srand(seed);
    sched_init();
    for (int i = 0; i < TASKS; i++) {
        tasks[i].priority = i == 0 ? 0 : (uint8_t)(1 + rand() % (TASK_PRIORITIES - 1));
        sched_make_ready(&tasks[i]);
        model[i] = (model_t){.order = next_order++};
    }

    /* 64 bits here, so the model never wraps while the scheduler's does. */
    uint64_t now = 0xFFFFFFFFu - 20000u;
    for (int step = 0; step < STEPS; step++) {
        int current = (int)(sched_next() - tasks);
        int other = rand() % TASKS;

        switch (rand() % 4) {
        case 0:
            if (current != 0) {
                uint64_t delay = 1 + (uint64_t)(rand() % (rand() % 8 ? 20 : 2000));
                sched_delay(&tasks[current], (uint32_t)(now + delay));
                model[current].wake = now + delay;
                model[current].order = next_order++;
            }
            break;
        case 1:
            sched_rotate(&tasks[other]); /* no effect on a sleeping task */
            if (model[other].wake == 0) {
                model[other].order = next_order++;
            }
            break;
        default:
            now++;
            sched_wake_due((uint32_t)now);
            model_wake_due(now);
            break;
        }
        CHECK(sched_next() == model_next());
    }
    CHECK(now > 0xFFFFFFFFu); /* it did wrap */
}

/* The longest delay must not be mistaken for one that is already over. */
static void test_longest_delay(void)
{
    for (uint32_t now = 0xFFFFFFF0u; now != 0x10u; now++) {
        sched_init();
        tasks[0].priority = 0;
        tasks[1].priority = 2;
        tasks[2].priority = 1;
        for (int i = 0; i < 3; i++) {
            sched_make_ready(&tasks[i]);
        }

        sched_delay(&tasks[1], now + TASK_MAX_DELAY + 1);
        sched_delay(&tasks[2], now + 1);
        CHECK(sched_next() == &tasks[0]);
        sched_wake_due(now + 1);
        CHECK(sched_next() == &tasks[2]);
        sched_wake_due(now + TASK_MAX_DELAY);
        CHECK(sched_next() == &tasks[2]);
        sched_wake_due(now + TASK_MAX_DELAY + 1);
        CHECK(sched_next() == &tasks[1]);
    }
}

int main(void)
{
    for (unsigned seed = 1; seed <= 5; seed++) {
        test_random(seed);
    }
    test_longest_delay();
    printf("ok    host_sched\n");
    return 0;
}
