; ---------------------------------------------------------------------------
; helfetch - time-stamp counter  (x86_64, NASM, SysV ABI)
;   unsigned long long get_clock_cycles_asm(void)
; ---------------------------------------------------------------------------
default rel

section .text
global get_clock_cycles_asm

get_clock_cycles_asm:
    lfence                          ; keep rdtsc from being reordered early
    rdtsc                           ; EDX:EAX = TSC
    shl  rdx, 32
    or   rax, rdx
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
