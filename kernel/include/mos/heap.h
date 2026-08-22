/* =============================================================================
 * MicroOS - heap.h
 * Heap do kernel (kmalloc/kfree) com lista livre first-fit + coalescencia.
 * ============================================================================ */
#ifndef MOS_HEAP_H
#define MOS_HEAP_H

#include <mos/types.h>

#define HEAP_POOL_ADDR 0x00800000u   /* 8 MiB fisico == virtual (identidade) */
#define HEAP_POOL_SIZE (4u * 1024 * 1024)

void heap_init(void);
void *kmalloc(size_t n);
void  kfree(void *p);
void *kcalloc(size_t n);

#endif /* MOS_HEAP_H */
