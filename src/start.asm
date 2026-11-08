; ============================================================================
; init-service entry point - flat binary at 0x400000
; ============================================================================

bits 64
global _start
extern main

section .text
_start:
    cld

    ; Keep the user stack pointer supplied by the kernel.
    call main

.hang:
    cli
    hlt
    jmp .hang
