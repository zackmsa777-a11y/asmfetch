/* Stable layout for both ABIs. Seven 20-cell penguin rows plus a 3-cell gap. */
.section .rodata
reset:       .asciz "\033[0m"
aqua:        .asciz "\033[1;38;2;100;232;211m"
lilac:       .asciz "\033[1;38;2;148;166;255m"
blue:        .asciz "\033[38;2;107;195;255m"
muted:       .asciz "\033[38;2;118;138;164m"
green:       .asciz "\033[38;2;84;215;201m"
orange:      .asciz "\033[38;2;255;179;100m"
gray:        .asciz "\033[38;2;71;85;112m"
block:       .asciz "█"
shade:       .asciz "░"
penguin1:    .asciz "         .--.       "
penguin2:    .asciz "        |o_o |      "
penguin3:    .asciz "        |:_/ |      "
penguin4:    .asciz "       //   \\ \\     "
penguin5:    .asciz "      (|     | )    "
penguin6:    .asciz "     /'\\_   _/\140\\    "
penguin7:    .asciz "     \\___)=(___/    "
blank:       .asciz "                       "
gap:         .asciz "   "
divider:     .asciz "────────────────────"
os_label:    .asciz "OS        "
host_label:  .asciz "Host      "
kernel_label:.asciz "Kernel    "
time_label:  .asciz "Uptime    "
cpu_label:   .asciz "CPU       "
core_label:  .asciz "Threads   "
gpu_label:   .asciz "DRM       "
mem_label:   .asciz "Memory    "
disk_label:  .asciz "Disk /    "
shell_label: .asciz "Shell     "
bat_label:   .asciz "Battery   "
available:   .asciz " available"
uid_label:   .asciz "uid "
ratio:       .asciz " / "
unit:        .asciz " GiB"
percent_txt: .asciz "%  "
palette:
    .ascii "\033[90;40m▀▀▀\033[0m \033[91;41m▀▀▀\033[0m \033[92;42m▀▀▀\033[0m "
    .ascii "\033[93;43m▀▀▀\033[0m \033[94;44m▀▀▀\033[0m \033[95;45m▀▀▀\033[0m "
    .asciz "\033[96;46m▀▀▀\033[0m \033[97;47m▀▀▀\033[0m"

.macro ink name
    unless COLORS, .Lnoink\@
    emit \name
.Lnoink\@:
.endm
.macro art picture, color
    unless LOGO, .Lnoart\@
    .ifc \picture,blank
    emit blank
    .else
    ink \color
    emit \picture
    ink reset
    emit gap
    .endif
.Lnoart\@:
.endm
.macro row key, picture=blank, color=blue
    char 10
    art \picture, \color
    ink blue
    emit \key
    ink reset
.endm
.macro fieldptr name
    fetch 0, \name
    callf field
.endm
.macro amount name
    fetch 0, \name
    callf tenths
    callf decimal
    char 46
    number remainder
.endm

.text
render:
    startfn
    begin_text
    art penguin1, green
    ink aqua
    fetch 0, user
    ifzero try_login
    loadbyte
    ifzero try_login
    fieldptr user
    jump got_user
try_login:
    fetch 0, logname
    ifzero use_id
    loadbyte
    ifzero use_id
    fieldptr logname
    jump got_user
use_id:
    emit uid_label
    sys NR_getuid
    callf decimal
got_user:
    ink reset
    ink muted
    char 64
    ink lilac
    addr 0, uts+65
    callf field
    ink reset
    flagged PLAIN, system_row
    char 10
    art penguin2, green
    ink muted
    emit divider
    ink reset
system_row:
    row os_label, penguin3, orange
    fieldptr os_name
    char 32
    emit arch_name
    row kernel_label, penguin4
    addr 0, uts+130
    callf field
    row time_label, penguin5
    callf uptime_text
    row cpu_label, penguin6, lilac
    fieldptr model
    fetch 0, threads
    ifzero no_threads
    row core_label, penguin7, lilac
    number threads
    emit available
no_threads:
    flagged FAST, memory_row
    addr 0, host_buf
    loadbyte
    ifzero no_host
    row host_label
    addr 0, host_buf
    callf field
no_host:
    fetch 0, driver
    ifzero no_driver
    row gpu_label
    fieldptr driver
no_driver:
    fetch 0, shell
    ifzero memory_row
    loadbyte
    ifzero memory_row
    row shell_label
    fetch 0, shell
    callf basename
    callf field
memory_row:
    fetch 0, ram_total
    ifzero drive_row
    row mem_label
    fetch 0, ram_total
    fetch 1, ram_free
    callf usage_text
drive_row:
    flagged FAST, finish_view
    fetch 0, disk_total
    ifzero battery_row
    row disk_label
    fetch 0, disk_total
    fetch 1, disk_free
    callf usage_text
battery_row:
    addr 0, bat_buf
    loadbyte
    ifzero finish_view
    row bat_label
    addr 0, bat_buf
    callf field
    char 37
finish_view:
    unless COLORS, newline
    char 10
    art blank, blue
    emit palette
newline:
    char 10
    endfn

uptime_text:
    startfn
    fetch 0, sysinfo
    imm 1, 60
    callf split
    keep minutes
    fetch 0, remainder
    keep seconds
    fetch 0, minutes
    imm 1, 60
    callf split
    keep hours
    fetch 0, remainder
    keep minutes
    fetch 0, hours
    imm 1, 24
    callf split
    keep days
    fetch 0, remainder
    keep hours
    fetch 0, days
    ifzero hour_test
    callf decimal
    char 100
    char 32
    jump hour_print
hour_test:
    fetch 0, hours
    ifzero minute_test
hour_print:
    number hours
    char 104
    char 32
    jump minute_print
minute_test:
    fetch 0, minutes
    ifzero second_print
minute_print:
    number minutes
    char 109
    char 32
second_print:
    number seconds
    char 115
    endfn

usage_text:
    startfn
    callf usage
    unless BARS, percent_only
    callf meter_count
    keep filled
    fetch 0, percent
    below 90, normal_bar
    ink orange
    jump draw_bar
normal_bar:
    ink green
draw_bar:
    fetch 0, filled
    addr 1, block
    callf meter
    ink gray
    fetch 0, filled
    callf empty_cells
    addr 1, shade
    callf meter
    ink reset
    char 32
percent_only:
    fetch 0, percent
    below 100, pad
    jump show_percent
pad:
    char 32
    below 10, pad_again
    jump show_percent
pad_again:
    char 32
show_percent:
    number percent
    emit percent_txt
    amount used
    emit ratio
    amount capacity
    emit unit
    endfn
