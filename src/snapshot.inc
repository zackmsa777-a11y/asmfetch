; Data sources. Only the full path opens registry keys or queries a volume.
api RtlGetVersion
api RtlGetNtProductType
api GetComputerNameW
api GetTickCount64
api GetActiveProcessorCount
api GetLogicalProcessorInformationEx
api GlobalMemoryStatusEx
api GetDiskFreeSpaceExW
api GetSystemWindowsDirectoryW
api GetSystemPowerStatus
api RegOpenKeyExW
api RegCloseKey
api RegGetValueW
api RegEnumValueW
ifdef INPROC
api CreateFileW
api CloseHandle
api NtQueryVolumeInformationFile
endif

FIELD_CHARS EQU 128
GPU_LIMIT   EQU 4
HKLM        EQU -2147483646
KEY_QUERY   EQU 1

.const
wide userKey,    <USERNAME>
wide hostKey,    <COMPUTERNAME>
wide versionKey, <SOFTWARE\Microsoft\Windows NT\CurrentVersion>
wide osKey,      <ProductName>
wide relKey,     <DisplayVersion>
wide updateKey,  <UBR>
wide oldClient,  <Windows 10>
wide biosKey,    <HARDWARE\DESCRIPTION\System\BIOS>
wide makerKey,   <SystemManufacturer>
wide modelKey,   <SystemProductName>
wide videoKey,   <HARDWARE\DEVICEMAP\VIDEO>
wide driverKey,  <DriverDesc>
; Device-map strings are NT paths. Only accept values rooted at HKLM.
machinePrefix db '\registry\machine\',0

.data?
align 8
uptimeMs      dq ?
diskTotal     dq ?
diskFree      dq ?
regHandle     dq ?
ifdef INPROC
rootHandle    dq ?
hardwareUntil dq ?
ioStatus      dq 2 dup(?)
volumeSizes   dq 4 dup(?)
endif
memoryInfo    db 64 dup(?)             ; MEMORYSTATUSEX
osInfo        db 276 dup(?)            ; OSVERSIONINFOW
productType   dd ?
powerInfo     db 12 dup(?)             ; SYSTEM_POWER_STATUS
logicalCount  dd ?
physicalCount dd ?
topologyBytes dd ?
revision      dd ?
userText      dw FIELD_CHARS dup(?)
hostText      dw FIELD_CHARS dup(?)
osText        dw FIELD_CHARS dup(?)
releaseText   dw FIELD_CHARS dup(?)
makerText     dw FIELD_CHARS dup(?)
modelText     dw FIELD_CHARS dup(?)
driveRoot     dw 261 dup(?)
cpuBrand      db 49 dup(?)
align 8
gpuCount      dd ?
enumIndex     dd ?
nameChars     dd ?
pathBytes     dd ?
valueKind     dd ?
enumName      dw 260 dup(?)
devicePath    dw 512 dup(?)
gpuNames      dw (GPU_LIMIT * FIELD_CHARS) dup(?)
align 16
ifndef INPROC
; CPU topology is dead once collection ends. Reuse that scratch space
; during a redirected UTF-8 write, avoiding a second set of page faults.
outBytes      LABEL BYTE
endif
topology      db 32768 dup(?)
ifndef INPROC
    .errnz (SIZEOF topology LT UTF8_SIZE)
endif

.code
; CPUID supplies three 16-byte blocks in EAX,EBX,ECX,EDX order. Some VMs
; hide the brand leaves. The vendor string is a useful fallback there.
readCpu PROC FRAME
    push rbx
    .pushreg rbx
    .endprolog
    lea r9, cpuBrand
    mov eax, 80000000h
    cpuid
    cmp eax, 80000004h
    jb vendorOnly
    mov r10d, 80000002h
brandLeaf:
    mov eax, r10d
    cpuid
    mov [r9], eax
    mov [r9+4], ebx
    mov [r9+8], ecx
    mov [r9+12], edx
    add r9, 16
    inc r10d
    cmp r10d, 80000005h
    jb brandLeaf
    mov byte ptr [r9], 0
    cmp cpuBrand, 0
    jne cpuDone
vendorOnly:
    xor eax, eax
    cpuid
    mov dword ptr [cpuBrand], ebx
    mov dword ptr [cpuBrand+4], edx
    mov dword ptr [cpuBrand+8], ecx
    mov byte ptr [cpuBrand+12], 0
cpuDone:
    pop rbx
    ret
readCpu ENDP

; RDX = output field, RCX = environment variable. Never render a truncated
; or uninitialized value if the variable is absent or unusually long.
identityField PROC FRAME
    alloc 28h
    mov [rsp+32], rdx
    mov r8d, FIELD_CHARS
    win GetEnvironmentVariableW
    test eax, eax
    jz noField
    cmp eax, FIELD_CHARS
    jb identityDone
noField:
    mov rdx, [rsp+32]
    mov dword ptr [rdx], '?'
identityDone:
    release 28h
identityField ENDP

countCores PROC FRAME
    alloc 28h
    mov physicalCount, 0
    mov topologyBytes, SIZEOF topology
    xor ecx, ecx                       ; RelationProcessorCore
    lea rdx, topology
    lea r8, topologyBytes
    win GetLogicalProcessorInformationEx
    test eax, eax
    jz topologyDone
    lea rdx, topology
    mov ecx, topologyBytes
    xor r8d, r8d
coreRecord:
    cmp ecx, 8
    jb topologyDone
    mov eax, [rdx+4]                   ; record size, including the header
    cmp eax, 8
    jb topologyDone
    cmp eax, ecx
    ja topologyDone
    inc r8d
    add rdx, rax
    sub ecx, eax
    jnz coreRecord
    mov physicalCount, r8d
topologyDone:
    release 28h
countCores ENDP

; All registry handles are read-only and closed within a single snapshot.
; RDX = subkey. EAX = Win32 status.
openMachine PROC FRAME
    alloc 28h
    mov rcx, HKLM
    xor r8d, r8d
    mov r9d, KEY_QUERY
    lea rax, regHandle
    mov [rsp+32], rax
    win RegOpenKeyExW
    release 28h
openMachine ENDP

; R9 points to a FIELD_CHARS string. RCX/RDX/R8 identify key/subkey/value.
queryString PROC FRAME
    alloc 48h
    mov qword ptr [rsp+32], 0
    mov [rsp+40], r9
    mov [rsp+64], r9                   ; separate local, arguments are volatile
    lea rax, [rsp+56]
    mov [rsp+48], rax
    mov dword ptr [rsp+56], FIELD_CHARS * 2
    mov r9d, 2                         ; RRF_RT_REG_SZ
    win RegGetValueW
    mov r9, [rsp+64]
    test eax, eax
    jz stringOK
    mov word ptr [r9], 0
stringOK:
    mov word ptr [r9+FIELD_CHARS*2-2], 0
    release 48h
queryString ENDP

query macro keyId, target
    mov rcx, regHandle
    xor edx, edx
    lea r8, keyId
    lea r9, target
    call queryString
endm

readModelAndOS PROC FRAME
    alloc 48h
    mov osText, 0
    mov releaseText, 0
    mov revision, -1
    lea rdx, versionKey
    call openMachine
    test eax, eax
    jnz systemModel
    query osKey, osText
    query relKey, releaseText
    mov rcx, regHandle
    xor edx, edx
    lea r8, updateKey
    mov r9d, 10h                       ; RRF_RT_REG_DWORD
    mov qword ptr [rsp+32], 0
    lea rax, revision
    mov [rsp+40], rax
    lea rax, [rsp+56]
    mov [rsp+48], rax
    mov dword ptr [rsp+56], 4
    win RegGetValueW
    test eax, eax
    jz gotRevision
    mov revision, -1
gotRevision:
    mov rcx, regHandle
    win RegCloseKey
    ; Windows 11 client installs can retain a legacy Windows 10 product
    ; name. Preserve the actual edition suffix and leave Server names alone.
    cmp productType, 1                 ; NtProductWinNt (workstation)
    jne systemModel
    cmp dword ptr [osInfo+12], 22000
    jb systemModel
    lea rcx, osText
    lea rdx, oldClient
osPrefix:
    mov ax, [rdx]
    test ax, ax
    jz modernClient
    cmp [rcx], ax
    jne systemModel
    add rdx, 2
    add rcx, 2
    jmp osPrefix
modernClient:
    mov word ptr [rcx-2], '1'
systemModel:
    mov makerText, 0
    mov modelText, 0
    lea rdx, biosKey
    call openMachine
    test eax, eax
    jnz modelDone
    query makerKey, makerText
    query modelKey, modelText
    mov rcx, regHandle
    win RegCloseKey
modelDone:
    release 48h
readModelAndOS ENDP

; The active device map may have several outputs for one graphics adapter.
; Retain one row per distinct reported name. Do not initialize a graphics API.
readGraphics PROC FRAME
    alloc 48h
    mov gpuCount, 0
    mov enumIndex, 0
    lea rdx, videoKey
    call openMachine
    test eax, eax
    jnz gpuDone
nextValue:
    mov edx, enumIndex
    cmp edx, 64
    jae closeVideo
    inc enumIndex
    mov nameChars, LENGTHOF enumName
    mov pathBytes, SIZEOF devicePath
    mov rcx, regHandle
    lea r8, enumName
    lea r9, nameChars
    mov qword ptr [rsp+32], 0
    lea rax, valueKind
    mov [rsp+40], rax
    lea rax, devicePath
    mov [rsp+48], rax
    lea rax, pathBytes
    mov [rsp+56], rax
    win RegEnumValueW
    cmp eax, 234                       ; ERROR_MORE_DATA
    je nextValue
    test eax, eax
    jnz closeVideo
    cmp valueKind, 1                   ; REG_SZ
    jne nextValue
    mov eax, pathBytes
    cmp eax, 2 * SIZEOF machinePrefix
    jb nextValue
    cmp eax, SIZEOF devicePath
    ja nextValue
    lea rdx, devicePath
    ; Only query primary adapter keys ending in \0000. The device map also
    ; includes service paths, virtual display entries and secondary heads.
    cmp word ptr [rdx+rax-12], 92
    jne nextValue
    mov r10, 0030003000300030h
    cmp qword ptr [rdx+rax-10], r10
    jne nextValue
    mov word ptr [rdx+rax-2], 0
    lea rcx, machinePrefix
matchRoot:
    movzx eax, word ptr [rdx]
    cmp eax, 'A'
    jb rootChar
    cmp eax, 'Z'
    ja rootChar
    add eax, 32
rootChar:
    movzx r8d, byte ptr [rcx]
    cmp eax, r8d
    jne nextValue
    inc rcx
    add rdx, 2
    cmp byte ptr [rcx], 0
    jne matchRoot
    mov eax, gpuCount
    imul eax, FIELD_CHARS * 2
    lea r9, gpuNames
    add r9, rax
    mov rcx, HKLM
    lea r8, driverKey
    call queryString
    cmp word ptr [r9], 0
    je nextValue
    lea rdx, gpuNames
checkDuplicate:
    cmp rdx, r9
    je addGpu
    xor ecx, ecx
sameName:
    mov ax, [rdx+rcx]
    cmp ax, [r9+rcx]
    jne tryNextGpu
    add ecx, 2
    test ax, ax
    jnz sameName
    jmp nextValue
tryNextGpu:
    add rdx, FIELD_CHARS * 2
    jmp checkDuplicate
addGpu:
    inc gpuCount
    cmp gpuCount, GPU_LIMIT
    jb nextValue
closeVideo:
    mov rcx, regHandle
    win RegCloseKey
gpuDone:
    release 48h
readGraphics ENDP

readDrive PROC FRAME
    alloc 28h
ifdef INPROC
    cmp rootHandle, 0
    jne queryRoot
endif
    lea rcx, driveRoot
    mov edx, LENGTHOF driveRoot
    win GetSystemWindowsDirectoryW
    cmp eax, 3
    jb noDrive
    cmp eax, LENGTHOF driveRoot
    jae noDrive
    cmp word ptr [driveRoot+2], ':'
    jne noDrive
    mov word ptr [driveRoot+6], 0
ifdef INPROC
    call openRoot
    cmp rootHandle, 0
    je normalDisk
queryRoot:
    ; The handle is synchronous. Read fresh FILE_FS_FULL_SIZE_INFORMATION
    ; each time, even when the OS and hardware strings are still current.
    mov rcx, rootHandle
    lea rdx, ioStatus
    lea r8, volumeSizes
    mov r9d, SIZEOF volumeSizes
    mov qword ptr [rsp+32], 7       ; FileFsFullSizeInformation
    win NtQueryVolumeInformationFile
    test eax, eax
    jnz dropRoot
    cmp qword ptr [ioStatus+8], SIZEOF volumeSizes
    jb dropRoot
    mov ecx, dword ptr [volumeSizes+24]
    mov edx, dword ptr [volumeSizes+28]
    imul rcx, rdx
    mov rax, volumeSizes
    imul rax, rcx
    test rax, rax
    jz dropRoot
    mov diskTotal, rax
    imul rcx, qword ptr [volumeSizes+16]
    mov diskFree, rcx
    jmp driveDone
dropRoot:
    call closeRoot
normalDisk:
endif
    lea rcx, driveRoot
    xor edx, edx
    lea r8, diskTotal
    lea r9, diskFree
    win GetDiskFreeSpaceExW
    test eax, eax
    jnz driveDone
noDrive:
    mov diskTotal, 0
driveDone:
    release 28h
readDrive ENDP

collect PROC FRAME
    alloc 28h
    win GetTickCount64
    mov uptimeMs, rax
ifdef INPROC
    test options, F_REFRESH
    jz readIdentity
    mov hardwareUntil, 0
    mov cpuBrand, 0
    call closeRoot
readIdentity:
endif
    lea rcx, userKey
    lea rdx, userText
    call identityField
    lea rcx, hostText
    lea rdx, [rsp+32]
    mov dword ptr [rdx], FIELD_CHARS
    win GetComputerNameW
    test eax, eax
    jnz gotComputer
    lea rcx, hostKey
    lea rdx, hostText
    call identityField
gotComputer:
ifdef INPROC
    cmp cpuBrand, 0
    jne cpuReady
endif
    ; The short version structure and product type supply the exact fields
    ; we use without asking Windows to assemble the full suite mask.
    mov dword ptr [osInfo], SIZEOF osInfo
    lea rcx, osInfo
    win RtlGetVersion
    lea rcx, productType
    win RtlGetNtProductType
    call readCpu
cpuReady:
    mov ecx, 0FFFFh                    ; ALL_PROCESSOR_GROUPS
    win GetActiveProcessorCount
    mov logicalCount, eax
    mov dword ptr [memoryInfo], SIZEOF memoryInfo
    lea rcx, memoryInfo
    win GlobalMemoryStatusEx
    test eax, eax
    jnz coreReady
    mov qword ptr [memoryInfo+8], 0
coreReady:
    test options, F_FAST
    jnz snapshotDone
ifdef INPROC
    mov rax, uptimeMs
    cmp rax, hardwareUntil
    jb hardwareReady
    add rax, 60000
    mov hardwareUntil, rax
endif
    call countCores
    call readModelAndOS
    call readGraphics
hardwareReady:
    call readDrive
    lea rcx, powerInfo
    win GetSystemPowerStatus
    test eax, eax
    jnz snapshotDone
    mov byte ptr [powerInfo+2], 255
snapshotDone:
    release 28h
collect ENDP
