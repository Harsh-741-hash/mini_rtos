/* Runs on the PC, not in QEMU. Does a long series of random operations on the
   scheduler and on a much simpler model of it, and compares the two. */

#include "sched.h"

#include <stdio.h>
#include <stdlib.h>

#define TASKS 12 /* task 0 plays the idle task */
#define LISTS 3
#define STEPS 500000

typedef struct {
    uint64_t order; /* lower goes first among equals */
    bool asleep;
    uint64_t wake;  /* 0 if it has no timeout */
    int list;       /* which one it waits in, or -1 */
    bool timed_out;
} model_t;

static list_node_t lists[LISTS];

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
        if (model[i].asleep) {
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

static void model_make_ready(int i, bool timed_out)
{
    model[i].asleep = false;
    model[i].wake = 0;
    model[i].list = -1;
    model[i].timed_out = timed_out;
    model[i].order = next_order++;
}

/* Returns the index of the task that wakes, or -1. */
static int model_wake_one(int list)
{
    int best = -1;
    for (int i = 0; i < TASKS; i++) {
        if (model[i].list == list
            && (best < 0 || tasks[i].priority > tasks[best].priority
                || (tasks[i].priority == tasks[best].priority
                    && model[i].order < model[best].order))) {
            best = i;
        }
    }
    if (best >= 0) {
        model_make_ready(best, false);
    }
    return best;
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
        model_make_ready(first, model[first].list >= 0);
    }
}

static void test_random(unsigned seed)
{
    srand(seed);
    sched_init();
    for (int i = 0; i < LISTS; i++) {
        list_init(&lists[i]);
    }
    int timeouts = 0, wakes = 0;
    for (int i = 0; i < TASKS; i++) {
        tasks[i].priority = i == 0 ? 0 : (uint8_t)(1 + rand() % (TASK_PRIORITIES - 1));
        sched_make_ready(&tasks[i]);
        model[i] = (model_t){.order = next_order++, .list = -1};
    }

    /* 64 bits here, so the model never wraps while the scheduler's does. */
    uint64_t now = 0xFFFFFFFFu - 20000u;
    for (int step = 0; step < STEPS; step++) {
        int current = (int)(sched_next() - tasks);
        int other = rand() % TASKS;
        int list = rand() % LISTS;

        switch (rand() % 7) {
        case 0:
            if (current != 0) {
                uint64_t delay = 1 + (uint64_t)(rand() % (rand() % 8 ? 20 : 2000));
                sched_delay(&tasks[current], (uint32_t)(now + delay));
                model[current].asleep = true;
                model[current].wake = now + delay;
                model[current].order = next_order++;
            }
            break;
        case 2:
            if (current != 0) {
                bool has_timeout = rand() % 3 != 0;
                uint64_t wake = now + 1 + (uint64_t)(rand() % 20);
                sched_wait(&tasks[current], &lists[list], has_timeout, (uint32_t)wake);
                model[current].asleep = true;
                model[current].wake = has_timeout ? wake : 0;
                model[current].list = list;
                model[current].order = next_order++;
            }
            break;
        case 3: {
            task_t *woken = sched_wake_one(&lists[list]);
            int expected = model_wake_one(list);
            CHECK(woken == (expected < 0 ? NULL : &tasks[expected]));
            if (woken != NULL) {
                CHECK(!woken->timed_out);
                wakes++;
            }
            break;
        }
        case 1:
            sched_rotate(&tasks[other]); /* no effect on a sleeping task */
            if (!model[other].asleep) {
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
        for (int i = 0; i < TASKS; i++) {
            CHECK(tasks[i].is_ready == !model[i].asleep);
            if (model[i].timed_out) {
                CHECK(tasks[i].timed_out);
                model[i].timed_out = false;
                timeouts++;
            }
        }
    }
    CHECK(timeouts > 1000 && wakes > 1000); /* both did happen */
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
