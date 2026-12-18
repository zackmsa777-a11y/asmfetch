; Win64 library entry point and snapshot interface.
; The exclusive lock spans collection through copying so parallel runspaces
; never observe partial snapshots. No pointers into the DLL are returned.
api AcquireSRWLockExclusive
api ReleaseSRWLockExclusive
api DisableThreadLibraryCalls

.data?
align 8
snapshotLock dq ?                   ; SRWLOCK_INIT is all zeroes

.code
openRoot PROC FRAME
    alloc 38h
    lea rcx, driveRoot
    xor edx, edx                    ; metadata queries only
    mov r8d, 7                      ; share read, write and delete
    xor r9d, r9d
    mov qword ptr [rsp+32], 3       ; OPEN_EXISTING
    mov qword ptr [rsp+40], 02000000h  ; FILE_FLAG_BACKUP_SEMANTICS for directory
    mov qword ptr [rsp+48], 0
    win CreateFileW
    cmp rax, -1
    je done
    mov rootHandle, rax
done:
    release 38h
openRoot ENDP

closeRoot PROC
    mov rcx, rootHandle
    test rcx, rcx
    jz noHandle
    mov rootHandle, 0
    jmp qword ptr [__imp_CloseHandle]
noHandle:
    ret
closeRoot ENDP

DllMain PROC FRAME
    alloc 28h
    cmp edx, 1                      ; process attach
    jne maybeDetach
    win DisableThreadLibraryCalls
    jmp ok
maybeDetach:
    test edx, edx                   ; process detach
    jnz ok
    test r8, r8                     ; process exit frees its own handles
    jnz ok
    call closeRoot
ok:
    mov eax, 1
    release 28h
DllMain ENDP

; unsigned AsmFetchW(flags, wchar_t *output, capacity_in_wchars, columns)
; Returns UTF-16 length excluding the NUL, or zero for an invalid buffer.
; Caller requests color explicitly and is responsible for terminal policy.
AsmFetchW PROC FRAME
    push rdi
    .pushreg rdi
    push rsi
    .pushreg rsi
    alloc 38h
    test rdx, rdx
    jz invalidBuffer
    test r8d, r8d
    jz invalidBuffer
    mov rdi, rdx
    mov [rsp+32], ecx
    mov [rsp+36], r8d
    mov [rsp+40], r9d
    lea rcx, snapshotLock
    win AcquireSRWLockExclusive
    mov [rsp+48], rdi
    mov eax, [rsp+32]
    mov options, eax
    xor ecx, ecx
    mov colored, ecx
    mov showBars, ecx
    mov showLogo, ecx
    test eax, F_VERSION
    jz checkLayout
    lea rdi, outText
    emit versionText
    jmp copyResult
checkLayout:
    test eax, F_PLAIN
    jnz getSnapshot
    test eax, F_COLOR
    setnz cl
    test eax, F_NOCOLOR
    jnz skipColor
    mov colored, ecx
skipColor:
    mov edx, [rsp+40]
    cmp edx, 51
    jb getSnapshot
    mov showBars, 1
    cmp edx, 80
    jb getSnapshot
    test eax, F_NOLOGO
    jnz getSnapshot
    mov showLogo, 1
getSnapshot:
    call collect
    call render
copyResult:
    lea rsi, outText
    sub rdi, rsi
    shr edi, 1
    mov ecx, edi
    mov rdi, [rsp+48]
    cmp ecx, [rsp+36]
    jae tooSmall
    cmp ecx, OUT_CHARS
    jbe copyText
tooSmall:
    xor ecx, ecx
copyText:
    mov [rsp+32], ecx
    rep movsw
    mov word ptr [rdi], 0
    lea rcx, snapshotLock
    win ReleaseSRWLockExclusive
    mov eax, [rsp+32]
    jmp returnResult
invalidBuffer:
    xor eax, eax
returnResult:
    add rsp, 38h
    pop rsi
    pop rdi
    ret
AsmFetchW ENDP
