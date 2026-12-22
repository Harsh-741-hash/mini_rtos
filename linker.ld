/* Memory layout for QEMU's mps2-an385 board (Cortex-M3). */

ENTRY(Reset_Handler)

MEMORY
{
  CODE (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
  RAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 4M
}

/* The stack grows down, so it starts just past the end of RAM. */
_estack = ORIGIN(RAM) + LENGTH(RAM);

/* Main and all interrupt handlers share this stack. Nothing checks it while the
   program runs, but at least the variables must leave this much room for it. */
_main_stack_size = 2K;

SECTIONS
{
  .text :
  {
    /* The CPU reads the vector table from address 0 at reset.
       Nothing calls it, so KEEP stops the linker dropping it. */
    KEEP(*(.isr_vector))
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > CODE

  /* Unwind tables that come with some libgcc helpers, such as 64-bit division. */
  .ARM.exidx :
  {
    *(.ARM.exidx*)
    . = ALIGN(4);
  } > CODE

  /* Used from RAM, but the initial values are stored in CODE.
     The startup code copies them across before main runs. */
  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > CODE

  _sidata = LOADADDR(.data);

  /* No stored values: the startup code clears this range. */
  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM
}

ASSERT(_ebss + _main_stack_size <= _estack, "not enough RAM left for the main stack")
