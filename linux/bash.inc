/* Bash calls the builtin with a WORD_LIST and expects an int status.
 * Keep Bash's callee-saved registers and restore them on every exit path.
 * The collector and renderer are the same ones used by the executable. */
.section .rodata
builtin_name:  .asciz "asmfetch"
builtin_usage: .asciz "asmfetch [options]"
builtin_doc:   .asciz "Print a live system report. Use asmfetch --help for options."
user_var:      .asciz "USER"
logname_var:   .asciz "LOGNAME"
shell_var:     .asciz "SHELL"
no_color_var:  .asciz "NO_COLOR"

.section .data.rel.ro,"aw",%progbits
.balign 8
builtin_docs: .quad builtin_doc, 0

/* Bash looks up this descriptor by name in the shared object. */
.data
.balign 8
.global asmfetch_struct
.type asmfetch_struct,%object
asmfetch_struct:
    .quad builtin_name, builtin_entry
    .long 1, 0                       /* BUILTIN_ENABLED and alignment */
    .quad builtin_docs, builtin_usage, 0
.size asmfetch_struct, . - asmfetch_struct

.text
.ifdef ARM64
builtin_entry:
    hint #34                         // BTI c on CPUs that implement it
    stp x24, x25, [sp, #-48]!
    stp x26, x27, [sp, #16]
    stp x28, x30, [sp, #32]
    mov x26, #0
    mov x27, x0
    b main
finish:
    ldp x28, x30, [sp, #32]
    ldp x26, x27, [sp, #16]
    ldp x24, x25, [sp], #48
    ret

.macro nextarg
    mov x0, x27
    cbz x0, .Ldone\@
    ldp x27, x25, [x0]              // list->next, list->word
    ldr x25, [x25]                   // word->word
    mov x0, x25
.Ldone\@:
.endm
.macro shellvar name
    adr x0, \name
    bl get_string_value
.endm
.else
builtin_entry:
    endbr64
    push rbx
    push r12
    push r13
    push r14
    push r15
    xor r14d, r14d
    mov r13, rdi
    jmp main
finish:
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret

.macro nextarg
    mov rax, r13
    test rax, rax
    je .Ldone\@
    mov r13, [rax]                   /* list->next */
    mov r12, [rax+8]                 /* list->word */
    mov r12, [r12]                   /* word->word */
    mov rax, r12
.Ldone\@:
.endm
.macro shellvar name
    lea rdi, [rip+\name]
    call get_string_value@PLT
.endm
.endif
