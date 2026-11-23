#include <stdint.h>
#include <kernel/vga.h>
#include <kernel/pmm.h>
#include <libk/string.h>
#include "../arch/i386/gdt.h"
#include "../arch/i386/idt.h"
#include "../arch/i386/io.h"

struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
};

static void read_line(char *buf, size_t max_len) {
    size_t len = 0;
    for (;;) {
        int ch = keyboard_getchar();
        if (ch < 0) {
            __asm__ volatile ("hlt");
            continue;
        }
        char c = (char)ch;
        if (c == '\n') {
            vga_putchar('\n');
            buf[len] = '\0';
            return;
        }
        if (c == '\b' || c == 127) {
            if (len > 0) {
                len--;
                vga_putchar('\b');
            }
            continue;
        }
        if (len + 1 < max_len && c >= 0x20 && c < 0x7F) {
            buf[len++] = c;
            vga_putchar(c);
        }
    }
}

static void run_command(const char *cmd) {
    if (cmd[0] == '\0') return;

    if (strcmp(cmd, "help") == 0) {
        kprintf("FeatherKernel Ring-0 Shell Commands:\n"
                "  help      Show this help message\n"
                "  uname     Display kernel architecture & version\n"
                "  mem       Show Multiboot RAM & kernel heap stats\n"
                "  uptime    Show PIT timer ticks & uptime in seconds\n"
                "  alloc     Test kmalloc() 4 KiB kernel allocation\n"
                "  echo ...  Print text to VGA + COM1 serial\n"
                "  clear     Clear screen\n"
                "  reboot    Reset CPU via PS/2 controller\n"
                "  halt      Halt CPU safely\n");
    } else if (strcmp(cmd, "uname") == 0) {
        kprintf("FeatherKernel 0.1-baremetal i386 (OSDev Meaty Skeleton, Multiboot1)\n");
    } else if (strcmp(cmd, "mem") == 0) {
        kprintf("Detected RAM: %u KB (%u MB)\n", pmm_total_kb(), pmm_total_kb() / 1024);
        kprintf("Kernel Heap:  %u bytes allocated\n", pmm_used_bytes());
    } else if (strcmp(cmd, "uptime") == 0) {
        uint32_t t = timer_get_ticks();
        kprintf("Uptime: %u.%u%u s (%u ticks @ 100 Hz)\n", t / 100, (t % 100) / 10, t % 10, t);
    } else if (strcmp(cmd, "alloc") == 0) {
        void *p = kmalloc(4096);
        kprintf("kmalloc(4096) -> 0x%x (heap used: %u bytes)\n", (uint32_t)p, pmm_used_bytes());
    } else if (strncmp(cmd, "echo ", 5) == 0) {
        kprintf("%s\n", cmd + 5);
    } else if (strcmp(cmd, "clear") == 0) {
        vga_clear();
    } else if (strcmp(cmd, "reboot") == 0) {
        kprintf("Rebooting...\n");
        while (inb(0x64) & 0x02) {}
        outb(0x64, 0xFE);
    } else if (strcmp(cmd, "halt") == 0) {
        kprintf("System halted.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    } else {
        kprintf("Unknown command: '%s' (type 'help')\n", cmd);
    }
}

void kernel_main(uint32_t magic, struct multiboot_info *mbi) {
    vga_init();

    vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK));
    kprintf("==============================================================\n");
    kprintf("   FeatherKernel v0.1 (Bare-Metal OSDev Meaty Skeleton)      \n");
    kprintf("==============================================================\n");
    vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));

    gdt_init();
    kprintf(" [OK] GDT initialized (Ring 0/3 flat segments)\n");

    idt_init();
    kprintf(" [OK] IDT + 8259 PIC + PIT (100 Hz) + PS/2 Keyboard initialized\n");

    if (magic == 0x2BADB002 && mbi && (mbi->flags & 1)) {
        pmm_init(mbi->mem_lower, mbi->mem_upper);
        kprintf(" [OK] Multiboot1 verified | RAM: %u MB\n", pmm_total_kb() / 1024);
    } else {
        pmm_init(640, 65536);
        kprintf(" [OK] PMM initialized (fallback memory map)\n");
    }

    vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK));
    kprintf("\nWelcome to FeatherKernel Ring-0 Shell! Type 'help' for commands.\n\n");
    vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));

    char line[128];
    for (;;) {
        vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK));
        kprintf("feather-k> ");
        vga_setcolor(vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK));
        read_line(line, sizeof(line));
        vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
        run_command(line);
    }
}
