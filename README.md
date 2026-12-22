# Mini RTOS

A small preemptive RTOS kernel for the ARM Cortex-M3, written in C with a little assembly. It targets the `mps2-an385` board emulated by QEMU, so no hardware is needed to run it.

**Status:** early. Tasks have fixed priorities, can sleep, and are preempted by a 1 kHz tick. Semaphores and message queues work between tasks and from interrupts, and mutexes have priority inheritance. Most stack overflows are stopped by the memory protection unit, and others are found at the next task switch.

## Build and run

```bash
make        # build
make run    # start it in QEMU (quit with Ctrl-A, then X)
make test   # run every test in QEMU
```

The scheduler logic is also tested on the PC, against a simpler model and with memory checks on. Each test in QEMU is a separate program. Some of them fail, hang or crash on purpose, to prove that the test runner notices.

## Tools

Developed on Ubuntu 26.04 under WSL2 with:

| Tool | Version |
|---|---|
| QEMU | 10.2.1 |
| arm-none-eabi-gcc | 14.2.1 |
| gdb-multiarch | 17.1 |
| GNU Make | 4.4.1 |

```bash
sudo apt install qemu-system-arm gcc-arm-none-eabi gdb-multiarch make python3
```

## Limits

This runs on an emulator, not a physical board. QEMU is not cycle accurate, so this repo makes no claims about real execution time.

## License

MIT
