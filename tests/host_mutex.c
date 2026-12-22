/* Runs on the PC. Tasks lock, unlock and sleep at random, in any order, so
   chains, several mutexes at once and deadlocks all come up. After every step
   each task's priority is compared with what the rules say it should be. */

#include "kernel.h"
#include "mutex.h"
#include "sched.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#define TASKS    7 /* task 0 plays the idle task */
#define MUTEXES  5
#define EPISODES 20000
#define STEPS    150

task_t *volatile current_task;
static task_t tasks[TASKS];
static mutex_t mutexes[MUTEXES];

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            exit(1);                                                      \
        }                                                                 \
    } while (0)

/* Stand-ins for the parts of the kernel that need the real CPU. */
void task_request_switch(void) {}
bool task_in_interrupt(void) { return false; }
void task_check_can_sleep(uint32_t state) { (void)state; }
void kernel_panic(const char *why, const char *who)
{
    printf("FAIL panic: %s%s\n", why, who);
    exit(1);
}

static jmp_buf after_deadlock;
void kernel_panic_deadlock(const task_t *task, const mutex_t *wanted)
{
    (void)task;
    (void)wanted;
    longjmp(after_deadlock, 1);
}

static bool lock_reports_deadlock(mutex_t *mutex)
{
    if (setjmp(after_deadlock) != 0) {
        return true;
    }
    mutex_lock(mutex);
    return false;
}

/* Worked out from the other end: mark every task that directly or indirectly
   waits for this one, until nothing changes. Then see if the owner is marked. */
static bool would_deadlock(const task_t *task, const mutex_t *wanted)
{
    bool waits[TASKS] = {false};
    waits[task - tasks] = true;
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 0; i < TASKS; i++) {
            if (!waits[i] && tasks[i].blocked_on != NULL
                && waits[tasks[i].blocked_on->owner - tasks]) {
                waits[i] = true;
                changed = true;
            }
        }
    }
    return wanted->owner != NULL && waits[wanted->owner - tasks];
}

/* The rule itself, worked out the slow way: start from the tasks' own
   priorities and keep passing them on to owners until nothing changes. */
static void check_priorities(void)
{
    unsigned expected[TASKS];
    for (int i = 0; i < TASKS; i++) {
        expected[i] = tasks[i].base_priority;
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 0; i < TASKS; i++) {
            if (tasks[i].blocked_on != NULL) {
                int owner = (int)(tasks[i].blocked_on->owner - tasks);
                if (expected[owner] < expected[i]) {
                    expected[owner] = expected[i];
                    changed = true;
                }
            }
        }
    }

    unsigned highest_ready = 0;
    for (int i = 0; i < TASKS; i++) {
        CHECK(tasks[i].priority == expected[i]);
        if (tasks[i].is_ready && expected[i] > highest_ready) {
            highest_ready = expected[i];
        }
    }
    CHECK(sched_next()->priority == highest_ready);
}

static unsigned most_urgent_waiter(const mutex_t *mutex)
{
    unsigned highest = 0;
    for (int i = 0; i < TASKS; i++) {
        if (tasks[i].blocked_on == mutex && tasks[i].priority > highest) {
            highest = tasks[i].priority;
        }
    }
    return highest;
}

/* The one in front of the first task is the list itself, not another task. */
static bool is_first_of_its_priority(const task_t *task)
{
    uintptr_t before = (uintptr_t)task->node.prev;
    return before < (uintptr_t)&tasks[0] || before >= (uintptr_t)&tasks[TASKS];
}

int main(void)
{
    long handovers = 0, chains = 0, deadlocks = 0;

    for (unsigned episode = 0; episode < EPISODES; episode++) {
        srand(episode);
        uint32_t now = 0;
        sched_init();
        for (int i = 0; i < MUTEXES; i++) {
            mutex_init(&mutexes[i]);
        }
        for (int i = 0; i < TASKS; i++) {
            uint8_t priority = i == 0 ? 0 : (uint8_t)(1 + rand() % (TASK_PRIORITIES - 1));
            tasks[i] = (task_t){.priority = priority, .base_priority = priority};
            sched_make_ready(&tasks[i]);
        }

        for (int step = 0; step < STEPS; step++) {
            current_task = sched_next();
            mutex_t *mutex = &mutexes[rand() % MUTEXES];

            if (rand() % 4 == 0) {
                sched_wake_due(++now);
            } else if (current_task == &tasks[0]) {
                sched_wake_due(++now); /* the idle task does nothing itself */
            } else if (rand() % 3 == 0) {
                sched_delay(current_task, now + 1 + (uint32_t)(rand() % 8));
            } else if (mutex->owner == current_task) {
                unsigned urgent = most_urgent_waiter(mutex);
                mutex_unlock(mutex);
                if (urgent > 0) {
                    CHECK(mutex->owner != NULL);
                    CHECK(mutex->owner->priority == urgent);
                    CHECK(mutex->owner->is_ready);
                    handovers++;
                } else {
                    CHECK(mutex->owner == NULL);
                }
                CHECK(is_first_of_its_priority(current_task));
            } else {
                if (mutex->owner != NULL && mutex->owner->blocked_on != NULL) {
                    chains++;
                }
                bool expected = would_deadlock(current_task, mutex);
                CHECK(lock_reports_deadlock(mutex) == expected);
                if (expected) {
                    deadlocks++;
                    break; /* the kernel would have stopped here */
                }
                CHECK((mutex->owner == current_task) == current_task->is_ready);
            }
            check_priorities();
        }
    }
    /* All of them did happen. */
    CHECK(handovers > 10000 && chains > 1000 && deadlocks > 1000);
    printf("ok    host_mutex\n");
    return 0;
}
