/* GNU as, Linux x86-64. Native routines use rax, rsi, rdx as arguments
 * and return in rax. r15: cursor, r14: flags, r13/r12: argv iterator and
 * current string, rbx: benchmark counter. The kernel ABI takes arg0 in rdi.
 */
.intel_syntax noprefix
.equ NR_uname, 63
.equ NR_sysinfo, 99
.equ NR_affinity, 204
.equ NR_getuid, 102
.equ NR_statfs, 137
.equ NR_ioctl, 16
.equ NR_exit, 60

.macro addr n, name
    .if \n == 0
        lea rax, [rip+\name]
    .elseif \n == 1
        lea rsi, [rip+\name]
    .else
        lea rdx, [rip+\name]
    .endif
.endm
.macro imm n, value
    .if \n == 0
        mov eax, \value
    .elseif \n == 1
        mov esi, \value
    .else
        mov edx, \value
    .endif
.endm
.macro fetch n, name
    .if \n == 0
        mov rax, [rip+\name]
    .else
        mov rsi, [rip+\name]
    .endif
.endm
.macro keep name
    mov [rip+\name], rax
.endm
.macro sys number
    mov rdi, rax
    mov eax, \number
    syscall
.endm
.macro callf fn
    call \fn
.endm
.macro jump label
    jmp \label
.endm
.macro ifzero label
    test rax, rax
    je \label
.endm
.macro ifnonzero label
    test rax, rax
    jne \label
.endm
.macro jneg label
    test rax, rax
    js \label
.endm
.macro below number, label
    cmp rax, \number
    jb \label
.endm
.macro enable mask
    or r14d, \mask
.endm
.macro flagged mask, label
    test r14d, \mask
    jne \label
.endm
.macro unless mask, label
    test r14d, \mask
    je \label
.endm
.macro startfn
    sub rsp, 8
.endm
.macro endfn
    add rsp, 8
    ret
.endm
.macro nextstr
    mov r12, [r13]
    add r13, 8
    mov rax, r12
.endm
.macro current
    mov rax, r12
.endm
.macro begin_text
    lea r15, [rip+output]
.endm
.macro bench_begin
    mov ebx, 512
.endm
.macro bench_next label
    dec ebx
    jne \label
.endm
.macro bench_mean
    sub rax, [rip+started]
    shr rax, 9
.endm
.macro char value
    mov BYTE PTR [r15], \value
    inc r15
.endm
.macro width
    movzx eax, WORD PTR [rip+winsz+2]
.endm
.macro loadbyte
    movzx eax, BYTE PTR [rax]
.endm

.text
.ifdef BASH_BUILTIN
.include "bash.inc"
.else
.global _start
_start:
    xor r14d, r14d
    lea r13, [rsp+16]
    jmp main
.endif

prefix:
    mov dl, [rsi]
    test dl, dl
    je 2f
    cmp dl, [rax]
    jne 1f
    inc rax
    inc rsi
    jmp prefix
1:  xor eax, eax
2:  ret

lookup:
    mov r8, rax
1:  mov rax, r8
    mov rcx, rsi
2:  mov dl, [rcx]
    test dl, dl
    je 3f
    cmp dl, [rax]
    jne 6f
    inc rcx
    inc rax
    jmp 2b
3:  mov dl, [rax]
    inc rax
    cmp dl, 9
    je 3b
    cmp dl, 32
    je 3b
    cmp dl, 58
    je 4f
    cmp dl, 61
    jne 6f
4:  mov dl, [rax]
    inc rax
    cmp dl, 9
    je 4b
    cmp dl, 32
    je 4b
    cmp dl, 34
    je 5f
    cmp dl, 39
    je 5f
    dec rax
5:  ret
6:  mov dl, [r8]
    inc r8
    test dl, dl
    je 7f
    cmp dl, 10
    jne 6b
    jmp 1b
7:  xor eax, eax
    ret

readfile:
    mov r8, rsi
    mov r9, rdx
    mov rsi, rax
    mov edi, -100
    xor edx, edx
    xor r10d, r10d
    mov eax, 257                      /* openat */
    syscall
    test rax, rax
    js 3f
    mov rdi, rax
1:  mov rsi, r8
    mov rdx, r9
    xor eax, eax                      /* read */
    syscall
    cmp rax, -4
    je 1b
    mov r9, rax
    mov eax, 3                        /* close */
    syscall
    mov rax, r9
    test rax, rax
    jns 4f
3:  xor eax, eax
4:  mov BYTE PTR [r8+rax], 0
    ret

append:
    mov dl, [rax]
    test dl, dl
    je 1f
    mov [r15], dl
    inc rax
    inc r15
    jmp append
1:  ret

/* Copy at most 127 bytes of a variable field. Avoid splitting UTF-8
 * sequences at the bound, and never pass through an escape byte. */
field:
    test rax, rax
    je 9f
    mov r8, r15
    lea r9, [r15+127]
1:  cmp r15, r9
    jae 8f
    mov dl, [rax]
    inc rax
    test dl, dl
    je 8f
    cmp dl, 10
    je 8f
    cmp dl, 32
    jbe 6f
    cmp dl, 127
    je 6f
    cmp dl, 128
    jb 5f
    cmp dl, 194
    jb 4f
    cmp dl, 244
    ja 4f
    /* Reject overlong encodings, C1 controls, surrogates and > U+10FFFF. */
    cmp dl, 194
    je 10f
    cmp dl, 224
    je 10f
    cmp dl, 237
    je 11f
    cmp dl, 240
    je 12f
    cmp dl, 244
    jne 13f
    cmp BYTE PTR [rax], 144
    jae 4f
    jmp 13f
10: cmp BYTE PTR [rax], 160
    jb 4f
    jmp 13f
11: cmp BYTE PTR [rax], 160
    jae 4f
    jmp 13f
12: cmp BYTE PTR [rax], 144
    jb 4f
13:
    mov ecx, 1
    cmp dl, 224
    jb 2f
    inc ecx
    cmp dl, 240
    jb 2f
    inc ecx
2:  lea rdi, [r15+rcx]
    cmp rdi, r9
    jae 8f
    xor esi, esi
3:  mov dil, [rax+rsi]
    and dil, 192
    cmp dil, 128
    jne 4f
    inc esi
    cmp esi, ecx
    jb 3b
    mov [r15], dl
    inc r15
    mov rsi, rax
    mov rdi, r15
    rep movsb
    mov rax, rsi
    mov r15, rdi
    jmp 1b
4:  mov dl, 63
5:  mov [r15], dl
    inc r15
    jmp 1b
6:  cmp r15, r8
    je 1b
    cmp BYTE PTR [r15-1], 32
    je 1b
    mov dl, 32
    jmp 5b
8:  cmp r15, r8
    je 9f
    mov dl, [r15-1]
    cmp dl, 32
    je 7f
    cmp dl, 34
    je 7f
    cmp dl, 39
    jne 9f
7:  dec r15
9:  ret

basename:
    mov rcx, rax
1:  mov dl, [rcx]
    inc rcx
    test dl, dl
    je 2f
    cmp dl, 47
    cmove rax, rcx
    jmp 1b
2:  ret

parse_uint:
    mov rsi, rax
    xor eax, eax
    test rsi, rsi
    je 2f
1:  movzx edx, BYTE PTR [rsi]
    inc rsi
    sub edx, 48
    cmp edx, 9
    ja 2f
    imul rax, rax, 10
    add rax, rdx
    jmp 1b
2:  ret

decimal:
    lea rdi, [rip+digits+24]
    mov ecx, 10
1:  xor edx, edx
    div rcx
    add dl, 48
    dec rdi
    mov [rdi], dl
    test rax, rax
    jne 1b
    mov rax, rdi
    jmp append

split:
    xor edx, edx
    div rsi
    mov [rip+remainder], rdx
    ret

count_threads:
    test rax, rax
    jle 3f
    mov rcx, rax
    lea rdi, [rip+affinity]
    xor eax, eax
1:  mov rdx, [rdi]
    add rdi, 8
    test rdx, rdx
    je 2f
4:  inc eax
    lea r8, [rdx-1]
    and rdx, r8
    jne 4b
2:  sub rcx, 8
    jg 1b
    ret
3:  xor eax, eax
    ret

disk_sizes:
    mov rcx, [rip+fsinfo+72]          /* f_frsize or f_bsize */
    test rcx, rcx
    jne 1f
    mov rcx, [rip+fsinfo+8]
1:
    mov rax, [rip+fsinfo+16]
    mov rsi, [rip+fsinfo+24]
    imul rax, rcx
    imul rsi, rcx
    shr rax, 10
    shr rsi, 10
    mov [rip+disk_total], rax
    mov [rip+disk_free], rsi
    ret

usage:
    mov [rip+capacity], rax
    mov rcx, rax
    sub rax, rsi
    jnc 1f
    xor eax, eax
1:  mov [rip+used], rax
    imul rax, rax, 100
    mov rsi, rcx
    shr rsi, 1
    add rax, rsi
    xor edx, edx
    div rcx
    mov [rip+percent], rax
    ret

tenths:
    imul rax, rax, 10
    add rax, 524288
    shr rax, 20
    mov esi, 10
    jmp split

meter_count:
    imul eax, eax, 12
    add eax, 50
    xor edx, edx
    mov ecx, 100
    div ecx
    ret
meter:
    test eax, eax
    je 2f
    mov dx, [rsi]
    mov cl, [rsi+2]
1:  mov [r15], dx
    mov [r15+2], cl
    add r15, 3
    dec eax
    jne 1b
2:  ret
empty_cells:
    neg rax
    add rax, 12
    ret

now:
    mov edi, 1                        /* CLOCK_MONOTONIC */
    lea rsi, [rip+ts]
    mov eax, 228
    syscall
    imul rax, QWORD PTR [rip+ts], 1000000000
    add rax, [rip+ts+8]
    ret

flush:
    mov rdi, rax
    lea rsi, [rip+output]
    mov rdx, r15
    sub rdx, rsi
1:  mov eax, 1
    syscall
    cmp rax, -4
    je 1b
    test rax, rax
    jle 2f
    add rsi, rax
    sub rdx, rax
    jne 1b
    xor eax, eax
    ret
2:  mov eax, 1
    ret

.include "main.inc"
