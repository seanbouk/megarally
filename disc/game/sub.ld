OUTPUT_FORMAT("elf32-m68k")
ENTRY(_start)
SECTIONS
{
    . = 0x10000;
    .text : { *(.text.start) *(.text*) *(.rodata*) }
    .data : { *(.data*) }
    . = ALIGN(4);
    __bss_start = .;
    .player : { __player = .; *(.player) . = ALIGN(4); __player_end = .; }
    ASSERT(__player_end - __player <= 128, "player too big for swap()")
    .bss  : { *(.bss*) *(COMMON) }
    . = ALIGN(4);
    __bss_end = .;
}
