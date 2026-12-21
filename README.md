# Mini RTOS

A small preemptive RTOS kernel for the ARM Cortex-M3, written in C with a little assembly. It targets the `mps2-an385` board emulated by QEMU, so no hardware is needed to run it.

**Status:** early. It boots, prints over UART, reports faults and has a test runner. There is no scheduler yet.

## Build and run

```bash
make        # build
make run    # start it in QEMU (quit with Ctrl-A, then X)
make test   # run every test in QEMU
```

Each test is a separate program. Some of them fail, hang or crash on purpose, to prove that the test runner notices.

## Planned

- Context switching with PendSV
- Fixed-priority preemptive scheduler with a 1 kHz tick
- Semaphores and message queues
- Mutexes with priority inheritance
- Stack overflow detection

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
