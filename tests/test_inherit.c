/* Follows the priorities step by step. A driver, more urgent than everyone,
   tells the workers what to do through a queue each, and looks at the result
   before the next step. */

#include "mutex.h"
#include "queue.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define WORKERS     4

enum { A, B, C, D }; /* with priorities 1 to 4 */

typedef enum { LOCK, UNLOCK, RECEIVE } action_t;
typedef struct {
    action_t action;
    void *object;
} command_t;

static task_t driver, workers[WORKERS];
static uint32_t driver_stack[STACK_WORDS], worker_stacks[WORKERS][STACK_WORDS];
static queue_t commands[WORKERS];
static command_t command_buffers[WORKERS][1];
static volatile uint32_t done[WORKERS]; /* commands completed */

static mutex_t first, second;
static queue_t data;
static uint32_t data_buffer[1];

static void run_worker(void *arg)
{
    uint32_t me = (uint32_t)arg;
    for (;;) {
        command_t command;
        uint32_t item;
        queue_receive(&commands[me], &command, WAIT_FOREVER);
        switch (command.action) {
        case LOCK:    mutex_lock(command.object); break;
        case UNLOCK:  mutex_unlock(command.object); break;
        case RECEIVE: queue_receive(command.object, &item, WAIT_FOREVER); break;
        }
        done[me]++;
    }
}

/* Returns true if the worker finished, false if it is still waiting. */
static bool tell(uint32_t worker, action_t action, void *object)
{
    uint32_t before = done[worker];
    command_t command = {action, object};
    CHECK(queue_send(&commands[worker], &command, NO_WAIT));
    task_delay(1);
    return done[worker] != before;
}

static void check_priorities(unsigned a, unsigned b, unsigned c, unsigned d)
{
    CHECK(workers[A].priority == a);
    CHECK(workers[B].priority == b);
    CHECK(workers[C].priority == c);
    CHECK(workers[D].priority == d);
}

static void run_driver(void *arg)
{
    (void)arg;
    task_delay(1); /* let the workers start waiting for commands */

    /* Two mutexes held at once: A only drops as far as the other one allows. */
    CHECK(tell(A, LOCK, &first));
    CHECK(tell(A, LOCK, &second));
    CHECK(!tell(B, LOCK, &first));
    check_priorities(2, 2, 3, 4);
    CHECK(!tell(D, LOCK, &second));
    check_priorities(4, 2, 3, 4);
    CHECK(tell(A, UNLOCK, &second));
    check_priorities(2, 2, 3, 4);
    CHECK(tell(A, UNLOCK, &first));
    check_priorities(1, 2, 3, 4);
    CHECK(second.owner == &workers[D] && first.owner == &workers[B]);
    CHECK(tell(D, UNLOCK, &second));
    CHECK(tell(B, UNLOCK, &first));

    /* A chain: D waits for B, which waits for A. */
    CHECK(tell(A, LOCK, &first));
    CHECK(tell(B, LOCK, &second));
    CHECK(!tell(B, LOCK, &first));
    check_priorities(2, 2, 3, 4);
    CHECK(!tell(D, LOCK, &second));
    check_priorities(4, 4, 3, 4);
    CHECK(tell(A, UNLOCK, &first));
    check_priorities(1, 4, 3, 4);
    CHECK(tell(B, UNLOCK, &second));
    check_priorities(1, 2, 3, 4);
    CHECK(tell(D, UNLOCK, &second));
    CHECK(tell(B, UNLOCK, &first));

    /* A and C both wait for data. C would be first, but then D needs the mutex
       that A holds, so A has to move ahead of C. */
    uint32_t item = 0;
    CHECK(tell(A, LOCK, &first));
    CHECK(!tell(A, RECEIVE, &data));
    CHECK(!tell(C, RECEIVE, &data));
    CHECK(!tell(D, LOCK, &first));
    check_priorities(4, 2, 3, 4);
    uint32_t a_done = done[A], c_done = done[C];
    CHECK(queue_send(&data, &item, NO_WAIT));
    task_delay(1);
    CHECK(done[A] == a_done + 1 && done[C] == c_done);
    CHECK(tell(A, UNLOCK, &first));
    check_priorities(1, 2, 3, 4);
    test_pass();
}

int main(void)
{
    test_start();
    mutex_init(&first);
    mutex_init(&second);
    queue_init(&data, data_buffer, sizeof(uint32_t), 1);
    for (uint32_t i = 0; i < WORKERS; i++) {
        queue_init(&commands[i], command_buffers[i], sizeof(command_t), 1);
        task_create(&workers[i], "worker", run_worker, (void *)i, i + 1,
                    worker_stacks[i], STACK_WORDS);
    }
    task_create(&driver, "driver", run_driver, 0, 5, driver_stack, STACK_WORDS);
    kernel_start();
}
