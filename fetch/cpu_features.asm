; ---------------------------------------------------------------------------
; helfetch - CPU feature flags                    (x86_64, NASM, SysV ABI)
;   void get_cpu_features_asm(char *out)   ; out >= 128 bytes
;   Writes e.g. "SSE4.2, AES, AVX, AVX2, SHA, VT-x".  Table driven: to add a
;   feature just add one FEAT line below.
;
;   Register slots collected on the stack:
;     0 = CPUID.1:ECX   1 = CPUID.1:EDX   2 = CPUID.7.0:EBX
;     3 = CPUID.7.0:ECX 4 = CPUID.80000001h:ECX
; ---------------------------------------------------------------------------
default rel

section .text
global get_cpu_features_asm

get_cpu_features_asm:
    push rbx
    push r12
    sub  rsp, 32
    mov  r11, rdi                   ; start of output (to know "is first item")
    mov  r12, rdi                   ; write cursor
    mov  byte [rdi], 0

    xor  eax, eax                   ; clear the 5 register slots
    mov  [rsp],      rax
    mov  [rsp + 8],  rax
    mov  [rsp + 16], rax
    mov  [rsp + 24], rax

    xor  eax, eax                   ; leaf 0 -> highest basic leaf
    cpuid
    mov  r8d, eax
    cmp  r8d, 1
    jb   .ext
    mov  eax, 1
    cpuid
    mov  [rsp],     ecx
    mov  [rsp + 4], edx
    cmp  r8d, 7
    jb   .ext
    mov  eax, 7
    xor  ecx, ecx
    cpuid
    mov  [rsp + 8],  ebx
    mov  [rsp + 12], ecx

.ext:
    mov  eax, 0x80000000
    cpuid
    cmp  eax, 0x80000001
    jb   .scan
    mov  eax, 0x80000001
    cpuid
    mov  [rsp + 16], ecx

.scan:
    lea  rsi, [feature_table]
.next:
    movzx eax, byte [rsi]           ; register slot index
    cmp  eax, 0xFF                  ; end marker
    je   .finish
    movzx ecx, byte [rsi + 1]       ; bit number
    mov  edx, [rsp + rax * 4]
    bt   edx, ecx
    lea  rsi, [rsi + 2]             ; -> feature name
    jnc  .skip

    cmp  r12, r11                   ; first entry? no separator
    je   .copy
    mov  byte [r12],     ','
    mov  byte [r12 + 1], ' '
    add  r12, 2
.copy:
    mov  al, [rsi]
    test al, al
    jz   .copied
    mov  [r12], al
    inc  r12
    inc  rsi
    jmp  .copy
.copied:
    inc  rsi                        ; skip the name's NUL
    jmp  .next

.skip:
    cmp  byte [rsi], 0
    je   .skipped
    inc  rsi
    jmp  .skip
.skipped:
    inc  rsi
    jmp  .next

.finish:
    mov  byte [r12], 0
    add  rsp, 32
    pop  r12
    pop  rbx
    ret

section .rodata
%macro FEAT 3                       ; slot, bit, name
    db %1, %2, %3, 0
%endmacro

feature_table:
    FEAT 0, 12, "FMA"
    FEAT 0, 20, "SSE4.2"
    FEAT 0, 25, "AES"
    FEAT 0, 28, "AVX"
    FEAT 0, 30, "RDRAND"
    FEAT 2,  5, "AVX2"
    FEAT 2,  8, "BMI2"
    FEAT 2, 16, "AVX512"
    FEAT 2, 29, "SHA"
    FEAT 0,  5, "VT-x"
    FEAT 4,  2, "AMD-V"
    db 0xFF

section .note.GNU-stack noalloc noexec nowrite progbits
