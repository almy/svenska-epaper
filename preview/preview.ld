ENTRY(preview)
SECTIONS {
  .text 0x40378000 : { *(.literal*) *(.text*) . = ALIGN(4); }
  .data 0x3fca0000 : { *(.rodata*) *(.data*) . = ALIGN(4); }
  .bss : { *(.bss*) }
}
ASSERT(SIZEOF(.text) < 0x4000 && SIZEOF(.data) + SIZEOF(.bss) < 0x20000, "Oversized RAM preview")
