; asmfetch | Windows x86-64 | MASM
; One shared assembly core. Define INPROC for the PowerShell library.
; The private text routines use RDI as a moving UTF-16 output cursor.
option casemap:none

api macro fn
    EXTERN __imp_&fn:QWORD
endm
win macro fn
    call QWORD PTR [__imp_&fn]
endm
alloc macro amount
    sub rsp, amount
    .allocstack amount
    .endprolog
endm
release macro amount
    add rsp, amount
    ret
endm
; ASCII source literals for the wide Win32 interfaces.
wide macro id, value
    align 2                             ; registry paths must be WCHAR-aligned
    id LABEL WORD
    FORC c, <value>
        dw '&c'
    ENDM
    dw 0
endm
emit macro id
    lea rdx, id
    call appendAscii
endm
glyph macro codepoint
    mov ax, codepoint
    stosw
endm

api GetEnvironmentVariableW
ifndef INPROC
api GetCommandLineW
api GetStdHandle
api GetConsoleMode
api SetConsoleMode
api GetConsoleScreenBufferInfo
api WriteConsoleW
api WideCharToMultiByte
api WriteFile
api QueryPerformanceCounter
api QueryPerformanceFrequency
api ExitProcess
endif

F_FAST     EQU 1
F_PLAIN    EQU 2
F_NOLOGO   EQU 4
F_NOCOLOR  EQU 8
F_COLOR    EQU 16
F_BENCH    EQU 32
F_HELP     EQU 64
F_VERSION  EQU 128
F_REFRESH  EQU 256
SAMPLES    EQU 512
OUT_CHARS  EQU 8192

.const
versionText db 'asmfetch 1.3.0  /  Windows x64',13,10,0
ifndef INPROC
optionTable db '--fast',0,F_FAST, '-f',0,F_FAST
            db '--plain',0,F_PLAIN, '-p',0,F_PLAIN
            db '--no-logo',0,F_NOLOGO, '--no-color',0,F_NOCOLOR
            db '--color',0,F_COLOR, '--bench',0,F_BENCH
            db '--help',0,F_HELP, '-h',0,F_HELP, '/?',0,F_HELP
            db '--version',0,F_VERSION, '-v',0,F_VERSION, 0
wide noColorName, <NO_COLOR>
helpText db 13,10,'Usage  asmfetch [options]',13,10,13,10
         db '  -f, --fast      Essential fields only',13,10
         db '  -p, --plain     Text only (default in pipes)',13,10
         db '      --no-logo   Hide the Windows mark',13,10
         db '      --no-color  Disable ANSI colors',13,10
         db '      --color     Force styling, even in pipes',13,10
         db '      --bench     Time 512 fresh snapshots and renders',13,10
         db '  -v, --version   Print the version',13,10
         db '  -h, --help      Show this help',13,10,0
badOption db 'asmfetch: invalid option. Try asmfetch --help.',13,10,0
benchFull db 'asmfetch  full  ',0
benchFast db 'asmfetch  fast  ',0
benchUnit db ' ns/run  (mean of 512, collect + format, excludes launch and output)',13,10,0
endif

.data?
align 8
options     dd ?
colored     dd ?
showLogo    dd ?
showBars    dd ?
ifndef INPROC
stdout      dq ?
counterHz   dq ?
beginTick   dq ?
endTick     dq ?
oldMode     dd ?
isTty       dd ?
restoreMode dd ?
statusCode  dd ?
remaining   dd ?
written     dd ?
screenInfo  db 24 dup(?)
argText     db 32 dup(?)
endif
align 16
; Bounds are fixed by the source fields, never by the length of a command line.
; At most 4 GPU names, 2 identity strings and 4 registry fields of <=127 chars.
outText     dw OUT_CHARS dup(?)
ifndef INPROC
UTF8_SIZE   EQU OUT_CHARS * 3

.code
; Parse only the fixed, ASCII switches. The executable path may contain quoted
; spaces. Ignore paired quotes in options, reject overlong or unknown options.
readOptions PROC
    mov r8, rax
    xor r9d, r9d
    xor r10d, r10d
exeLoop:
    movzx eax, word ptr [r8]
    test eax, eax
    jz optDone
    add r8, 2
    cmp eax, '"'
    jne exeChar
    xor r10d, 1
    jmp exeLoop
exeChar:
    cmp eax, 32
    ja exeLoop
    test r10d, r10d
    jnz exeLoop
optNext:
    movzx eax, word ptr [r8]
    test eax, eax
    jz optDone
    cmp eax, 32
    ja optStart
    add r8, 2
    jmp optNext
optStart:
    lea rdx, argText
    xor ecx, ecx
    xor r10d, r10d
optScan:
    movzx eax, word ptr [r8]
    test eax, eax
    jz optEnd
    cmp eax, 32
    jbe optEnd
    add r8, 2
    cmp eax, '"'
    jne optChar
    xor r10d, 1
    jmp optScan
optChar:
    cmp ecx, (SIZEOF argText)-1
    jae invalid
    cmp eax, 127
    ja invalid
    mov byte ptr [rdx+rcx], al
    inc ecx
    jmp optScan
optEnd:
    test r10d, r10d
    jnz invalid
    mov byte ptr [rdx+rcx], 0
    lea r11, optionTable
tryOption:
    xor ecx, ecx
compareChar:
    mov al, [r11]
    inc r11
    cmp al, [rdx+rcx]
    jne skipOption
    inc ecx
    test al, al
    jnz compareChar
    or r9b, [r11]
    jmp optNext
skipOption:
    test al, al
    jz skipFlag
    mov al, [r11]
    inc r11
    jmp skipOption
skipFlag:
    inc r11
    cmp byte ptr [r11], 0
    jne tryOption
invalid:
    mov eax, -1
    ret
optDone:
    mov eax, r9d
    ret
readOptions ENDP

; Only change a console mode when VT is needed. Restore it after flushing.
setupOutput PROC FRAME
    alloc 28h
    mov ecx, -11                        ; STD_OUTPUT_HANDLE
    cmp statusCode, 0
    je getHandle
    dec ecx                             ; STD_ERROR_HANDLE
getHandle:
    win GetStdHandle
    mov stdout, rax
    mov rcx, rax
    lea rdx, oldMode
    win GetConsoleMode
    mov isTty, eax
    test options, F_HELP or F_VERSION or F_PLAIN
    jnz configured
    cmp statusCode, 0
    jne configured
    test eax, eax
    jnz terminal
    test options, F_COLOR
    jnz richPipe
    or options, F_PLAIN
    jmp configured
richPipe:
    mov showBars, 1
    jmp maybeLogo
terminal:
    mov rcx, stdout
    lea rdx, screenInfo
    win GetConsoleScreenBufferInfo
    test eax, eax
    jz defaultWidth
    movsx eax, word ptr [screenInfo+14] ; srWindow.Right - Left + 1
    movsx ecx, word ptr [screenInfo+10]
    sub eax, ecx
    inc eax
    cmp eax, 51
    jb maybeColor
    mov showBars, 1
    cmp eax, 80
    jb maybeColor
defaultWidth:
    mov showBars, 1
maybeLogo:
    test options, F_NOLOGO
    jnz maybeColor
    mov showLogo, 1
maybeColor:
    test options, F_NOCOLOR
    jnz configured
    test options, F_COLOR
    jnz enableColor
    lea rcx, noColorName
    xor edx, edx
    xor r8d, r8d
    win GetEnvironmentVariableW
    cmp eax, 1                          ; required length includes the NUL
    ja configured
enableColor:
    cmp isTty, 0
    je hasVT
    mov edx, oldMode
    mov eax, edx
    or edx, 5                           ; PROCESSED_OUTPUT | VT_PROCESSING
    cmp edx, eax
    je hasVT
    mov rcx, stdout
    win SetConsoleMode
    test eax, eax
    jz configured
    mov restoreMode, 1
hasVT:
    mov colored, 1
configured:
    release 28h
setupOutput ENDP

; Console writes use UTF-16. Pipes and files receive BOM-free UTF-8. Normal
; output takes one write, with retries only if a sink accepts a partial write.
flushOutput PROC FRAME
    alloc 48h
    lea rdx, outText
    sub rdi, rdx
    shr edi, 1
    cmp edi, OUT_CHARS
    ja writeError
    cmp isTty, 0
    jne outputLoop
    mov r8, rdx
    mov r9d, edi
    mov ecx, 65001
    xor edx, edx
    lea rax, outBytes
    mov [rsp+32], rax
    mov qword ptr [rsp+40], UTF8_SIZE
    mov qword ptr [rsp+48], 0
    mov qword ptr [rsp+56], 0
    win WideCharToMultiByte
    test eax, eax
    jz writeError
    mov edi, eax
    lea rdx, outBytes
outputLoop:
    mov qword ptr [rsp+32], 0
    mov [rsp+40], rdx
    mov rcx, stdout
    mov r8d, edi
    lea r9, written
    cmp isTty, 0
    je toFile
    win WriteConsoleW
    jmp checkWrite
toFile:
    win WriteFile
checkWrite:
    test eax, eax
    jz writeError
    mov eax, written
    test eax, eax
    jz writeError
    sub edi, eax
    jz finished
    jb writeError
    mov rdx, [rsp+40]
    add rdx, rax
    cmp isTty, 0
    je outputLoop
    add rdx, rax
    jmp outputLoop
writeError:
    mov statusCode, 1
finished:
    release 48h
flushOutput ENDP

benchmark PROC FRAME
    alloc 28h
    lea rcx, counterHz
    win QueryPerformanceFrequency
    call collect
    call render
    mov remaining, SAMPLES
    lea rcx, beginTick
    win QueryPerformanceCounter
timedLoop:
    call collect
    call render
    dec remaining
    jnz timedLoop
    lea rcx, endTick
    win QueryPerformanceCounter
    lea rdi, outText
    lea rdx, benchFull
    test options, F_FAST
    jz benchName
    lea rdx, benchFast
benchName:
    call appendAscii
    mov rax, endTick
    sub rax, beginTick
    mov ecx, 1000000000
    mul rcx
    imul rcx, counterHz, SAMPLES
    div rcx
    call decimal
    emit benchUnit
    release 28h
benchmark ENDP

start PROC FRAME
    alloc 28h
    win GetCommandLineW
    call readOptions
    cmp eax, -1
    jne haveOptions
    mov statusCode, 2
    mov eax, F_PLAIN
haveOptions:
    mov options, eax
    call setupOutput
    lea rdi, outText
    cmp statusCode, 0
    je dispatch
    emit badOption
    jmp flush
dispatch:
    test options, F_HELP or F_VERSION
    jz fetch
    emit versionText
    test options, F_HELP
    jz flush
    emit helpText
    jmp flush
fetch:
    test options, F_BENCH
    jz normal
    call benchmark
    jmp flush
normal:
    call collect
    call render
flush:
    call flushOutput
    cmp restoreMode, 0
    je finish
    mov rcx, stdout
    mov edx, oldMode
    win SetConsoleMode
finish:
    mov ecx, statusCode
    win ExitProcess
    int 3
start ENDP
endif

include snapshot.inc
include display.inc
ifdef INPROC
include session.inc
endif
END
