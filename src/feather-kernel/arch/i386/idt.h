#ifndef FEATHER_IDT_H
#define FEATHER_IDT_H

#include <stdint.h>

struct regs {
    uint32_t ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags, useresp, ss;
};

void idt_init(void);
uint32_t timer_get_ticks(void);
int keyboard_getchar(void);

#endif
