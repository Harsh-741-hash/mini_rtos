#ifndef TEST_H
#define TEST_H

#include <stdint.h>

/* Each test is a separate program: call test_start(), use CHECK(), and end
   with test_pass(). The result reaches the PC as QEMU's exit code. */

void test_start(void);
__attribute__((noreturn)) void test_pass(void);
__attribute__((noreturn)) void test_fail(const char *what);

/* A number that run.py passes in, for tests that it runs more than once. QEMU
   writes it to this address, far from everything else, before the CPU starts. */
#define TEST_PARAMETER (*(volatile uint32_t *)0x20300000u)

/* A test can define this to look around after a fault, before QEMU exits. */
void test_after_fault(void);

#define TEST_STR2(x) #x
#define TEST_STR(x)  TEST_STR2(x)

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            test_fail(__FILE__ ":" TEST_STR(__LINE__) ": " #cond "\n"); \
        }                                                               \
    } while (0)

#endif
