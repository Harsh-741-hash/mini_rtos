/* Globals must be correct in main, and an exception must reach our handler. */

#include "test.h"

#include <stdint.h>

void Reset_Handler(void);

static volatile uint32_t with_value = 0x1234ABCD;
static volatile uint8_t odd_size = 0x5A;
static volatile uint32_t without_value;
static volatile uint32_t nmi_count;

/* Far from .data, .bss and the stack, so startup never touches it. */
#define SECOND_BOOT (*(volatile uint32_t *)0x20200000u)
#define MARKER      0x55AA55AAu

#define SCB_ICSR    (*(volatile uint32_t *)0xE000ED04u)
#define NMIPENDSET  (1u << 31)

/* NMI, because the kernel uses SVC and PendSV itself. */
void NMI_Handler(void)
{
    nmi_count++;
}

int main(void)
{
    test_start();

    CHECK(with_value == 0x1234ABCD);
    CHECK(odd_size == 0x5A);
    CHECK(without_value == 0);
    CHECK(nmi_count == 0);

    SCB_ICSR = NMIPENDSET;
    __asm__ volatile("dsb\n isb");
    CHECK(nmi_count == 1);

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
