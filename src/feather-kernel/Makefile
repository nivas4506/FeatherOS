# FeatherKernel Bare-Metal Freestanding Makefile (OSDev Meaty Skeleton)
CC      := gcc
AS      := gcc
LD      := ld
CFLAGS  := -m32 -ffreestanding -O2 -Wall -Wextra -fno-pic -fno-pie -fno-stack-protector -nostdlib -Iinclude
ASFLAGS := -m32 -c
LDFLAGS := -m elf_i386 -T arch/i386/linker.ld -nostdlib

OUT     := ../../build/featherkernel.elf

OBJS := \
	arch/i386/boot.o \
	arch/i386/gdt_flush.o \
	arch/i386/isr.o \
	arch/i386/gdt.o \
	arch/i386/idt.o \
	kernel/vga.o \
	kernel/pmm.o \
	kernel/kernel.o \
	libk/string.o

.PHONY: all clean

all: $(OUT)

$(OUT): $(OBJS)
	@mkdir -p $(dir $(OUT))
	$(LD) $(LDFLAGS) -o $@ $(OBJS)
	@echo "[✓] Built bare-metal FeatherKernel: $@"

%.o: %.S
	$(AS) $(ASFLAGS) $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(OUT)
