#ifndef FAULT_H
#define FAULT_H

/* Called after a fault has been reported. Halts by default; the tests
   replace it so a fault ends the run instead of hanging. */
void fault_stop(void);

/* For mistakes the kernel finds itself. Prints both strings and stops. */
__attribute__((noreturn)) void kernel_panic(const char *why, const char *who);

/* For a circle of tasks that wait for each other's mutexes. Prints the circle,
   starting with the given task and the mutex it wants, and stops. */
struct task;
struct mutex;
__attribute__((noreturn)) void kernel_panic_deadlock(const struct task *task,
                                                     const struct mutex *wanted);

#endif
