BITS 32

section .multiboot
align 4
dd 0x1BADB002
dd 0x00000003
dd -(0x1BADB002 + 0x00000003)

section .bss
align 16
stack_bottom:
resb 16384
stack_top:

section .text
global _start
extern kernel_main

_start:
    cli
    lgdt [gdt_pointer]
    jmp 0x08:gdt_ready

gdt_ready:
    mov dx, 0x10
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    mov ss, dx
    mov esp, stack_top
    cld
    sub esp, 8
    push ebx
    push eax
    call kernel_main

.hang:
    hlt
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits


section .data
align 8

gdt_start:
    dq 0x0000000000000000
    dq 0x00CF9B000000FFFF
    dq 0x00CF93000000FFFF
gdt_end:

gdt_pointer:
    dw gdt_end - gdt_start - 1
    dd gdt_start

section .text

extern breakpoint_count
extern exception_fatal


isr_0:

    push dword 0
    jmp fatal_common

isr_1:

    push dword 1
    jmp fatal_common

isr_2:

    push dword 2
    jmp fatal_common

isr_3:

    inc dword [breakpoint_count]
    iretd

isr_4:

    push dword 4
    jmp fatal_common

isr_5:

    push dword 5
    jmp fatal_common

isr_6:

    push dword 6
    jmp fatal_common

isr_7:

    push dword 7
    jmp fatal_common

isr_8:

    push dword 8
    jmp fatal_common

isr_9:

    push dword 9
    jmp fatal_common

isr_10:

    push dword 10
    jmp fatal_common

isr_11:

    push dword 11
    jmp fatal_common

isr_12:

    push dword 12
    jmp fatal_common

isr_13:

    push dword 13
    jmp fatal_common

isr_14:

    push dword 14
    jmp fatal_common

isr_15:

    push dword 15
    jmp fatal_common

isr_16:

    push dword 16
    jmp fatal_common

isr_17:

    push dword 17
    jmp fatal_common

isr_18:

    push dword 18
    jmp fatal_common

isr_19:

    push dword 19
    jmp fatal_common

isr_20:

    push dword 20
    jmp fatal_common

isr_21:

    push dword 21
    jmp fatal_common

isr_22:

    push dword 22
    jmp fatal_common

isr_23:

    push dword 23
    jmp fatal_common

isr_24:

    push dword 24
    jmp fatal_common

isr_25:

    push dword 25
    jmp fatal_common

isr_26:

    push dword 26
    jmp fatal_common

isr_27:

    push dword 27
    jmp fatal_common

isr_28:

    push dword 28
    jmp fatal_common

isr_29:

    push dword 29
    jmp fatal_common

isr_30:

    push dword 30
    jmp fatal_common

isr_31:

    push dword 31
    jmp fatal_common


fatal_common:
    cli
    cld
    mov eax, [esp]
    and esp, -16
    sub esp, 12
    push eax
    call exception_fatal

.stop:
    hlt
    jmp .stop

section .rodata
align 4

global exception_stubs

exception_stubs:
    dd isr_0
    dd isr_1
    dd isr_2
    dd isr_3
    dd isr_4
    dd isr_5
    dd isr_6
    dd isr_7
    dd isr_8
    dd isr_9
    dd isr_10
    dd isr_11
    dd isr_12
    dd isr_13
    dd isr_14
    dd isr_15
    dd isr_16
    dd isr_17
    dd isr_18
    dd isr_19
    dd isr_20
    dd isr_21
    dd isr_22
    dd isr_23
    dd isr_24
    dd isr_25
    dd isr_26
    dd isr_27
    dd isr_28
    dd isr_29
    dd isr_30
    dd isr_31


section .text

global timer_irq
extern timer_ticks

timer_irq:
    push eax
    inc dword [timer_ticks]
    mov al, 0x20
    out 0x20, al
    pop eax
    iretd
