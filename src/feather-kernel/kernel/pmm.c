#include <kernel/pmm.h>

extern uint32_t _kernel_end;

static uint32_t g_heap_base = 0;
static uint32_t g_heap_curr = 0;
static uint32_t g_total_kb  = 0;

void pmm_init(uint32_t mem_lower_kb, uint32_t mem_upper_kb) {
    g_total_kb  = mem_lower_kb + mem_upper_kb;
    g_heap_base = (((uint32_t)&_kernel_end) + 0xFFF) & ~0xFFF; /* 4 KiB aligned */
    g_heap_curr = g_heap_base;
}

void *kmalloc(size_t size) {
    size = (size + 15) & ~15; /* 16-byte aligned */
    void *ptr = (void *)g_heap_curr;
    g_heap_curr += (uint32_t)size;
    return ptr;
}

uint32_t pmm_total_kb(void) {
    return g_total_kb;
}

uint32_t pmm_used_bytes(void) {
    return g_heap_curr - g_heap_base;
}
