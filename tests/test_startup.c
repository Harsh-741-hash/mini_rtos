/* Globals must be correct in main, and SVC must reach our handler. */

#include "test.h"

#include <stdint.h>

void Reset_Handler(void);

static volatile uint32_t with_value = 0x1234ABCD;
static volatile uint8_t odd_size = 0x5A;
static volatile uint32_t without_value;
static volatile uint32_t svc_count;

/* Far from .data, .bss and the stack, so startup never touches it. */
#define SECOND_BOOT (*(volatile uint32_t *)0x20200000u)
#define MARKER      0x55AA55AAu

void SVC_Handler(void)
{
    svc_count++;
}

int main(void)
{
    test_start();

    CHECK(with_value == 0x1234ABCD);
    CHECK(odd_size == 0x5A);
    CHECK(without_value == 0);
    CHECK(svc_count == 0);

    __asm__ volatile("svc 0");
    CHECK(svc_count == 1);

    /* QEMU's RAM starts out zeroed, which would hide a missing .bss clear.
       Spoil the values and run the startup code a second time. */
    if (SECOND_BOOT != MARKER) {
        SECOND_BOOT = MARKER;
        with_value = 0xDEADDEAD;
        odd_size = 0xFF;
        without_value = 0xBEEFBEEF;
        Reset_Handler();
    }

    test_pass();
}
