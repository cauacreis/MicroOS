/* =============================================================================
 * MicroOS - vmm.h
 * Virtual Memory Manager: paginacao x86 de 32 bits.
 *
 * Estrategia educacional: TODA a RAM disponivel (ate 256 MiB) e
 * identidade-mapeada (virt == fisico) com privilegio ring0 em TODOS os page
 * directories. O kernel enxerga qualquer memoria fisica direto pela
 * identidade - isso simplifica MUITO carregador de processos e metadados.
 *
 * Isolamento entre processos vem do que NAO esta acessivel em ring3:
 * as PDEs globais sao supervisor-only, e cada task so recebe mapeamentos
 * proprios nas faixas altas:
 *
 *   0x00000000..identity_top    RAM inteira (ring0 apenas)
 *   0x40000000                  imagem userland da task
 *   0x60000000                  blob "argv" entregue a task recem-nascida
 *   0xBFF00000..0xC0000000      pilha userland de 16 KiB
 * ============================================================================ */
#ifndef MOS_VMM_H
#define MOS_VMM_H

#include <mos/types.h>

#define PAGE_SIZE        4096u

#define VMM_PRESENT      (1u << 0)
#define VMM_WRITE        (1u << 1)
#define VMM_USER         (1u << 2)

#define MAX_IDENTITY_MB  256u        /* teto do mapeamento identidade       */
#define USER_BASE        0x40000000u /* onde binarios userland carregam     */
#define USER_STACK_TOP   0xC0000000u /* pilha userland cresce para baixo    */
#define USER_STACK_BYTES (16u * PAGE_SIZE)
#define ARG_BASE         0x60000000u /* blob passado a task recem-nascida   */

void vmm_init(u32 identity_bytes);   /* monta PD global e liga paging       */
u32  vmm_identity_bytes(void);

/* Cria um PD novo copiando as PDEs globais do kernel. Retorna endereco FISICO. */
u32  vmm_new_user_pd(void);
void vmm_destroy_pd(u32 pd_phys);    /* libera PTs + frames de usuario      */

void vmm_map_page(u32 pd_phys, u32 vaddr, u32 paddr, u32 flags);
void vmm_unmap_page(u32 pd_phys, u32 vaddr);
bool vmm_is_mapped(u32 pd_phys, u32 vaddr);
u32  vmm_virt2phys(u32 pd_phys, u32 vaddr); /* frame fisico ou 0             */

#endif /* MOS_VMM_H */
