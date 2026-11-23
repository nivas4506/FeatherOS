#include "idt.h"
#include "io.h"
#include <kernel/vga.h>
#include <libk/string.h>

struct idt_entry {
    uint16_t base_low;
    uint16_t sel;
    uint8_t  always0;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr idtp;
static volatile uint32_t g_ticks = 0;

/* Keyboard ring buffer */
#define KBD_BUF_SIZE 128
static volatile char kbd_buf[KBD_BUF_SIZE];
static volatile uint8_t kbd_head = 0;
static volatile uint8_t kbd_tail = 0;
static volatile int kbd_shift = 0;

static const char scancode_normal[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,'\\','z','x','c','v','b','n','m',',','.','/',0,
    '*',0,' ',0
};

static const char scancode_shift[128] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,'A','S','D','F','G','H','J','K','L',':','"','~',
    0,'|','Z','X','C','V','B','N','M','<','>','?',0,
    '*',0,' ',0
};

extern void idt_load(uint32_t ptr);
extern void isr0(void);  extern void isr1(void);  extern void isr2(void);  extern void isr3(void);
extern void isr4(void);  extern void isr5(void);  extern void isr6(void);  extern void isr7(void);
extern void isr8(void);  extern void isr9(void);  extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void); extern void isr15(void);
extern void isr16(void); extern void isr17(void); extern void isr18(void); extern void isr19(void);
extern void isr20(void); extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void); extern void isr27(void);
extern void isr28(void); extern void isr29(void); extern void isr30(void); extern void isr31(void);
extern void irq0(void);  extern void irq1(void);  extern void irq2(void);  extern void irq3(void);
extern void irq4(void);  extern void irq5(void);  extern void irq6(void);  extern void irq7(void);
extern void irq8(void);  extern void irq9(void);  extern void irq10(void); extern void irq11(void);
extern void irq12(void); extern void irq13(void); extern void irq14(void); extern void irq15(void);

static void idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags) {
    idt[num].base_low  = base & 0xFFFF;
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].sel       = sel;
    idt[num].always0   = 0;
    idt[num].flags     = flags;
}

static void pic_remap(void) {
    outb(0x20, 0x11); io_wait();
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait(); /* Master PIC offset 32 */
    outb(0xA1, 0x28); io_wait(); /* Slave PIC offset 40 */
    outb(0x21, 0x04); io_wait();
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();
    outb(0xA1, 0x01); io_wait();
    outb(0x21, 0xFC); /* Unmask IRQ0 (PIT) & IRQ1 (Keyboard) */
    outb(0xA1, 0xFF);
}

static void pit_init(uint32_t hz) {
    uint32_t divisor = 1193180 / hz;
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

void isr_handler(struct regs *r) {
    vga_setcolor(vga_entry_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK));
    kprintf("\n[KERNEL EXCEPTION] int=%u err=%u eip=0x%x\n", r->int_no, r->err_code, r->eip);
    for (;;) __asm__ volatile ("cli; hlt");
}

void irq_handler(struct regs *r) {
    if (r->int_no == 32) {
        g_ticks++;
    } else if (r->int_no == 33) {
        uint8_t sc = inb(0x60);
        if (sc == 0x2A || sc == 0x36) {
            kbd_shift = 1;
        } else if (sc == 0xAA || sc == 0xB6) {
            kbd_shift = 0;
        } else if (!(sc & 0x80) && sc < 128) {
            char c = kbd_shift ? scancode_shift[sc] : scancode_normal[sc];
            if (c) {
                uint8_t next = (uint8_t)((kbd_head + 1) % KBD_BUF_SIZE);
                if (next != kbd_tail) {
                    kbd_buf[kbd_head] = c;
                    kbd_head = next;
                }
            }
        }
    }

    if (r->int_no >= 40) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

uint32_t timer_get_ticks(void) {
    return g_ticks;
}

int keyboard_getchar(void) {
    /* Also poll COM1 serial input so serial console works in headless/stdio QEMU */
    if (inb(0x3FD) & 0x01) {
        char sc = (char)inb(0x3F8);
        if (sc == '\r') sc = '\n';
        return (int)(unsigned char)sc;
    }
    if (kbd_head == kbd_tail) return -1;
    char c = kbd_buf[kbd_tail];
    kbd_tail = (uint8_t)((kbd_tail + 1) % KBD_BUF_SIZE);
    return (int)(unsigned char)c;
}

void idt_init(void) {
    idtp.limit = (sizeof(struct idt_entry) * 256) - 1;
    idtp.base  = (uint32_t)&idt;
    memset(&idt, 0, sizeof(idt));

    pic_remap();

    void (*isrs[32])(void) = {
        isr0, isr1, isr2, isr3, isr4, isr5, isr6, isr7,
        isr8, isr9, isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31
    };
    for (int i = 0; i < 32; i++) {
        idt_set_gate((uint8_t)i, (uint32_t)isrs[i], 0x08, 0x8E);
    }

    void (*irqs[16])(void) = {
        irq0, irq1, irq2, irq3, irq4, irq5, irq6, irq7,
        irq8, irq9, irq10, irq11, irq12, irq13, irq14, irq15
    };
    for (int i = 0; i < 16; i++) {
        idt_set_gate((uint8_t)(32 + i), (uint32_t)irqs[i], 0x08, 0x8E);
    }

    idt_load((uint32_t)&idtp);
    pit_init(100); /* 100 Hz system tick */
    __asm__ volatile ("sti");
}
