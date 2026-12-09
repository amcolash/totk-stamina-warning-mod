OUTPUT_FORMAT(elf64-littleaarch64)
OUTPUT_ARCH(aarch64)
ENTRY(__module_start)

PHDRS
{
  text PT_LOAD FLAGS(5);
  rodata PT_LOAD FLAGS(4);
  data PT_LOAD FLAGS(6);
  dynamic PT_DYNAMIC;
}

SECTIONS
{
  PROVIDE_HIDDEN(__start__ = 0x0);
  . = __start__;

  .text : {
    KEEP (*(.text.crt0))
    *(.text .text.*)
  } :text

  .plt : { *(.plt .plt.*) } :text

  . = ALIGN(0x1000);

  .rodata : {
    KEEP (*(.rodata.mod0))
    *(.rodata .rodata.*)
  } :rodata

  .hash     : { *(.hash) } :rodata
  .gnu.hash : { *(.gnu.hash) } :rodata
  .dynsym   : { *(.dynsym .dynsym.*) } :rodata
  .dynstr   : { *(.dynstr .dynstr.*) } :rodata
  .rela.dyn : { *(.rela.dyn) } :rodata
  .rela.plt : { *(.rela.plt) } :rodata

  .eh_frame_hdr : {
    HIDDEN(__eh_frame_hdr_start__ = .);
    *(.eh_frame_hdr)
    HIDDEN(__eh_frame_hdr_end__ = .);
  } :rodata
  .eh_frame : { KEEP (*(.eh_frame)) } :rodata

  . = ALIGN(0x1000);

  .data : {
    *(.data .data.*)
    *(.data.rel.ro .data.rel.ro.*)
  } :data

  .got : { *(.got.plt) *(.got) } :data

  .dynamic : {
    HIDDEN(__dynamic_start__ = .);
    *(.dynamic)
  } :data :dynamic

  . = ALIGN(8);
  __bss_start__ = .;
  .bss : {
    *(.bss .bss.*)
    *(COMMON)
  } :data
  . = ALIGN(8);
  __bss_end__ = .;

  /DISCARD/ : {
    *(.comment)
    *(.note*)
    *(.ARM.*)
  }
}
