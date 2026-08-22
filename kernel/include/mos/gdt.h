/* =============================================================================
 * MicroOS - gdt.h
 * Tabela Global de Descritores + TSS (necessaria para saltar para ring 3).
 * ============================================================================ */
#ifndef MOS_GDT_H
#define MOS_GDT_H

#include <mos/types.h>

#define SEL_KCODE 0x08          /* ring0 codigo                            */
#define SEL_KDATA 0x10          /* ring0 dados                             */
#define SEL_UCODE 0x1B          /* ring3 codigo (0x18 | RPL=3)             */
#define SEL_UDATA 0x23          /* ring3 dados  (0x20 | RPL=3)             */
#define SEL_TSS   0x28

void gdt_install(void);
void tss_set_esp0(u32 esp0);        /* chamado a cada troca p/ task ring3  */

#endif /* MOS_GDT_H */
