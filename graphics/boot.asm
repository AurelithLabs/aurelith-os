BITS 32

section .multiboot
align 4

dd 0x1BADB002
dd 0x00000007
dd -(0x1BADB002 + 0x00000007)

times 5 dd 0

dd 0
dd 800
dd 600
dd 32

section .bss
align 16
stack_bottom:
resb 16384
stack_top:

section .text
global _start
extern graphics_main

_start:
    cli
    cld
    lgdt [graphics_gdt_pointer]
    jmp 0x08:graphics_ready

graphics_ready:
    mov dx, 0x10
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    mov ss, dx
    mov esp, stack_top
    sub esp, 8
    push ebx
    push eax
    call graphics_main

.stop:
    hlt
    jmp .stop

section .note.GNU-stack noalloc noexec nowrite progbits


section .data
align 8

graphics_gdt:
    dq 0x0000000000000000
    dq 0x00CF9B000000FFFF
    dq 0x00CF93000000FFFF
graphics_gdt_end:

graphics_gdt_pointer:
    dw graphics_gdt_end - graphics_gdt - 1
    dd graphics_gdt

section .text

global graphics_timer_irq
global graphics_fault
extern graphics_ticks

graphics_timer_irq:
    push eax
    inc dword [graphics_ticks]
    mov al, 0x20
    out 0x20, al
    pop eax
    iretd

graphics_fault:
    cli
    mov al, '!'
    out 0xE9, al
.stop:
    hlt
    jmp .stop
