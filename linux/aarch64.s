/* GNU as, Linux AArch64. No dynamic loader or C runtime.
 * x0..x2: arguments, x0: result. x28: output cursor, x26: option bits,
 * x27/x25: argument iterator/current string, x24: benchmark counter.
 */
.equ NR_uname, 160
.equ NR_sysinfo, 179
.equ NR_affinity, 123
.equ NR_getuid, 174
.equ NR_statfs, 43
.equ NR_ioctl, 29
.equ NR_exit, 93
.equ ARM64, 1

.macro addr n, name
    adr x\n, \name
.endm
.macro imm n, value
    mov x\n, #\value
.endm
.macro fetch n, name
    ldr x\n, \name
.endm
.macro keep name
    adr x9, \name
    str x0, [x9]
.endm
.macro sys number
    mov x8, #\number
    svc #0
.endm
.macro callf fn
    bl \fn
.endm
.macro jump label
    b \label
.endm
.macro ifzero label
    cbz x0, \label
.endm
.macro ifnonzero label
    cbnz x0, \label
.endm
.macro jneg label
    tbnz x0, #63, \label
.endm
.macro below number, label
    cmp x0, #\number
    b.lo \label
.endm
.macro enable mask
    orr x26, x26, #\mask
.endm
.macro flagged mask, label
    tst x26, #\mask
    b.ne \label
.endm
.macro unless mask, label
    tst x26, #\mask
    b.eq \label
.endm
.macro startfn
    str x30, [sp, #-16]!
.endm
.macro endfn
    ldr x30, [sp], #16
    ret
.endm
.macro nextstr
    ldr x25, [x27], #8
    mov x0, x25
.endm
.macro current
    mov x0, x25
.endm
.macro begin_text
    adr x28, output
.endm
.macro bench_begin
    mov x24, #512
.endm
.macro bench_next label
    subs x24, x24, #1
    b.ne \label
.endm
.macro bench_mean
    ldr x1, started
    sub x0, x0, x1
    lsr x0, x0, #9
.endm
.macro char byte
    mov w9, #\byte
    strb w9, [x28], #1
.endm
.macro width
    adr x9, winsz
    ldrh w0, [x9, #2]
.endm
.macro loadbyte
    ldrb w0, [x0]
.endm

.text
.ifdef BASH_BUILTIN
.include "bash.inc"
.else
.global _start
_start:
    mov x26, #0
    add x27, sp, #16                 // skip argc and argv[0]
    b main
.endif

// Compare a prefix. Return a pointer to the remainder, zero on mismatch.
prefix:
    ldrb w2, [x1], #1
    cbz w2, 2f
    ldrb w3, [x0], #1
    cmp w2, w3
    b.eq prefix
    mov x0, #0
2:  ret

// Look up a line by exact key, skipping optional whitespace around : or =.
lookup:
    mov x6, x0
1:  mov x2, x6
    mov x3, x1
2:  ldrb w4, [x3], #1
    cbz w4, 3f
    ldrb w5, [x2], #1
    cmp w4, w5
    b.ne 6f
    b 2b
3:  ldrb w4, [x2], #1
    cmp w4, #9
    b.eq 3b
    cmp w4, #32
    b.eq 3b
    cmp w4, #58
    b.eq 4f
    cmp w4, #61
    b.ne 6f
4:  ldrb w4, [x2], #1
    cmp w4, #9
    b.eq 4b
    cmp w4, #32
    b.eq 4b
    cmp w4, #34
    b.eq 5f
    cmp w4, #39
    b.eq 5f
    sub x2, x2, #1
5:  mov x0, x2
    ret
6:  ldrb w4, [x6], #1
    cbz w4, 7f
    cmp w4, #10
    b.ne 6b
    b 1b
7:  mov x0, #0
    ret

// Read at most x2 bytes into a buffer with an extra terminator cell.
readfile:
    mov x9, x1
    mov x10, x2
    mov x1, x0
    mov x0, #-100                    // AT_FDCWD
    mov x2, #0
    mov x3, #0
    sys 56                            // openat
    tbnz x0, #63, 3f
    mov x11, x0
1:  mov x0, x11
    mov x1, x9
    mov x2, x10
    sys 63                            // read
    cmn x0, #4
    b.eq 1b
    mov x10, x0
    mov x0, x11
    sys 57                            // close
    mov x0, x10
    tbz x0, #63, 4f
3:  mov x0, #0
4:  strb wzr, [x9, x0]
    ret

// Internal literals are trusted, terminated byte strings.
append:
    ldrb w1, [x0], #1
    cbz w1, 1f
    strb w1, [x28], #1
    b append
1:  ret

// Limit variable fields to 127 bytes, trim padding and remove controls.
// Read a complete UTF-8 sequence or substitute '?' for a malformed byte.
field:
    cbz x0, 9f
    mov x6, x28
    add x7, x28, #127
1:  cmp x28, x7
    b.hs 8f
    ldrb w1, [x0], #1
    cbz w1, 8f
    cmp w1, #10
    b.eq 8f
    cmp w1, #32
    b.ls 6f
    cmp w1, #127
    b.eq 6f
    cmp w1, #128
    b.lo 5f
    cmp w1, #194
    b.lo 4f
    cmp w1, #244
    b.hi 4f
    // Restrict lead/second-byte pairs to scalar values outside C1 controls.
    ldrb w4, [x0]
    cmp w1, #194
    b.eq 10f
    cmp w1, #224
    b.eq 10f
    cmp w1, #237
    b.eq 11f
    cmp w1, #240
    b.eq 12f
    cmp w1, #244
    b.ne 13f
    cmp w4, #144
    b.hs 4f
    b 13f
10: cmp w4, #160
    b.lo 4f
    b 13f
11: cmp w4, #160
    b.hs 4f
    b 13f
12: cmp w4, #144
    b.lo 4f
13:
    mov x2, #1
    cmp w1, #224
    cinc x2, x2, hs
    cmp w1, #240
    cinc x2, x2, hs
    add x3, x28, x2
    cmp x3, x7
    b.hs 8f
    mov x3, #0
2:  ldrb w4, [x0, x3]
    and w4, w4, #192
    cmp w4, #128
    b.ne 4f
    add x3, x3, #1
    cmp x3, x2
    b.lo 2b
    strb w1, [x28], #1
3:  ldrb w1, [x0], #1
    strb w1, [x28], #1
    subs x2, x2, #1
    b.ne 3b
    b 1b
4:  mov w1, #63
5:  strb w1, [x28], #1
    b 1b
6:  cmp x28, x6
    b.eq 1b
    ldrb w2, [x28, #-1]
    cmp w2, #32
    b.eq 1b
    mov w1, #32
    b 5b
8:  cmp x28, x6
    b.eq 9f
    ldrb w2, [x28, #-1]
    cmp w2, #32
    b.eq 7f
    cmp w2, #34
    b.eq 7f
    cmp w2, #39
    b.ne 9f
7:  sub x28, x28, #1
9:  ret

basename:
    mov x1, x0
1:  ldrb w2, [x1], #1
    cbz w2, 2f
    cmp w2, #47
    csel x0, x1, x0, eq
    b 1b
2:  ret

parse_uint:
    mov x1, x0
    mov x0, #0
    cbz x1, 2f
    mov x3, #10
1:  ldrb w2, [x1], #1
    sub w2, w2, #48
    cmp w2, #9
    b.hi 2f
    madd x0, x0, x3, x2
    b 1b
2:  ret

decimal:
    adr x1, digits+24
    mov x3, #10
1:  udiv x2, x0, x3
    msub x4, x2, x3, x0
    add x4, x4, #48
    strb w4, [x1, #-1]!
    mov x0, x2
    cbnz x0, 1b
    mov x0, x1
    b append

// Store quotient and remainder for the shared duration/size formatter.
split:
    udiv x2, x0, x1
    msub x3, x2, x1, x0
    adr x9, remainder
    str x3, [x9]
    mov x0, x2
    ret

count_threads:
    cmp x0, #0
    b.le 3f
    adr x1, affinity
    mov x2, #0
1:  ldr x3, [x1], #8
    cbz x3, 2f
4:  sub x4, x3, #1
    ands x3, x3, x4
    add x2, x2, #1
    b.ne 4b
2:  subs x0, x0, #8
    b.gt 1b
    mov x0, x2
    ret
3:  mov x0, #0
    ret

// statfs.f_blocks and f_bfree, converted to KiB.
disk_sizes:
    adr x9, fsinfo
    ldr x2, [x9, #72]                // f_frsize, the unit of f_blocks
    cbnz x2, 1f
    ldr x2, [x9, #8]                 // fall back to f_bsize
1:
    ldp x0, x1, [x9, #16]
    mul x0, x0, x2
    mul x1, x1, x2
    lsr x0, x0, #10
    lsr x1, x1, #10
    keep disk_total
    mov x0, x1
    keep disk_free
    ret

usage:
    // x0 total KiB, x1 available KiB, both from a single read.
    subs x1, x0, x1
    csel x1, x1, xzr, hs
    mov x2, #100
    lsr x3, x0, #1
    madd x3, x1, x2, x3
    udiv x3, x3, x0
    adr x9, capacity
    stp x0, x1, [x9]
    mov x0, x3
    keep percent
    ret

tenths:
    mov x1, #10
    mul x0, x0, x1
    add x0, x0, #128, lsl #12
    lsr x0, x0, #20
    b split

meter_count:
    mov x1, #12
    mov x2, #50
    madd x0, x0, x1, x2
    mov x1, #100
    udiv x0, x0, x1
    ret

meter:
    // x0 filled cells, x1 points to the three-byte block to repeat.
    cbz x0, 2f
    ldrh w2, [x1]
    ldrb w3, [x1, #2]
1:  strh w2, [x28], #2
    strb w3, [x28], #1
    subs x0, x0, #1
    b.ne 1b
2:  ret
empty_cells:
    mov x1, #12
    sub x0, x1, x0
    ret

now:
    mov x0, #1                       // CLOCK_MONOTONIC
    adr x1, ts
    sys 113
    adr x9, ts
    ldp x0, x1, [x9]
    mov x2, #0xca00
    movk x2, #0x3b9a, lsl #16
    madd x0, x0, x2, x1
    ret

flush:
    mov x9, x0
    adr x1, output
    sub x2, x28, x1
1:  mov x0, x9
    sys 64                           // write
    cmn x0, #4
    b.eq 1b
    cmp x0, #0
    b.le 2f
    add x1, x1, x0
    subs x2, x2, x0
    b.ne 1b
    mov x0, #0
    ret
2:  mov x0, #1
    ret

.include "main.inc"
