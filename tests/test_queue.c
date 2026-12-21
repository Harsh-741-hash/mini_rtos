/* Sends 100,000 numbered messages through each of three queues at once, and
   checks that none is lost, repeated, damaged or out of order. In one pair the
   sender is more urgent, in one the receiver, and in one they are equal. */

#include "queue.h"
#include "task.h"
#include "test.h"

#define STACK_WORDS 128
#define PAIRS       3
#define MESSAGES    100000u
#define CAPACITY    7

typedef struct {
    uint32_t number;
    uint32_t inverted;
    uint8_t low_byte;
} __attribute__((packed)) message_t; /* 9 bytes, to test unaligned copies */

static const unsigned sender_priority[PAIRS] = {1, 3, 2};
static const unsigned receiver_priority[PAIRS] = {1, 2, 3};

static task_t senders[PAIRS], receivers[PAIRS];
static uint32_t sender_stacks[PAIRS][STACK_WORDS];
static uint32_t receiver_stacks[PAIRS][STACK_WORDS];
static queue_t queues[PAIRS];
static message_t buffers[PAIRS][CAPACITY];
static volatile uint32_t finished;

static void sleep_forever(void)
{
    for (;;) {
        task_delay(1000);
    }
}

static void send(void *arg)
{
    queue_t *queue = &queues[(uint32_t)arg];

    for (uint32_t i = 0; i < MESSAGES; i++) {
        message_t message = {i, ~i, (uint8_t)i};
        CHECK(queue_send(queue, &message, WAIT_FOREVER));
    }
    sleep_forever();
}

static void receive(void *arg)
{
    queue_t *queue = &queues[(uint32_t)arg];

    for (uint32_t i = 0; i < MESSAGES; i++) {
        message_t message;
        CHECK(queue_receive(queue, &message, WAIT_FOREVER));
        CHECK(message.number == i);
        CHECK(message.inverted == ~i);
        CHECK(message.low_byte == (uint8_t)i);
    }

    /* The last pair to finish has the lowest priority, but do not rely on it:
       equal tasks could interrupt a plain ++. */
    if (__atomic_add_fetch(&finished, 1, __ATOMIC_SEQ_CST) == PAIRS) {
        test_pass();
    }
    sleep_forever();
}

int main(void)
{
    test_start();
    for (uint32_t i = 0; i < PAIRS; i++) {
        queue_init(&queues[i], buffers[i], sizeof(message_t), CAPACITY);
        task_create(&senders[i], "sender", send, (void *)i, sender_priority[i],
                    sender_stacks[i], STACK_WORDS);
        task_create(&receivers[i], "receiver", receive, (void *)i,
                    receiver_priority[i], receiver_stacks[i], STACK_WORDS);
    }
    kernel_start();
}
