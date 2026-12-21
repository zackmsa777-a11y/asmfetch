/* Shared Linux control flow for GNU as. The two entry files define a small
 * calling convention: addr/imm/fetch load arguments 0..2, result in 0.
 * All pointers are PC-relative. No libc or external utilities at runtime. */
.equ FAST,      1
.equ PLAIN,     2
.equ NOLOGO,    4
.equ NOCOLOR,   8
.equ FORCE,    16
.equ BENCH,    32
.equ HELP,     64
.equ VERSION, 128
.equ COLORS,  256
.equ LOGO,    512
.equ BARS,   1024
.equ ENV_NC, 2048

.section .rodata
version_msg: .asciz "asmfetch 1.3.0  /  Linux "
.ifdef BASH_BUILTIN
builtin_tag: .asciz " (Bash builtin)"
.endif
help_msg:
    .ascii "\nUsage  asmfetch [options]\n\n"
    .ascii "  -f, --fast      Skip device, disk, battery and shell details\n"
    .ascii "  -p, --plain     Plain text (default for redirected output)\n"
    .ascii "      --no-logo   Hide the penguin\n"
    .ascii "      --no-color  Disable ANSI color\n"
    .ascii "      --color     Force styling, including in pipes\n"
    .ascii "      --bench     Time 512 fresh reports, excluding startup and output\n"
    .ascii "  -v, --version   Show version\n"
    .asciz "  -h, --help      Show help\n"
invalid_msg: .asciz "asmfetch: invalid option. Try asmfetch --help.\n"
bench_full:  .asciz "asmfetch  full  "
bench_fast:  .asciz "asmfetch  fast  "
bench_unit:  .asciz " ns/run  (mean of 512, collect + format, excludes launch and output)\n"

os_path:      .asciz "/etc/os-release"
os_fallback:  .asciz "/usr/lib/os-release"
cpu_path:     .asciz "/proc/cpuinfo"
memory_path:  .asciz "/proc/meminfo"
product_path: .asciz "/sys/devices/virtual/dmi/id/product_name"
dt_path:      .asciz "/sys/firmware/devicetree/base/model"
drm_path:     .asciz "/sys/class/drm/card0/device/uevent"
bat0_path:    .asciz "/sys/class/power_supply/BAT0/capacity"
bat1_path:    .asciz "/sys/class/power_supply/BAT1/capacity"
root_path:    .asciz "/"
pretty_key:   .asciz "PRETTY_NAME"
name_key:     .asciz "NAME"
cpu_key:      .asciz "model name"
hardware_key: .asciz "Hardware"
total_key:    .asciz "MemTotal"
avail_key:    .asciz "MemAvailable"
free_key:     .asciz "MemFree"
driver_key:   .asciz "DRIVER"
linux_name:   .asciz "Linux"
.ifdef ARM64
arch_name:    .asciz "aarch64"
impl_key:     .asciz "CPU implementer"
part_key:     .asciz "CPU part"
arm_impl:     .asciz "0x41"
part_n1:      .asciz "0xd0c"
neoverse:     .asciz "Arm Neoverse-N1"
.else
arch_name:    .asciz "x86_64"
.endif

.bss
.balign 16
/* Kernel structs for the two supported Linux LP64 ABIs. */
uts:         .skip 390
.balign 8
sysinfo:     .skip 128
winsz:       .skip 8
ts:          .skip 16
started:     .skip 8
user:        .skip 8
logname:     .skip 8
shell:       .skip 8
os_name:     .skip 8
model:       .skip 8
driver:      .skip 8
threads:     .skip 8
ram_total:   .skip 8
ram_free:    .skip 8
disk_total:  .skip 8
disk_free:   .skip 8
capacity:    .skip 8
used:        .skip 8
percent:     .skip 8
filled:      .skip 8
remainder:   .skip 8
days:        .skip 8
hours:       .skip 8
minutes:     .skip 8
seconds:     .skip 8
digits:      .skip 25
os_buf:      .skip 1025
host_buf:    .skip 257
drm_buf:     .skip 513
bat_buf:     .skip 9
cpu_buf:     .skip 4097
.balign 16
/* Each of these kernel reads is reduced to numbers before the next.
 * The renderer then reuses this scratch space for the final report. */
affinity:
mem_buf:
fsinfo:
/* Fewer than 12 variable fields, each capped at 127 bytes. The rest are
 * fixed literals, bounded integers, and a single row of color swatches. */
output:      .skip 8192

.macro option text, mask
    .pushsection .rodata
.Lopt\@: .asciz "\text"
    .popsection
    current
    addr 1, .Lopt\@
    callf prefix
    ifzero .Lmiss\@
    loadbyte
    ifnonzero .Lmiss\@
    enable \mask
    jump options_loop
.Lmiss\@:
.endm

.ifndef BASH_BUILTIN
.macro nextarg
    nextstr
.endm
.macro envvar key, dest
    .pushsection .rodata
.Lenv\@: .asciz "\key="
    .popsection
    current
    addr 1, .Lenv\@
    callf prefix
    ifzero .Lnomatch\@
    keep \dest
    jump env_loop
.Lnomatch\@:
.endm
.endif

.macro read_into path, buf, limit
    addr 0, \path
    addr 1, \buf
    imm 2, \limit
    callf readfile
.endm

.macro findkey buf, key
    addr 0, \buf
    addr 1, \key
    callf lookup
.endm

.macro emit label
    addr 0, \label
    callf append
.endm

.macro number name
    fetch 0, \name
    callf decimal
.endm

.text
main:
    begin_text
options_loop:
    nextarg
    ifzero env_loop
    option "--fast", FAST
    option "-f", FAST
    option "--plain", PLAIN
    option "-p", PLAIN
    option "--no-logo", NOLOGO
    option "--no-color", NOCOLOR
    option "--color", FORCE
    option "--bench", BENCH
    option "--help", HELP
    option "-h", HELP
    option "--version", VERSION
    option "-v", VERSION
    emit invalid_msg
    imm 0, 2
    callf flush
    imm 0, 2
    jump finish

env_loop:
.ifdef BASH_BUILTIN
    /* Look these up on every call, including shell-local assignments. */
    shellvar user_var
    keep user
    shellvar logname_var
    keep logname
    shellvar shell_var
    keep shell
    shellvar no_color_var
    ifzero parsed
    loadbyte
    ifzero parsed
    enable ENV_NC
.else
    nextstr
    ifzero parsed
    envvar USER, user
    envvar LOGNAME, logname
    envvar SHELL, shell
    current
    addr 1, env_no_color
    callf prefix
    ifzero env_loop
    loadbyte
    ifzero env_loop
    enable ENV_NC
    jump env_loop
.endif
parsed:
    flagged HELP, show_version
    flagged VERSION, show_version
    flagged PLAIN, configured
    imm 0, 1
    imm 1, 0x5413                     /* TIOCGWINSZ */
    addr 2, winsz
    sys NR_ioctl
    jneg redirected
    width
    ifzero wide_terminal
    below 51, choose_color
    enable BARS
    below 80, choose_color
    jump wide_terminal
redirected:
    flagged FORCE, wide_terminal
    enable PLAIN
    jump configured
wide_terminal:
    enable BARS
    flagged NOLOGO, choose_color
    enable LOGO
choose_color:
    flagged NOCOLOR, configured
    flagged FORCE, use_color
    flagged ENV_NC, configured
use_color:
    enable COLORS
configured:
    callf snapshot
    callf render
    unless BENCH, print_stdout
    bench_begin
    callf now
    keep started
time_loop:
    callf snapshot
    callf render
    bench_next time_loop
    callf now
    bench_mean
    keep started
    begin_text
    flagged FAST, fast_name
    emit bench_full
    jump write_time
fast_name:
    emit bench_fast
write_time:
    number started
    emit bench_unit
    jump print_stdout
show_version:
    emit version_msg
    emit arch_name
.ifdef BASH_BUILTIN
    emit builtin_tag
.endif
    char 10
    unless HELP, print_stdout
    emit help_msg
print_stdout:
    imm 0, 1
    callf flush
.ifdef BASH_BUILTIN
    jump finish
.else
finish:
    sys NR_exit
.endif

snapshot:
    startfn
    addr 0, uts
    sys NR_uname
    addr 0, sysinfo
    sys NR_sysinfo
    imm 0, 0
    imm 1, 1024
    addr 2, affinity
    sys NR_affinity
    callf count_threads
    keep threads

    read_into os_path, os_buf, 1024
    ifnonzero have_release
    read_into os_fallback, os_buf, 1024
have_release:
    findkey os_buf, pretty_key
    ifnonzero store_os
    findkey os_buf, name_key
    ifnonzero store_os
    addr 0, linux_name
store_os:
    keep os_name
    read_into cpu_path, cpu_buf, 4096
    findkey cpu_buf, cpu_key
    ifnonzero store_cpu
    findkey cpu_buf, hardware_key
    ifnonzero store_cpu
.ifdef ARM64
    findkey cpu_buf, impl_key
    ifzero cpu_fallback
    addr 1, arm_impl
    callf prefix
    ifzero cpu_fallback
    findkey cpu_buf, part_key
    ifzero cpu_fallback
    addr 1, part_n1
    callf prefix
    ifzero cpu_fallback
    addr 0, neoverse
    jump store_cpu
.endif
cpu_fallback:
    addr 0, arch_name
store_cpu:
    keep model

    read_into memory_path, mem_buf, 512
    findkey mem_buf, total_key
    callf parse_uint
    keep ram_total
    findkey mem_buf, avail_key
    ifnonzero store_free
    findkey mem_buf, free_key
store_free:
    callf parse_uint
    keep ram_free
    flagged FAST, snapshot_done

    read_into product_path, host_buf, 256
    ifnonzero have_host
    read_into dt_path, host_buf, 256
have_host:
    read_into drm_path, drm_buf, 512
    findkey drm_buf, driver_key
    keep driver
    read_into bat0_path, bat_buf, 8
    ifnonzero volume
    read_into bat1_path, bat_buf, 8
volume:
    imm 0, 0
    keep disk_total
    addr 0, root_path
    addr 1, fsinfo
    sys NR_statfs
    jneg snapshot_done
    callf disk_sizes
snapshot_done:
    endfn

.section .rodata
env_no_color: .asciz "NO_COLOR="
.include "display.inc"
.section .note.GNU-stack,"",%progbits
