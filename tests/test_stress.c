/* Eight tasks and an interrupt use everything at random for a while: delays,
   mutexes inside each other, queues, semaphores and events with short timeouts. At the
   end nothing may be missing. run.py passes in the seed, which decides the
   priorities, the order of events and when the interrupts come.

   QEMU only repeats a run exactly while the CPU never goes idle. Seeds below 100
   therefore get one more task that never sleeps. The others do test idling, but
   may not go the same way twice. */

#include "critical.h"
#include "events.h"
#include "mutex.h"
#include "queue.h"
#include "semaphore.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS 224
#define WORKERS     8
#define ACTORS      (WORKERS + 1) /* the interrupt keeps its own totals */
#define MUTEXES     3
#define QUEUES      2
#define SEMAPHORES  2
#define END_TICK    1500u

#define NVIC_ISER0      (*(volatile uint32_t *)0xE000E100u)
#define TIMER0_BIT      (1u << 8)
#define TIMER0_CTRL     (*(volatile uint32_t *)0x40000000u)
#define TIMER0_VALUE    (*(volatile uint32_t *)0x40000004u)
#define TIMER0_RELOAD   (*(volatile uint32_t *)0x40000008u)
#define TIMER0_INTCLEAR (*(volatile uint32_t *)0x4000000Cu)
#define CTRL_ENABLE     (1u << 0)
#define CTRL_IRQ        (1u << 3)

typedef struct {
    uint32_t id;
    uint32_t inverted;
} item_t;

static task_t workers[WORKERS], checker, filler;
static uint32_t stacks[WORKERS][STACK_WORDS], checker_stack[STACK_WORDS];
static uint32_t filler_stack[STACK_WORDS];

static mutex_t mutexes[MUTEXES];
static volatile bool inside[MUTEXES];
static volatile uint32_t protected_count[MUTEXES];
static queue_t queues[QUEUES];
static item_t queue_buffers[QUEUES][4];
static semaphore_t semaphores[SEMAPHORES];
static events_t events;
static semaphore_t finished;

/* Each actor only writes to its own row, so these need no protection. */
static struct {
    uint32_t random;
    uint32_t locks[MUTEXES];
    uint32_t sent, sent_sum;
    uint32_t received, received_sum;
    uint32_t given, taken;
    uint32_t timeouts;
    uint32_t boosted; /* how often it found its priority raised */
} actors[ACTORS];

static volatile uint32_t history = 2166136261u;

static uint32_t next_random(uint32_t me, uint32_t limit)
{
    uint32_t x = actors[me].random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    actors[me].random = x;
    return (x >> 8) % limit;
}

/* Mixes an event into one number. Two runs only end up with the same number if
   they did the same things in the same order at the same ticks. */
static void record(uint32_t me, uint32_t event)
{
    uint32_t state = critical_enter();
    history = (history ^ (event << 24 | me << 16 | (tick_count() & 0xFFFFu))) * 16777619u;
    critical_exit(state);
}

static void pause_a_little(uint32_t me)
{
    uint32_t start = tick_count();
    uint32_t length = next_random(me, 3);

    switch (next_random(me, 4)) {
    case 0:
        task_yield();
        break;
    case 1:
        task_delay(length);
        CHECK(length == 0 || tick_count() - start > length);
        break;
    case 2:
        for (volatile uint32_t i = next_random(me, 2000); i > 0; i--) {
        }
        break;
    default:
        break;
    }
}

/* Always locks in the same order, so there can be no deadlock. */
static void use_mutex(uint32_t me, uint32_t which)
{
    mutex_lock(&mutexes[which]);
    CHECK(!inside[which]);
    inside[which] = true;
    uint32_t copy = protected_count[which];

    pause_a_little(me);
    if (which + 1 < MUTEXES && next_random(me, 2) == 0) {
        use_mutex(me, which + 1);
    }
    if (workers[me].priority > workers[me].base_priority) {
        actors[me].boosted++;
    }

    protected_count[which] = copy + 1;
    CHECK(inside[which]);
    inside[which] = false;
    actors[me].locks[which]++;
    record(me, 1);
    mutex_unlock(&mutexes[which]);
}

static void send(uint32_t me, uint32_t timeout)
{
    uint32_t id = actors[me].random;
    item_t item = {id, ~id};
    if (queue_send(&queues[next_random(me, QUEUES)], &item, timeout)) {
        actors[me].sent++;
        actors[me].sent_sum += id;
        record(me, 2);
    } else {
        actors[me].timeouts++;
        record(me, 3);
    }
}

static void receive(uint32_t me, uint32_t timeout)
{
    item_t item;
    if (queue_receive(&queues[next_random(me, QUEUES)], &item, timeout)) {
        CHECK(item.inverted == ~item.id);
        actors[me].received++;
        actors[me].received_sum += item.id;
        record(me, 4);
    } else {
        actors[me].timeouts++;
        record(me, 5);
    }
}

static void give(uint32_t me)
{
    if (semaphore_give(&semaphores[next_random(me, SEMAPHORES)])) {
        actors[me].given++;
        record(me, 6);
    }
}

static void take(uint32_t me, uint32_t timeout)
{
    if (semaphore_take(&semaphores[next_random(me, SEMAPHORES)], timeout)) {
        actors[me].taken++;
        record(me, 7);
    } else {
        actors[me].timeouts++;
        record(me, 8);
    }
}

static void set_events(uint32_t me)
{
    events_set(&events, 1 + next_random(me, 15));
    record(me, 9);
}

/* Nobody counts flags, but what comes back must fit what was asked for. */
static void wait_events(uint32_t me, uint32_t timeout)
{
    uint32_t wanted = 1 + next_random(me, 15);
    uint32_t options = next_random(me, 4); /* any or all, clear or keep */
    uint32_t found = events_wait(&events, wanted, options, timeout);

    CHECK((found & ~wanted) == 0);
    CHECK((options & EVENTS_ALL) == 0 || found == 0 || found == wanted);
    if (found == 0) {
        actors[me].timeouts++;
    } else if (next_random(me, 2) == 0) {
        events_clear(&events, found); /* or soon all of them would be set */
    }
    record(me, found != 0 ? 10 : 11);
}

static void run_worker(void *arg)
{
    uint32_t me = (uint32_t)arg;

    while (tick_count() < END_TICK) {
        uint32_t timeout = next_random(me, 4); /* 0 is NO_WAIT */
        switch (next_random(me, 9)) {
        case 0:  use_mutex(me, next_random(me, MUTEXES)); break;
        case 1:  use_mutex(me, 0); break;
        case 2:  send(me, timeout); break;
        case 3:  receive(me, timeout); break;
        case 4:  give(me); break;
        case 5:  take(me, timeout); break;
        case 6:  set_events(me); break;
        case 7:  wait_events(me, timeout); break;
        default: pause_a_little(me); break;
        }
    }
    CHECK(workers[me].priority == workers[me].base_priority);
    CHECK(semaphore_give(&finished));
    for (;;) {
        task_delay(100000);
    }
}

void TIMER0_Handler(void)
{
    const uint32_t me = WORKERS;

    TIMER0_INTCLEAR = 1;
    switch (next_random(me, 5)) {
    case 0:  send(me, NO_WAIT); break;
    case 1:  receive(me, NO_WAIT); break;
    case 2:  give(me); break;
    case 3:  set_events(me); break;
    default: take(me, NO_WAIT); break;
    }
    TIMER0_VALUE = 500 + next_random(me, 50000); /* 20 us to 2 ms */
}

static void run_filler(void *arg)
{
    (void)arg;
    for (;;) {
    }
}

static void run_checker(void *arg)
{
    (void)arg;
    for (int i = 0; i < WORKERS; i++) {
        CHECK(semaphore_take(&finished, 10000));
    }
    TIMER0_CTRL = 0;

    uint32_t locks[MUTEXES] = {0};
    uint32_t items = 0, sum = 0, tokens = 0, timeouts = 0, boosted = 0;
    for (int i = 0; i < ACTORS; i++) {
        for (int m = 0; m < MUTEXES; m++) {
            locks[m] += actors[i].locks[m];
        }
        items += actors[i].sent - actors[i].received;
        sum += actors[i].sent_sum - actors[i].received_sum;
        tokens += actors[i].given - actors[i].taken;
        timeouts += actors[i].timeouts;
        boosted += actors[i].boosted;
    }
    for (int m = 0; m < MUTEXES; m++) {
        CHECK(mutexes[m].owner == NULL);
        CHECK(protected_count[m] == locks[m]);
        CHECK(locks[m] > 100);
    }

    /* Whatever was sent and not received must still be in the queues. */
    for (int q = 0; q < QUEUES; q++) {
        item_t item;
        while (queue_receive(&queues[q], &item, NO_WAIT)) {
            items--;
            sum -= item.id;
        }
    }
    CHECK(items == 0);
    CHECK(sum == 0);
    for (int s = 0; s < SEMAPHORES; s++) {
        while (semaphore_take(&semaphores[s], NO_WAIT)) {
            tokens--;
        }
    }
    CHECK(tokens == 0);

    uart_puts("mutex locks ");
    uart_put_dec(locks[0] + locks[1] + locks[2]);
    uart_puts(", priority found raised ");
    uart_put_dec(boosted);
    uart_puts(", timeouts ");
    uart_put_dec(timeouts);
    uart_puts(", history ");
    uart_put_hex(history);
    uart_puts("\n");
    CHECK(boosted > 0 && timeouts > 100); /* or it did not test much */
    test_pass();
}

int main(void)
{
    test_start();
    for (uint32_t i = 0; i < ACTORS; i++) {
        actors[i].random = (TEST_PARAMETER * ACTORS + i + 1) * 2654435761u;
    }
    for (int i = 0; i < MUTEXES; i++) {
        mutex_init(&mutexes[i]);
    }
    for (int i = 0; i < QUEUES; i++) {
        queue_init(&queues[i], queue_buffers[i], sizeof(item_t), 4);
    }
    for (int i = 0; i < SEMAPHORES; i++) {
        semaphore_init(&semaphores[i], 0, 3);
    }
    events_init(&events);
    semaphore_init(&finished, 0, WORKERS);

    for (uint32_t i = 0; i < WORKERS; i++) {
        task_create(&workers[i], "worker", run_worker, (void *)i,
                    2 + next_random(i, 5), stacks[i], STACK_WORDS);
    }
    if (TEST_PARAMETER < 100) {
        task_create(&filler, "filler", run_filler, 0, 1, filler_stack, STACK_WORDS);
    }
    task_create(&checker, "checker", run_checker, 0, 7, checker_stack, STACK_WORDS);

    NVIC_ISER0 = TIMER0_BIT;
    TIMER0_RELOAD = 25000000;
    TIMER0_VALUE = 25000;
    TIMER0_CTRL = CTRL_IRQ | CTRL_ENABLE;
    kernel_start();
}
