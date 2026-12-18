; Formatting. Internal writers advance RDI. The leaf appenders never touch
; R10 or R11. No locale, CRT or heap is needed for text or arithmetic.
.const
lineEnd     db 13,10,0
systemLabel db 'OS        ',0
kernelLabel db 'Kernel    ',0
modelLabel  db 'Host      ',0
timeLabel   db 'Uptime    ',0
cpuLabel    db 'CPU       ',0
coreLabel   db 'Cores     ',0
gpuLabel    db 'GPU       ',0
ramLabel    db 'Memory    ',0
diskLabel   db 'Disk ',0
powerLabel  db 'Battery   ',0
osGeneric   db 'Windows',0
osClient10  db 'Windows 10',0
osClient11  db 'Windows 11',0
archId      db ' x64',0
ntText      db 'NT ',0
coreSuffix  db ' physical / ',0
threadText  db ' logical',0
ratioText   db ' / ',0
unitText    db ' GiB',0
plugged     db '  AC power',0
charging    db '  charging',0
unplugged   db '  discharging',0
pad2        db '  ',0
pad3        db '   ',0
resetInk    db 27,'[0m',0
inkLabel    db 27,'[38;2;107;195;255m',0
inkUser     db 27,'[1;38;2;100;232;211m',0
inkMachine  db 27,'[1;38;2;148;166;255m',0
inkMuted    db 27,'[38;2;118;138;164m',0
inkUsed     db 27,'[38;2;084;215;201m',0
inkWarn     db 27,'[38;2;255;179;100m',0
inkFree     db 27,'[38;2;071;085;112m',0

; Shaded four-pane mark. Each entry is exactly 22 cells or 14 in fast mode.
; # is a full block. _ and ^ are lower and upper half blocks.
largeLogo   db '                ___###'
            db '          ___#########'
            db '___#####  ############'
            db '########  ############'
            db '########  ############'
            db '                      '
            db '########  ############'
            db '########  ############'
            db '^^^#####  ############'
            db '          ^^^#########'
            db '                ^^^###'
largeEnd    LABEL BYTE
smallLogo   db '        __####'
            db '__####  ######'
            db '######  ######'
            db '              '
            db '######  ######'
            db '^^####  ######'
            db '        ^^####'
smallEnd    LABEL BYTE
.errnz (largeEnd - largeLogo - 22*11)
.errnz (smallEnd - smallLogo - 14*7)
; Fixed-width truecolor sequences, from seafoam to violet.
ramp        db 27,'[38;2;117;246;216m',0
            db 27,'[38;2;098;235;224m',0
            db 27,'[38;2;084;221;234m',0
            db 27,'[38;2;076;203;246m',0
            db 27,'[38;2;077;187;255m',0
            db 27,'[38;2;082;171;255m',0
            db 27,'[38;2;096;156;255m',0
            db 27,'[38;2;112;144;252m',0
            db 27,'[38;2;130;135;249m',0
            db 27,'[38;2;152;131;248m',0
            db 27,'[38;2;177;134;251m',0
rampEnd     LABEL BYTE
.errnz (rampEnd - ramp - 20*11)
; Indexed by the low three bits of space, #, ^ and _. Also provides the
; final 7 readable bytes of padding for the trusted literal loader.
blockTable  dw 20h,0,0,2588h,0,0,2580h,2584h

.data?
rowIndex    dd ?
gpuRow      dd ?
barPercent  dd ?
barUsed     dq ?
barTotal    dq ?
displayDays dd ?
displayHour dd ?
displayMin  dd ?
displaySec  dd ?

.code
ink macro id
    LOCAL skip
    cmp colored, 0
    je skip
    emit id
skip:
endm
field macro id
    lea rdx, id
    call appendField
endm
row macro id
    lea rcx, id
    call labeledRow
endm

; Widen eight bytes at once using baseline x64 SSE2. Only fixed literals
; from .const reach this routine. MOVQ supplies zeroes in the high half,
; so the first zero is always at index 0..8. The final partial store
; advances the cursor only to the actual end and never goes to the sink.
appendAscii PROC
    pxor xmm1, xmm1
literalLoop:
    movq xmm0, qword ptr [rdx]
    movdqa xmm2, xmm0
    pcmpeqb xmm2, xmm1
    punpcklbw xmm0, xmm1
    pmovmskb eax, xmm2
    movdqu xmmword ptr [rdi], xmm0
    bsf eax, eax
    add rdx, 8
    lea rdi, [rdi+rax*2]
    cmp eax, 8
    je literalLoop
    ret
appendAscii ENDP

; Trim padding and collapse whitespace. Prevent untrusted control characters
; in environment variables, firmware strings or CPU names from reaching VT.
appendBrand PROC
    lea rdx, cpuBrand
    mov r8d, 1
    jmp appendClean
appendBrand ENDP
appendField PROC
    mov r8d, 2
appendField ENDP
appendClean PROC
    mov r9, rdi
    xor ecx, ecx
fieldLoop:
    cmp r8d, 1
    jne wideChar
    movzx eax, byte ptr [rdx]
    jmp gotChar
wideChar:
    movzx eax, word ptr [rdx]
gotChar:
    add rdx, r8
    test eax, eax
    jz fieldDone
    cmp eax, 32
    jbe whitespace
    cmp eax, 127
    jb printable
    cmp eax, 159
    jbe whitespace
printable:
    test ecx, ecx
    jz storeChar
    mov word ptr [rdi], ' '
    add rdi, 2
    xor ecx, ecx
storeChar:
    stosw
    jmp fieldLoop
whitespace:
    cmp rdi, r9
    setne cl
    jmp fieldLoop
fieldDone:
    ret
appendClean ENDP

; Unsigned 64-bit decimal conversion. Use the Win64 home area for up to
; twenty reversed digits. High64(n * 0xcccc...cd) >> 3 gives floor(n / 10).
decimal PROC
    cmp rax, 10
    jae severalDigits
    add eax, '0'
    stosw
    ret
severalDigits:
    lea rcx, [rsp+32]
    mov r8, 0CCCCCCCCCCCCCCCDh
splitDigit:
    mov r9, rax
    mul r8
    shr rdx, 3
    lea rax, [rdx+rdx*4]
    add rax, rax
    sub r9, rax
    add r9b, '0'
    dec rcx
    mov [rcx], r9b
    mov rax, rdx
    test rax, rax
    jnz splitDigit
    lea r8, [rsp+32]
writeDigit:
    movzx eax, byte ptr [rcx]
    inc rcx
    stosw
    cmp rcx, r8
    jb writeDigit
    ret
decimal ENDP

; One row of the left column. Calls without a visible mark add no indentation.
startRow PROC FRAME
    alloc 28h
    cmp rowIndex, 0
    je firstRow
    emit lineEnd
firstRow:
    mov r10d, rowIndex
    inc rowIndex
    cmp showLogo, 0
    je rowDone
    emit pad2
    mov r11d, 22
    test options, F_FAST
    jnz shortMark
    cmp r10d, 11
    jae blankMark
    imul eax, r10d, 22
    lea r8, largeLogo
    add r8, rax
    jmp logoInk
shortMark:
    mov r11d, 14
    cmp r10d, 7
    jae blankMark
    imul eax, r10d, 14
    lea r8, smallLogo
    add r8, rax
    lea r10d, [r10+r10*2]
    shr r10d, 1
logoInk:
    cmp colored, 0
    je paintMark
    imul eax, r10d, 20
    lea rdx, ramp
    add rdx, rax
    call appendAscii
paintMark:
    mov ecx, r11d
    lea r9, blockTable
logoCell:
    movzx eax, byte ptr [r8]
    inc r8
    and eax, 7
    mov ax, [r9+rax*2]
    stosw
    dec ecx
    jnz logoCell
    ink resetInk
    jmp logoPad
blankMark:
    mov ecx, r11d
    mov ax, ' '
    rep stosw
logoPad:
    emit pad3
rowDone:
    release 28h
startRow ENDP

labeledRow PROC FRAME
    alloc 28h
    mov [rsp+32], rcx
    call startRow
    ink inkLabel
    mov rdx, [rsp+32]
    call appendAscii
    ink resetInk
    release 28h
labeledRow ENDP

writeHeader PROC FRAME
    alloc 28h
    call startRow
    ink inkUser
    mov r10, rdi
    field userText
    sub r10, rdi
    neg r10
    ink resetInk
    ink inkMuted
    glyph '@'
    ink inkMachine
    sub r10, rdi
    field hostText
    add r10, rdi
    ink resetInk
    test options, F_PLAIN
    jnz headerDone
    ; Count printable UTF-16 units in both identity fields plus the @.
    ; Keep the divider short on systems with unusually long account names.
    mov eax, r10d
    add eax, 2
    shr eax, 1
    cmp eax, 40
    jbe headerSize
    mov eax, 40
headerSize:
    mov [rsp+32], eax
    call startRow
    ink inkMuted
    mov ecx, [rsp+32]
    mov ax, 2500h
    rep stosw
    ink resetInk
headerDone:
    release 28h
writeHeader ENDP

writeSystem PROC FRAME
    alloc 28h
    row systemLabel
ifdef INPROC
    test options, F_FAST
    jnz fallbackName
endif
    cmp osText, 0
    je fallbackName
    field osText
    jmp releaseName
fallbackName:
    lea rdx, osGeneric
    cmp productType, 1
    jne putName
    lea rdx, osClient10
    cmp dword ptr [osInfo+12], 22000
    jb putName
    lea rdx, osClient11
putName:
    call appendAscii
releaseName:
ifdef INPROC
    test options, F_FAST
    jnz architecture
endif
    cmp releaseText, 0
    je architecture
    glyph ' '
    field releaseText
architecture:
    emit archId
    row kernelLabel
    emit ntText
    mov eax, dword ptr [osInfo+4]
    call decimal
    glyph '.'
    mov eax, dword ptr [osInfo+8]
    call decimal
    glyph '.'
    mov eax, dword ptr [osInfo+12]
    call decimal
    test options, F_FAST
    jnz endSystem
    cmp revision, -1
    je renderHost
    glyph '.'
    mov eax, revision
    call decimal
renderHost:
    mov ax, makerText
    or ax, modelText
    jz endSystem
    row modelLabel
    cmp makerText, 0
    je renderModel
    field makerText
    cmp modelText, 0
    je endSystem
    glyph ' '
renderModel:
    field modelText
endSystem:
    release 28h
writeSystem ENDP

writeUptime PROC FRAME
    alloc 28h
    row timeLabel
    mov rax, uptimeMs
    xor edx, edx
    mov ecx, 1000
    div rcx
    xor edx, edx
    mov ecx, 60
    div rcx
    mov displaySec, edx
    xor edx, edx
    div rcx
    mov displayMin, edx
    xor edx, edx
    mov ecx, 24
    div rcx
    mov displayHour, edx
    mov displayDays, eax
    test eax, eax
    jz putHours
    call decimal
    glyph 'd'
    glyph ' '
putHours:
    mov eax, displayHour
    or eax, displayDays
    jz putMinutes
    mov eax, displayHour
    call decimal
    glyph 'h'
    glyph ' '
putMinutes:
    mov eax, displayMin
    or eax, displayHour
    or eax, displayDays
    jz putSeconds
    mov eax, displayMin
    call decimal
    glyph 'm'
    glyph ' '
putSeconds:
    mov eax, displaySec
    call decimal
    glyph 's'
    release 28h
writeUptime ENDP

writeProcessors PROC FRAME
    alloc 28h
    row cpuLabel
    call appendBrand
    row coreLabel
ifdef INPROC
    test options, F_FAST
    jnz logicalOnly
endif
    mov eax, physicalCount
    test eax, eax
    jz logicalOnly
    call decimal
    emit coreSuffix
logicalOnly:
    mov eax, logicalCount
    call decimal
    emit threadText
ifdef INPROC
    test options, F_FAST
    jnz processorsDone
endif
    mov gpuRow, 0
nextGpu:
    mov eax, gpuRow
    cmp eax, gpuCount
    jae processorsDone
    row gpuLabel
    mov eax, gpuRow
    imul eax, FIELD_CHARS * 2
    lea rdx, gpuNames
    add rdx, rax
    call appendField
    inc gpuRow
    jmp nextGpu
processorsDone:
    release 28h
writeProcessors ENDP

; RAX = bytes. Round to tenths of GiB, with a wide intermediate product.
gib PROC FRAME
    alloc 28h
    mov ecx, 10
    mul rcx
    add rax, 20000000h
    adc rdx, 0
    shrd rax, rdx, 30
    xor edx, edx
    div rcx
    mov r11d, edx
    call decimal
    glyph '.'
    lea eax, [r11+'0']
    stosw
    release 28h
gib ENDP

; RCX = nonzero total, RDX = free. The bar has 12 cells at 1/8-cell
; resolution. Percentage and both sizes use the same pair of readings.
writeUsage PROC FRAME
    alloc 28h
    mov barTotal, rcx
    mov rax, rcx
    sub rax, rdx
    jae validFree
    xor eax, eax
validFree:
    mov barUsed, rax
    mov r8, rcx
    shr r8, 1
    mov r9d, 100
    mul r9
    add rax, r8
    adc rdx, 0
    div rcx
    mov barPercent, eax
    cmp showBars, 0
    je percentOnly
    cmp eax, 90
    jb normalUsage
    ink inkWarn
    jmp barStart
normalUsage:
    ink inkUsed
barStart:
    imul eax, barPercent, 96
    add eax, 50
    xor edx, edx
    mov ecx, 100
    div ecx
    mov r10d, eax
    and r10d, 7
    shr eax, 3
    mov ecx, eax
    mov r11d, 12
    sub r11d, eax
    mov ax, 2588h
    rep stosw
    test r10d, r10d
    je barEmpty
    mov eax, 2590h
    sub eax, r10d
    stosw
    dec r11d
barEmpty:
    ink inkFree
    mov ecx, r11d
    mov ax, 2591h
    rep stosw
    ink resetInk
    glyph ' '
percentOnly:
    cmp barPercent, 100
    jae printPercent
    glyph ' '
    cmp barPercent, 10
    jae printPercent
    glyph ' '
printPercent:
    mov eax, barPercent
    call decimal
    glyph '%'
    emit pad2
    mov rax, barUsed
    call gib
    emit ratioText
    mov rax, barTotal
    call gib
    emit unitText
    release 28h
writeUsage ENDP

writeResources PROC FRAME
    alloc 28h
    cmp qword ptr [memoryInfo+8], 0
    je maybeDisk
    row ramLabel
    mov rcx, qword ptr [memoryInfo+8]
    mov rdx, qword ptr [memoryInfo+16]
    call writeUsage
maybeDisk:
    test options, F_FAST
    jnz resourcesDone
    cmp diskTotal, 0
    je maybeBattery
    call startRow
    ink inkLabel
    emit diskLabel
    mov ax, driveRoot
    stosw
    glyph ':'
    emit pad3
    ink resetInk
    mov rcx, diskTotal
    mov rdx, diskFree
    call writeUsage
maybeBattery:
    cmp byte ptr [powerInfo+2], 100
    ja resourcesDone
    test byte ptr [powerInfo+1], 128
    jnz resourcesDone
    row powerLabel
    movzx eax, byte ptr [powerInfo+2]
    call decimal
    glyph '%'
    lea rdx, charging
    test byte ptr [powerInfo+1], 8
    jnz putPower
    lea rdx, plugged
    cmp byte ptr [powerInfo], 1
    je putPower
    cmp byte ptr [powerInfo], 0
    jne resourcesDone
    lea rdx, unplugged
putPower:
    call appendAscii
resourcesDone:
    release 28h
writeResources ENDP

; Draw the terminal's actual sixteen ANSI colors in eight two-tone swatches.
writePalette PROC FRAME
    alloc 28h
    call startRow
    mov r10d, '0'
swatch:
    glyph 27
    glyph '['
    glyph '9'
    mov eax, r10d
    stosw
    glyph ';'
    glyph '4'
    mov eax, r10d
    stosw
    glyph 'm'
    glyph 2580h
    glyph 2580h
    glyph 2580h
    emit resetInk
    inc r10d
    cmp r10d, '8'
    jae paletteEnd
    glyph ' '
    jmp swatch
paletteEnd:
    release 28h
writePalette ENDP

render PROC FRAME
    alloc 28h
    lea rdi, outText
    mov rowIndex, 0
    call writeHeader
    call writeSystem
    call writeUptime
    call writeProcessors
    call writeResources
    cmp colored, 0
    je endRender
    call writePalette
endRender:
    emit lineEnd
    release 28h
render ENDP
