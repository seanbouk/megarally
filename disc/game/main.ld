OUTPUT_FORMAT("elf32-m68k")
ENTRY(_start)
SECTIONS
{
    . = 0xFFFF8000;
    .text : { *(.text.start) *(.text*) *(.rodata*) }
    .data : { *(.data*) }
    . = ALIGN(4);
    __bss_start = .;
    .bss  : { *(.bss*) *(COMMON) }
    . = ALIGN(4);
    __bss_end = .;
    ASSERT(__bss_end < 0xFFFFF800, "main program too big for work RAM")
}
