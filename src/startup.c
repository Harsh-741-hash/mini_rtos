/* Vector table and reset code for the Cortex-M3 on mps2-an385. */

#include <stdint.h>

/* Addresses set by linker.ld. Only the addresses matter, not the contents. */
extern uint32_t _estack[];
extern uint32_t _sidata[];
extern uint32_t _sdata[];
extern uint32_t _edata[];
extern uint32_t _sbss[];
extern uint32_t _ebss[];

int main(void);

void Reset_Handler(void)
{
    const uint32_t *src = _sidata;

    /* Give initialised globals their starting values. */
    for (uint32_t *dst = _sdata; dst < _edata; dst++) {
        *dst = *src++;
    }

    /* C expects globals without a starting value to be zero. */
    for (uint32_t *dst = _sbss; dst < _ebss; dst++) {
        *dst = 0;
    }

    main();

    /* There is nothing to return to. */
    for (;;) {
    }
}

/* Any exception without its own handler stops here, where a debugger can
   find it, instead of running off into random memory. */
void Default_Handler(void)
{
    for (;;) {
    }
}

/* Weak: defining a function with the same name elsewhere replaces these. */
#define DEFAULT_HANDLER __attribute__((weak, alias("Default_Handler")))

void NMI_Handler(void) DEFAULT_HANDLER;
void HardFault_Handler(void) DEFAULT_HANDLER;
void MemManage_Handler(void) DEFAULT_HANDLER;
void BusFault_Handler(void) DEFAULT_HANDLER;
void UsageFault_Handler(void) DEFAULT_HANDLER;
void SVC_Handler(void) DEFAULT_HANDLER;
void DebugMon_Handler(void) DEFAULT_HANDLER;
void PendSV_Handler(void) DEFAULT_HANDLER;
void SysTick_Handler(void) DEFAULT_HANDLER;
void UART0_RX_Handler(void) DEFAULT_HANDLER;
void UART0_TX_Handler(void) DEFAULT_HANDLER;
void UART1_TX_Handler(void) DEFAULT_HANDLER;
void TIMER0_Handler(void) DEFAULT_HANDLER;

typedef void (*handler_t)(void);

#define SYSTEM_VECTORS 16
#define BOARD_IRQS     32

/* The position of each entry is fixed by the processor. */
__attribute__((section(".isr_vector"), used))
static const handler_t vector_table[SYSTEM_VECTORS + BOARD_IRQS] = {
    [0]  = (handler_t)_estack, /* starting stack pointer, not a function */
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    /* 7 to 10 are reserved */
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    /* 13 is reserved */
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,

    /* Board interrupts */
    [SYSTEM_VECTORS + 0] = UART0_RX_Handler,
    [SYSTEM_VECTORS + 1] = UART0_TX_Handler,
    [SYSTEM_VECTORS + 2] = Default_Handler,
    [SYSTEM_VECTORS + 3] = UART1_TX_Handler,
    [SYSTEM_VECTORS + 4 ... SYSTEM_VECTORS + 7] = Default_Handler,
    [SYSTEM_VECTORS + 8] = TIMER0_Handler,
    [SYSTEM_VECTORS + 9 ... SYSTEM_VECTORS + BOARD_IRQS - 1] = Default_Handler,
};
