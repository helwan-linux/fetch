; ---------------------------------------------------------------------------
; helfetch - CPU identification via CPUID        (x86_64, NASM, SysV ABI)
;   void get_cpu_brand_asm(char *buf)   ; buf >= 49 bytes, always NUL-terminated
;   void get_cpu_vendor_asm(char *buf)  ; buf >= 13 bytes, always NUL-terminated
; ---------------------------------------------------------------------------
default rel

section .text
global get_cpu_brand_asm
global get_cpu_vendor_asm

get_cpu_brand_asm:
    push rbx                        ; rbx is callee-saved, cpuid clobbers it
    mov  r8, rdi                    ; keep start of buffer
    mov  eax, 0x80000000            ; highest extended leaf supported?
    cpuid
    cmp  eax, 0x80000004
    jb   .unknown                   ; very old CPU: no brand string
    mov  r9d, 0x80000002
.loop:
    mov  eax, r9d
    cpuid
    mov  [rdi],      eax
    mov  [rdi + 4],  ebx
    mov  [rdi + 8],  ecx
    mov  [rdi + 12], edx
    add  rdi, 16
    inc  r9d
    cmp  r9d, 0x80000004
    jbe  .loop
    mov  byte [rdi], 0              ; the original code forgot this terminator
    jmp  .done
.unknown:
    mov  rax, 'Unknown '
    mov  [r8], rax
    mov  dword [r8 + 8], 'CPU'      ; 'CPU' + implicit 0x00 -> "CPU\0"
.done:
    pop  rbx
    ret

get_cpu_vendor_asm:
    push rbx
    xor  eax, eax
    cpuid                           ; vendor string order: EBX, EDX, ECX
    mov  [rdi],     ebx
    mov  [rdi + 4], edx
    mov  [rdi + 8], ecx
    mov  byte [rdi + 12], 0
    pop  rbx
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
