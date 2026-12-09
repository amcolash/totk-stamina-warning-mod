.section ".text.crt0","ax",%progbits

.global __module_start
__module_start:
    b __module_entry
    .word __nx_mod0 - __module_start

    .align 4
    .ascii "StaminaWarning\0\0"

__module_entry:
    ret

.section ".rodata.mod0","a",%progbits
.align 2
__nx_mod0:
    .ascii "MOD0"
    .word  __dynamic_start__        - __nx_mod0
    .word  __bss_start__            - __nx_mod0
    .word  __bss_end__              - __nx_mod0
    .word  __eh_frame_hdr_start__   - __nx_mod0
    .word  __eh_frame_hdr_end__     - __nx_mod0
    .word  exl_nx_module_runtime    - __nx_mod0

.section ".bss.module_runtime","aw",%nobits
.align 3
.hidden exl_nx_module_runtime
exl_nx_module_runtime:
    .space 0x200
