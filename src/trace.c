#include "trace.h"

#include "critical.h"
#include "kernel.h"
#include "uart.h"

static trace_entry_t *entries;
static uint32_t capacity, count, lost;
static bool recording;

static void add(const char *mark)
{
    uint32_t state = critical_enter();
    if (recording && current_task != NULL) {
        if (count < capacity) {
            uint32_t now = task_time_us();
            entries[count++] = (trace_entry_t){now, current_task, mark};
        } else {
            lost++;
        }
    }
    critical_exit(state);
}

void trace_start(trace_entry_t *buffer, uint32_t size)
{
    uint32_t state = critical_enter();
    entries = buffer;
    capacity = size;
    count = 0;
    lost = 0;
    recording = true;
    add(NULL); /* whoever is running now */
    critical_exit(state);
}

void trace_stop(void)
{
    recording = false;
}

void trace_mark(const char *text)
{
    add(text);
}

void trace_switch(void)
{
    add(NULL);
}

void trace_print(void)
{
    trace_stop();
    uart_puts("trace begin\n");
    for (uint32_t i = 0; i < count; i++) {
        uart_put_dec(entries[i].time);
        uart_putc('\t');
        uart_puts(entries[i].task->name);
        if (entries[i].mark != NULL) {
            uart_putc('\t');
            uart_puts(entries[i].mark);
        }
        uart_puts("\n");
    }
    uart_puts("trace end, ");
    uart_put_dec(lost);
    uart_puts(" lost\n");
}
