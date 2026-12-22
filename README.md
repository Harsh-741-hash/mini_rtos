# Mini RTOS

[![test](https://github.com/Harsh-741-hash/mini_rtos/actions/workflows/test.yml/badge.svg)](https://github.com/Harsh-741-hash/mini_rtos/actions/workflows/test.yml)

A small real-time operating system kernel for the ARM Cortex-M3, written in C with a little assembly. It runs on QEMU's emulated `mps2-an385` board, so you can try it without any hardware.

![The demo running in a terminal](docs/demo.gif)

The demo has four tasks that share a queue, a semaphore and two mutexes. At the end, `crash` overflows a stack on purpose, and the kernel stops and names the task. The sensor readings are made up.

## What it does

- Up to seven task priorities, plus an idle task. The most urgent task always runs, and tasks of equal priority take turns.
- A 1 kHz tick, delays, and periodic wake-ups that do not drift
- Counting semaphores and message queues, with timeouts, for tasks and interrupt handlers
- Event flags, to wait for any or all of several things at once
- Mutexes with priority inheritance, also along a chain of tasks
- Deadlock detection: if tasks wait for each other's mutexes in a circle, the kernel stops and names them
- Stack overflow detection, with the memory protection unit and a check at every task switch
- A fault report with the task or interrupt it happened in, the registers and the cause
- UART output sent by an interrupt, so tasks do not wait for it unless the buffer is full
- A trace of every task switch, and a script that draws it
- No heap: all memory is given to the kernel when a task or queue is created

## Run it

On Ubuntu 26.04, or in WSL:

```bash
sudo apt install git make python3 gcc gcc-arm-none-eabi qemu-system-arm
git clone https://github.com/Harsh-741-hash/mini_rtos.git
cd mini_rtos
make run
```

Type `help` for the commands. Press Ctrl-A, then X to quit.

```bash
make test      # run every test
make analyze   # check the kernel with GCC's static analyzer
make timeline  # draw the picture below again, as build/timeline.svg
```

## Using it

This sends a number from one task to another twice a second:

```c
#include "queue.h"
#include "task.h"
#include "uart.h"

static queue_t numbers;
static uint32_t numbers_buffer[4];
static task_t producer, consumer;
static uint32_t producer_stack[128], consumer_stack[128];

static void produce(void *arg)
{
    (void)arg;
    uint32_t last_wake = tick_count();
    for (uint32_t n = 0;; n++) {
        task_delay_until(&last_wake, TICK_HZ / 2);
        queue_send(&numbers, &n, WAIT_FOREVER);
    }
}

static void consume(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t n;
        queue_receive(&numbers, &n, WAIT_FOREVER);
        uart_put_dec(n);
        uart_puts("\n");
    }
}

int main(void)
{
    uart_init();
    queue_init(&numbers, numbers_buffer, sizeof(uint32_t), 4);
    task_create(&producer, "producer", produce, 0, 2, producer_stack, 128);
    task_create(&consumer, "consumer", consume, 0, 1, consumer_stack, 128);
    kernel_start();
}
```

To try it, replace `src/main.c` with it. The headers in `src/` describe every call.

## How a task switch works

![A context switch in six steps](docs/context-switch.svg)

The CPU saves half of the registers by itself when an exception starts, and the kernel saves the other half. The switch happens in PendSV, an exception with the lowest priority, so it always waits until every other interrupt handler has finished. A new task gets a stack that looks as if it had been switched out before, so starting a task is the same as resuming one.

| File | What is in it |
|---|---|
| `src/startup.c`, `linker.ld` | vector table, reset code and memory layout |
| `src/task.c` | everything about tasks that touches the hardware |
| `src/sched.c` | which task runs next, without any hardware access |
| `src/semaphore.c`, `src/queue.c`, `src/events.c`, `src/mutex.c` | ways for tasks to work together |
| `src/uart.c` | serial input and output |
| `src/trace.c`, `tools/timeline.py` | recording task switches, and drawing them |
| `src/fault.c` | what is printed when something goes wrong |
| `src/main.c` | the demo |

## Priority inheritance in one picture

![Three tasks, first with a semaphore and then with a mutex](docs/timeline.svg)

This is a recorded run. `high` needs a lock that `low` is holding. With a semaphore, `medium` gets in the way, and `high` has to wait for both of them. With a mutex, `low` runs at the priority of `high` until it gives the lock back.

## Testing

`make test` runs 51 programs in QEMU and 2 on the PC. The two on the PC compare the scheduler and the mutexes with simpler models, with GCC's memory checks turned on. 23 of the programs in QEMU fail, hang or crash on purpose, to prove that this gets noticed.

Two results, from [the log of a full run](docs/test-log.txt):

| Test | Without | With |
|---|---|---|
| Two tasks each add 1 to a shared counter a million times | 395,488 of 2,000,000 additions lost | none lost in a critical section |
| A high-priority task needs a lock that a low-priority task holds | waits 55 ticks with a semaphore | waits 5 ticks with a mutex |

The stress test runs eight tasks and an interrupt that do random things, with 16 different seeds, and checks that nothing was lost.

[docs/bugs.md](docs/bugs.md) describes the more interesting bugs found on the way.

## Limits

- It has only run in QEMU, never on a physical board. QEMU is not cycle accurate, so there are no claims about speed here.
- Tasks are not protected from each other. They all run privileged, and the guard only covers the end of the running task's own stack.
- An overflow that jumps over the guard is found at the next task switch, after the damage is done. If it leaves the end of the stack untouched and has gone back by then, it is missed. The stack used by interrupt handlers is not checked.
- Tasks cannot be created after the start or deleted, and mutexes have no timeout.
- Deadlocks are reported but not prevented, and only those between mutexes. Tasks that wait for each other through queues or semaphores just stop.

## Tools

Developed with QEMU 10.2.1, arm-none-eabi-gcc 14.2.1 and GNU Make 4.4.1, on Ubuntu 26.04 under WSL2.

The way tasks are started and switched is the usual one for a Cortex-M, and was compared with FreeRTOS's Cortex-M3 port. The board's addresses and registers were checked against QEMU's source code.

## License

MIT
