# Bugs worth remembering

The more interesting mistakes found while building this, and the test that now guards against each one. Most were fixed before the code was committed, so the Git history does not show them.

## Starting the kernel with interrupts off crashed

**Seen:** a fault as soon as `kernel_start()` ran, if interrupts were disabled at that moment.
**Cause:** the first task is started with an `svc` instruction. With interrupts disabled the CPU cannot take that exception, and turns it into a HardFault.
**Fix:** enable interrupts right before the `svc`.
**Test:** [test_early_irq.c](../tests/test_early_irq.c)

## An interrupt could switch tasks before there was a task

**Seen:** a crash when an interrupt asked for a task switch while the kernel was starting.
**Cause:** the switch tried to save the registers of a task that was not running yet.
**Fix:** raise BASEPRI so that PendSV has to wait until the first task is running.
**Test:** [test_early_irq.c](../tests/test_early_irq.c)

## The fix above had a gap of a few instructions

**Seen:** nothing, for a long time. It turned up while rereading `kernel_start()`.
**Cause:** BASEPRI only holds back PendSV if PendSV has a low priority, and that priority was set a few instructions too late. An interrupt in between got through.
**Fix:** set the priorities first.
**Test:** [test_start_storm.c](../tests/test_start_storm.c) interrupts the startup at 46 different spacings. Tried at four optimisation levels, the old code crashed in 42 of 184 runs and the new code in none.

## Stopping a stack overflow damaged the memory it should protect

**Seen:** `selftest_overflow` failed, but only with optimisation turned off.
**Cause:** the guard sat at the very end of the stack. When it stopped a write, the CPU still saved its registers for the fault handler just below the guard, in somebody else's memory.
**Fix:** leave at least 32 spare bytes under the guard.
**Test:** [selftest_overflow_edge.c](../tests/selftest_overflow_edge.c) sets up the worst case, so it does not depend on what the compiler does.

## An interrupt handler could unlock a task's mutex

**Seen:** the owner check let it through.
**Cause:** in an interrupt handler, `current_task` is whichever task was interrupted. If that task held the mutex, the handler looked like the owner.
**Fix:** refuse to unlock from an interrupt handler.
**Test:** [selftest_mutex_irq.c](../tests/selftest_mutex_irq.c)

## The static analysis analysed nothing

**Seen:** `make analyze` was clean, and stayed clean with a null pointer bug added on purpose.
**Cause:** it used `-fsyntax-only`, and GCC then stops before its analyzer runs.
**Fix:** compile each file properly and throw the result away.

## The same random seed did not always give the same run

**Seen:** 1 of 36 repeated stress runs went differently, even with QEMU counting instructions instead of using the PC's clock.
**Cause:** not fully explained. It only happened when the emulated CPU went idle. With one extra task that never sleeps, 36 of 36 runs repeated exactly.
**Fix:** 12 of the 16 seeds keep the CPU busy, and one of them runs twice to compare. The other 4 do test idling.
**Test:** [test_stress.c](../tests/test_stress.c)

## A crash report blamed the wrong task

**Seen:** an interrupt handler that crashed on purpose was reported as a fault in the task it had interrupted.
**Cause:** the report always printed `current_task`, which does not change during an interrupt.
**Fix:** read from the saved registers whether a handler was running, and name that instead.
**Test:** [selftest_fault_irq.c](../tests/selftest_fault_irq.c)

## A wrong call wrote into the vector table

**Seen:** waiting for an empty queue before the kernel had started gave the right error message, but had already changed the word at address `0x24`. That entry is unused, so nothing else went wrong.
**Cause:** the queue stored a pointer in `current_task` before checking that there was a task. A null pointer plus an offset is a valid address here, because the vector table starts at 0.
**Fix:** every call that may wait checks first. It also checks when it would not have to wait this time, so that a mistake shows up at once.
**Test:** [selftest_wait_early.c](../tests/selftest_wait_early.c), [selftest_wait_in_irq.c](../tests/selftest_wait_in_irq.c)
