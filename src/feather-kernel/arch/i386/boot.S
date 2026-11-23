/* FeatherKernel Multiboot1 Entry Stub (OSDev Bare Bones / Meaty Skeleton) */
.set ALIGN,    1<<0
.set MEMINFO,  1<<1
.set FLAGS,    ALIGN | MEMINFO
.set MAGIC,    0x1BADB002
.set CHECKSUM, -(MAGIC + FLAGS)

.section .multiboot
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM

.section .bss
.align 16
stack_bottom:
.skip 16384 /* 16 KiB kernel stack */
stack_top:

.section .text
.global _start
.type _start, @function
_start:
    mov $stack_top, %esp
    push %ebx /* Multiboot info struct pointer */
    push %eax /* Multiboot magic number */
    call kernel_main

    cli
1:  hlt
    jmp 1b
.size _start, . - _start
