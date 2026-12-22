#!/usr/bin/env python3
"""Run each test program in QEMU and check how it ended.

Usage: run.py build/mini-rtos.elf build/tests/*.elf
"""

import os
import re
import select
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

TIMEOUT_S = 60
HANG_TIMEOUT_S = 3

# Must match tests/test.c.
RESULTS = {0: "pass", 10: "fail", 11: "fault"}

# These go wrong on purpose, to prove that the runner notices.
EXPECTED = {
    "selftest_fail": "fail",
    "selftest_hang": "hang",
    "selftest_fault": "fault",
    "selftest_fault_psp": "fault",
    "selftest_fault_irq": "fault",
    "selftest_badstack": "fault",
    "selftest_task_return": "fault",
    "selftest_small_stack": "fault",
    "selftest_bad_priority": "fault",
    "selftest_delay_critical": "fault",
    "selftest_wait_in_irq": "fault",
    "selftest_wait_early": "fault",
    "selftest_task_twice": "fault",
    "selftest_deadlock": "fault",
    "selftest_uart_panic": "fault",
    "selftest_mutex_thief": "fault",
    "selftest_mutex_twice": "fault",
    "selftest_mutex_irq": "fault",
    "selftest_overflow": "fault",
    "selftest_overflow_edge": "fault",
    "selftest_overflow_irq": "fault",
    "selftest_overflow_jump": "fault",
    "selftest_overflow_no_mpu": "fault",
}

EXPECTED_TEXT = {
    "selftest_fail": "FAIL tests/selftest_fail.c:8: 1 + 1 == 3\n",
    # 0x60000000 less the 32 bytes the CPU tried to push.
    "selftest_badstack": "bad stack pointer: 0x5fffffe0\n",
    "selftest_task_return": "task returned: bad\n",
    "selftest_small_stack": "stack too small: tiny\n",
    "selftest_bad_priority": "priority out of range: zero\n",
    "selftest_delay_critical": "cannot wait in a critical section: sleeper\n",
    "selftest_wait_in_irq": "cannot wait in an interrupt, over victim\n",
    "selftest_wait_early": "cannot wait before kernel_start\nthe vector table is intact\n",
    "selftest_fault_irq": "in    interrupt 3\nover  innocent\n",
    "selftest_task_twice": "task or stack used twice: second\n",
    "selftest_deadlock": (
        "deadlock\n"
        "blue waits for a mutex held by red\n"
        "red waits for a mutex held by green\n"
        "green waits for a mutex held by blue\n"
    ),
    "selftest_mutex_thief": "mutex unlocked by a task that does not hold it: thief\n",
    "selftest_mutex_twice": "mutex locked twice: greedy\n",
    "selftest_mutex_irq": "mutex unlocked in an interrupt, over holder\n",
    "selftest_overflow": "task  deep\nstack overflow\n",
    "selftest_overflow_edge": "task  edge\nstack overflow\n",
    "selftest_overflow_irq": "task  full\nstack overflow\nthe registers could not be saved\n",
    "selftest_overflow_jump": "stack overflow in task: jumper\n",
    "selftest_overflow_no_mpu": "stack overflow in task: careless\n",
    "selftest_uart_panic": (
        "0123456789" * 6564 + "last words\n\n*** PANIC ***\n"
        "mutex unlocked by a task that does not hold it: hasty\n"
    ),
    "test_uart_tx_irq": "0123456789" * 8100 + "\nPASS\n",
    "test_uart": "0123456789" * 500 + "\n0x0123abcd\n0 1090 4294967295\n",
}


# These depend on where exactly the tick lands. By default QEMU follows the
# PC's clock and only takes interrupts between blocks of code. With icount every
# instruction takes 32 ns of virtual time and a tick can land on any of them,
# in the same place on every run.
ICOUNT = {
    "test_critical", "test_delay", "test_inherit", "test_interrupt",
    "test_inversion", "test_priority", "test_queue_timeout", "test_race",
    "test_semaphore", "test_start_storm", "test_stress", "test_switch",
    "test_tick", "test_trace", "test_wrap",
}

# Tests that run several times, with a different number in TEST_PARAMETER.
PARAMETERS = {
    "test_start_storm": range(4, 50),  # timer counts between interrupts
    "test_stress": [*range(1, 13), *range(100, 104)],  # random seeds
}
PARAMETER_ADDRESS = 0x20300000

# Typed into the UART while the test runs.
INPUT = {"test_uart_rx": b"0123456789" * 101}


# Read nothing from these for a second, so that QEMU's output gets stuck and the
# emulated UART is busy, as a real one would be.
SLOW_READER = {"test_uart_tx", "test_uart_tx_irq", "selftest_uart_panic"}


def run(elf, parameter=None):
    """Return (result, output) for one run of a test program."""
    hang_expected = EXPECTED.get(elf.stem) == "hang"
    command = [
        "qemu-system-arm", "-M", "mps2-an385",
        "-display", "none", "-monitor", "none", "-serial", "stdio",
        "-semihosting", "-kernel", str(elf),
    ]
    if parameter is not None:
        command += [
            "-device",
            f"loader,addr={PARAMETER_ADDRESS:#x},data={parameter},data-len=4",
        ]
    if elf.stem in ICOUNT:
        command += ["-icount", "shift=5,sleep=off"]
    try:
        qemu = subprocess.Popen(
            command,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        if elf.stem in SLOW_READER:
            time.sleep(1)
        raw, _ = qemu.communicate(
            INPUT.get(elf.stem, b""),
            timeout=HANG_TIMEOUT_S if hang_expected else TIMEOUT_S,
        )
        result = RESULTS.get(qemu.returncode, f"exit code {qemu.returncode}")
    except subprocess.TimeoutExpired:
        qemu.kill()
        raw, _ = qemu.communicate()
        result = "hang"
    return result, raw.decode("ascii", "replace").replace("\r\n", "\n")


def symbol_address(elf, name):
    listing = subprocess.run(
        ["arm-none-eabi-nm", str(elf)], check=True, capture_output=True, text=True
    ).stdout
    match = re.search(rf"^([0-9a-f]+) \w {name}$", listing, re.MULTILINE)
    return int(match.group(1), 16) if match else None


def find_problem(elf, parameter=None):
    """Return (problem, output); problem is None if the test did as expected."""
    result, output = run(elf, parameter)

    expected = EXPECTED.get(elf.stem, "pass")
    if result != expected:
        return f"expected {expected}, got {result}", output

    # Exit code 0 alone could also mean that QEMU quit for another reason.
    if expected == "pass" and not output.endswith("PASS\n"):
        return "exited with 0 but never printed PASS", output

    text = EXPECTED_TEXT.get(elf.stem)
    if text is not None and text not in output:
        return "expected text is missing from the output", output

    if (elf.stem in ("selftest_overflow", "selftest_overflow_edge")
            and not output.endswith("is intact\n")):
        return "the overflow damaged other memory", output

    if elf.stem == "test_trace":
        lines = output.split("\n")
        marks = [line.split("\t")[1:] for line in lines if "\t" in line]
        if marks != [["urgent"]] + [["urgent", "again"]] * 7 or "trace end, 13 lost" not in lines:
            return "the printed trace is wrong", output

    if elf.stem == "test_uart_tx":
        printed = output.split("\n")[0]
        letters = "".join(c for c in printed if c.isalpha())
        digits = "".join(c for c in printed if c.isdigit())
        if letters != "abcdefghij" * 6000 or digits != "0123456789" * 6000:
            return "characters were lost or in the wrong order", output

    if elf.stem in ("selftest_fault", "selftest_fault_psp"):
        match = re.search(r"^pc +0x([0-9a-f]{8})$", output, re.MULTILINE)
        reported = int(match.group(1), 16) if match else None
        actual = symbol_address(elf, "bad_instruction")
        if reported is None or reported != actual:
            return f"reported pc {reported}, but the bad instruction is at {actual}", output

    return None, output


# What to type into the demo, and what must then appear.
DEMO = [
    ("", r"boot ok.*> $"),
    ("help\r", r"stack, to see it caught\n> $"),
    ("wrong\r", r"unknown command, try help\n> $"),
    ("taskz\x7fs\r", r"sensor: priority 4, stack never used \d+ of 160 words\n.*> $"),
    ("stats\r", r"readings [1-9]\d*, smallest 20\d, largest 2\d\d, average 2\d\d\n> $"),
    ("time\r", r"tick \d+\n> $"),
    ("crash\r", r"task  shell\nstack overflow\n.*hfsr +0x\w{8}\n"),
]


def check_demo(elf):
    """Use the demo program the way a person would."""
    demo = subprocess.Popen(
        ["qemu-system-arm", "-M", "mps2-an385", "-display", "none",
         "-monitor", "none", "-serial", "stdio", "-kernel", str(elf)],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
    )
    try:
        for typed, expected in DEMO:
            if typed == "stats\r":
                time.sleep(0.5)  # let some readings come in
            demo.stdin.write(typed.encode())
            demo.stdin.flush()
            output = ""
            deadline = time.monotonic() + 10
            while not re.search(expected, output, re.DOTALL):
                left = deadline - time.monotonic()
                if left <= 0 or not select.select([demo.stdout], [], [], left)[0]:
                    return f"no proper answer to {typed!r}", output
                output += os.read(demo.stdout.fileno(), 4096).decode("ascii", "replace")
                output = output.replace("\r\n", "\n")
        return None, ""
    finally:
        demo.kill()
        demo.wait()


def check(elf):
    """Run a test as often as it asks for, and stop at the first problem."""
    if elf.stem == "mini-rtos":
        return check_demo(elf)

    if elf.stem == "test_stress":
        # The same seed must give the same run, or a failure cannot be repeated.
        first, second = run(elf, 1), run(elf, 1)
        if first != second:
            return "two runs with seed 1 differ", first[1] + second[1]

    for parameter in PARAMETERS.get(elf.stem, [None]):
        problem, output = find_problem(elf, parameter)
        if problem is not None:
            if parameter is not None:
                problem = f"with {parameter}: {problem}"
            return problem, output
    return None, ""


def main():
    elfs = [Path(arg) for arg in sys.argv[1:]]
    if not elfs:
        sys.exit("no test programs given")

    failures = 0
    with ThreadPoolExecutor(max_workers=4) as pool:
        for elf, (problem, output) in zip(elfs, pool.map(check, elfs)):
            if problem is None:
                print(f"ok    {elf.stem}")
            else:
                failures += 1
                print(f"FAIL  {elf.stem}: {problem}")
                print("      last output: " + repr(output[-400:]))

    print(f"{len(elfs) - failures} of {len(elfs)} passed")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
