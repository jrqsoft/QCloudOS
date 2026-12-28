ENTRY(qcos_entry)

PHDRS
{
    text PT_LOAD FLAGS(5); /* R | X */
}

SECTIONS
{
    . = 0x0;

    .text : ALIGN(16) {
        *(.text.entry)
        *(.text .text.*)
        . = ALIGN(8);
        *(.rodata .rodata.*)
    } :text

    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
        *(.gnu.hash)
        *(.hash)
        *(.dynsym)
        *(.dynstr)
        *(.got*)
        *(.plt*)
        *(.rela*)
    }
}
