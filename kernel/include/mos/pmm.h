/* =============================================================================
 * MicroOS - pmm.h
 * Physical Memory Manager: bitmap de frames de 4 KiB alimentado pelo
 * mmap do Multiboot.
 * ============================================================================ */
#ifndef MOS_PMM_H
#define MOS_PMM_H

#include <mos/types.h>

void pmm_init(u32 mb_magic, u32 mb_info_phys);
u32  pmm_alloc(void);              /* endereco fisico do frame ou 0         */
void pmm_free(u32 paddr);
void pmm_reserve_range(u32 addr, u32 len); /* marca faixa fisica como usada */
u32  pmm_free_bytes(void);
u32  pmm_total_bytes(void);

#endif /* MOS_PMM_H */
