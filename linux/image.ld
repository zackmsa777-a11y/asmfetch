/* A static, position-independent image. All addresses are PC-relative.
 * A separate zero-fill segment keeps the writable pages out of the file,
 * even when the target uses 64 KiB pages. */
ENTRY(_start)
PHDRS
{
    code  PT_LOAD FILEHDR PHDRS FLAGS(5);
    data  PT_LOAD FLAGS(6);
    stack PT_GNU_STACK FLAGS(6);
}
SECTIONS
{
    . = SIZEOF_HEADERS;
    .text : { *(.text .text.*) } :code
    .rodata : { *(.rodata .rodata.*) } :code
    . = ALIGN(CONSTANT(MAXPAGESIZE));
    .bss (NOLOAD) : { *(.bss .bss.* COMMON) } :data
    /DISCARD/ : { *(.dynamic .dynsym .dynstr .hash .gnu.hash .note.* .comment) }
}
