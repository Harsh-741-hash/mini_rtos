/* Demo with all parts of the kernel at work. The readings are made up.

   sensor     takes a reading at a fixed rate       -> queue ->
   collector  adds it to the statistics, which a mutex protects
   reporter   prints them when a semaphore tells it to
   shell      gets typed characters from the UART interrupt through a queue */

#include "mutex.h"
#include "queue.h"
#include "semaphore.h"
#include "task.h"
#include "uart.h"

#define STACK_WORDS    160
#define SENSOR_PERIOD  (TICK_HZ / 20)
#define LINE_LENGTH    32

enum { SENSOR, COLLECTOR, REPORTER, SHELL, TASKS };

static task_t tasks[TASKS];
static uint32_t stacks[TASKS][STACK_WORDS];

static queue_t readings;
static uint32_t readings_buffer[8];
static queue_t typed;
static char typed_buffer[128];

static mutex_t output; /* keeps whole blocks of text together */
static semaphore_t report_wanted;

static mutex_t statistics_lock;
static struct {
    uint32_t count, smallest, largest;
    uint64_t sum; /* 32 bits would be full after 11 days */
} statistics;

static void run_sensor(void *arg)
{
    (void)arg;
    uint32_t last_wake = tick_count();
    uint32_t step = 0;

    for (;;) {
        task_delay_until(&last_wake, SENSOR_PERIOD);
        step = (step + 1) % 40;
        uint32_t reading = 200 + (step < 20 ? step : 40 - step); /* up and down */
        queue_send(&readings, &reading, NO_WAIT);
    }
}

static void run_collector(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t reading;
        queue_receive(&readings, &reading, WAIT_FOREVER);

        mutex_lock(&statistics_lock);
        if (statistics.count == 0 || reading < statistics.smallest) {
            statistics.smallest = reading;
        }
        if (reading > statistics.largest) {
            statistics.largest = reading;
        }
        statistics.sum += reading;
        statistics.count++;
        mutex_unlock(&statistics_lock);
    }
}

static void print_number(const char *label, uint32_t value)
{
    uart_puts(label);
    uart_put_dec(value);
}

static void run_reporter(void *arg)
{
    (void)arg;
    for (;;) {
        semaphore_take(&report_wanted, WAIT_FOREVER);

        /* Copy first, so that the lock is not held during the slow printing. */
        mutex_lock(&statistics_lock);
        uint32_t count = statistics.count;
        uint64_t sum = statistics.sum;
        uint32_t smallest = statistics.smallest, largest = statistics.largest;
        mutex_unlock(&statistics_lock);

        mutex_lock(&output);
        print_number("readings ", count);
        if (count > 0) {
            print_number(", smallest ", smallest);
            print_number(", largest ", largest);
            print_number(", average ", (uint32_t)(sum / count));
        }
        uart_puts("\n");
        mutex_unlock(&output);
    }
}

static bool equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Reads up to Enter and shows what is typed. Anything too long is cut off. */
static void read_line(char *line)
{
    size_t length = 0;

    for (;;) {
        char c;
        queue_receive(&typed, &c, WAIT_FOREVER);

        if (c == '\r' || c == '\n') {
            line[length] = '\0';
            uart_puts("\n");
            return;
        }
        if (c == '\b' || c == 127) {
            if (length > 0) {
                length--;
                uart_puts("\b \b");
            }
        } else if (c >= ' ' && length < LINE_LENGTH - 1) {
            line[length++] = c;
            uart_putc(c);
        }
    }
}

static void print_tasks(void)
{
    for (int i = 0; i < TASKS; i++) {
        uart_puts(tasks[i].name);
        print_number(": priority ", tasks[i].base_priority);
        print_number(", stack never used ", task_stack_unused(&tasks[i]));
        print_number(" of ", STACK_WORDS);
        uart_puts(" words\n");
    }
}

__attribute__((noinline)) static uint32_t use_up_stack(uint32_t depth)
{
    volatile uint32_t local = depth;
    return depth == 0 ? 0 : use_up_stack(depth - 1) + local;
}

static void run_shell(void *arg)
{
    (void)arg;
    char line[LINE_LENGTH];

    for (;;) {
        uart_puts("> ");
        read_line(line);

        if (equal(line, "stats")) {
            semaphore_give(&report_wanted); /* the reporter is more urgent, so
                                               it prints before this returns */
            continue;
        }

        mutex_lock(&output);
        if (equal(line, "help")) {
            uart_puts("stats  statistics of the readings\n"
                      "tasks  priority and stack use of each task\n"
                      "time   ticks since the start\n"
                      "crash  overflow this task's stack, to see it caught\n");
        } else if (equal(line, "tasks")) {
            print_tasks();
        } else if (equal(line, "time")) {
            print_number("tick ", tick_count());
            uart_puts("\n");
        } else if (equal(line, "crash")) {
            use_up_stack(1000);
        } else if (line[0] != '\0') {
            uart_puts("unknown command, try help\n");
        }
        mutex_unlock(&output);
    }
}

int main(void)
{
    uart_init();
    uart_puts("Mini RTOS: boot ok. Type help and press Enter.\n");

    mutex_init(&output);
    mutex_init(&statistics_lock);
    semaphore_init(&report_wanted, 0, 1);
    queue_init(&readings, readings_buffer, sizeof(uint32_t), 8);
    queue_init(&typed, typed_buffer, sizeof(char), sizeof(typed_buffer));
    uart_receive_into(&typed);
    uart_send_by_interrupt();

    task_create(&tasks[SENSOR], "sensor", run_sensor, 0, 4, stacks[SENSOR], STACK_WORDS);
    task_create(&tasks[COLLECTOR], "collector", run_collector, 0, 3, stacks[COLLECTOR], STACK_WORDS);
    task_create(&tasks[REPORTER], "reporter", run_reporter, 0, 2, stacks[REPORTER], STACK_WORDS);
    task_create(&tasks[SHELL], "shell", run_shell, 0, 1, stacks[SHELL], STACK_WORDS);
    kernel_start();
}
