#ifndef FEATHER_PMM_H
#define FEATHER_PMM_H

#include <stddef.h>
#include <stdint.h>

void pmm_init(uint32_t mem_lower_kb, uint32_t mem_upper_kb);
void *kmalloc(size_t size);
uint32_t pmm_total_kb(void);
uint32_t pmm_used_bytes(void);

#endif
