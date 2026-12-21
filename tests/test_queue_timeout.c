/* Full and empty queues, timeouts, and messages that arrive on the very tick
   on which the receiver gives up. */

#include "queue.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define ROUNDS      2000u

static task_t checker, helper;
static uint32_t checker_stack[STACK_WORDS], helper_stack[STACK_WORDS];
static queue_t queue, start_sending;
static uint32_t buffer[2], start_buffer[1];

static void check_edges(void)
{
    uint32_t item = 99;
    uint32_t start = tick_count();

    CHECK(!queue_receive(&queue, &item, NO_WAIT));
    CHECK(tick_count() == start);
    CHECK(!queue_receive(&queue, &item, 3));
    CHECK(tick_count() == start + 4);
    CHECK(item == 99); /* a failed receive leaves it alone */

    for (uint32_t round = 0; round < 5; round++) { /* past the buffer's end */
        for (uint32_t i = 0; i < 2; i++) {
            item = 10 * round + i;
            CHECK(queue_send(&queue, &item, NO_WAIT));
        }
        item = 1000;
        CHECK(!queue_send(&queue, &item, NO_WAIT));
        start = tick_count();
        CHECK(!queue_send(&queue, &item, 3));
        CHECK(tick_count() == start + 4);

        for (uint32_t i = 0; i < 2; i++) {
            CHECK(queue_receive(&queue, &item, NO_WAIT));
            CHECK(item == 10 * round + i); /* and not 1000 */
        }
        CHECK(!queue_receive(&queue, &item, NO_WAIT));
    }
}

static void run_checker(void *arg)
{
    (void)arg;
    check_edges();

    uint32_t item = 0;
    CHECK(queue_send(&start_sending, &item, NO_WAIT));

    /* Both sides sleep for a few ticks at a time, so they often meet on the
       same tick. Each message must arrive once, whatever happens first. */
    uint32_t next = 0, timeouts = 0;
    for (uint32_t i = 0; next < ROUNDS; i++) {
        if (queue_receive(&queue, &item, 1 + i % 3)) {
            CHECK(item == next);
            next++;
        } else {
            timeouts++;
        }
    }
    CHECK(timeouts > ROUNDS / 10);
    test_pass();
}

static void run_helper(void *arg)
{
    (void)arg;
    uint32_t item;
    CHECK(queue_receive(&start_sending, &item, WAIT_FOREVER));

    for (uint32_t i = 0;; i++) {
        task_delay((i * 7) % 5);
        CHECK(queue_send(&queue, &i, WAIT_FOREVER));
    }
}

int main(void)
{
    test_start();
    queue_init(&queue, buffer, sizeof(uint32_t), 2);
    queue_init(&start_sending, start_buffer, sizeof(uint32_t), 1);
    task_create(&checker, "checker", run_checker, 0, 1, checker_stack, STACK_WORDS);
    task_create(&helper, "helper", run_helper, 0, 1, helper_stack, STACK_WORDS);
    kernel_start();
}
