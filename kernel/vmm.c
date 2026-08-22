/* =============================================================================
 * MicroOS - vmm.c
 * Paginacao x86 32-bit: PD/PT de dois niveis.
 *
 * O "PD global" do kernel identidade-mapeia toda a RAM rastreavel pelo PMM
 * (supervisor-only). Todo page directory de task comeca como uma copia das
 * PDEs globais e depois ganha mapeamentos proprios nas faixas userland.
 * Como a identidade cobre toda a RAM fisica, o kernel manipula QUALQUER
 * tabela/pagina diretamente pelo proprio endereco fisico. Simples e seguro
 * o suficiente para estudo; producao usaria higher-half + janelas temporarias.
 * ============================================================================ */
#include <mos/vmm.h>
#include <mos/pmm.h>
#include <mos/kernel.h>
#include <mos/console.h>

static u32 identity_bytes;
static u32 identity_pdes;              /* quantas PDEs globais (4MB cada)   */

/* PD global + as tabelas que ele referencia ficam na .bss do kernel
   (dentro da regiao identidade). 64 PTs x 4KB = 256KB para ate 256MB.     */
static u32 boot_pd[1024] __attribute__((aligned(PAGE_SIZE)));
static u32 boot_pts[MAX_IDENTITY_MB / 4][1024] __attribute__((aligned(PAGE_SIZE)));

static inline void cr3_reload(u32 pd_phys) {
    __asm__ volatile("movl %0, %%cr3" : : "r"(pd_phys));
}

static inline void invlpg(u32 vaddr) {
    __asm__ volatile("invlpg (%0)" : : "r"(vaddr) : "memory");
}

void vmm_init(u32 want_bytes) {
    identity_bytes = want_bytes & ~(PAGE_SIZE - 1);
    if (identity_bytes > MAX_IDENTITY_MB << 20)
        identity_bytes = MAX_IDENTITY_MB << 20;
    identity_pdes = (identity_bytes >> 22) + ((identity_bytes & 0x3FFFFF) ? 1 : 0);
    if (identity_pdes > 1024) identity_pdes = 1024;

    for (u32 p = 0; p < identity_pdes; p++) {
        u32 covered = p << 22;
        boot_pd[p] = (u32)boot_pts[p] | VMM_PRESENT | VMM_WRITE;
        for (u32 j = 0; j < 1024; j++) {
            u32 frame = covered + (j << 12);
            boot_pts[p][j] = (frame < identity_bytes)
                             ? (frame | VMM_PRESENT | VMM_WRITE)
                             : 0;
        }
    }

    u32 cr0;
    cr3_reload((u32)boot_pd);
    __asm__ volatile("movl %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("movl %0, %%cr0" : : "r"(cr0 | 0x80000000u)); /* PG=1 */
    kprintf("[vmm] paginacao ativa: %d MiB identidade-mapeados\n",
            identity_bytes >> 20);
}

/* PDEs globais: tudo abaixo da regiao identidade. */
static bool is_global_pde(u32 idx) { return idx < identity_pdes; }

u32 vmm_new_user_pd(void) {
    u32 pd_phys = pmm_alloc();
    if (!pd_phys) return 0;
    u32 *pd = (u32 *)pd_phys;          /* identidade: fisico == virtual    */
    memset(pd, 0, PAGE_SIZE);
    for (u32 i = 0; i < identity_pdes; i++) pd[i] = boot_pd[i];
    return pd_phys;
}

/* Libera apenas o que e EXCLUSIVO da task: PTs e frames das faixas userland.
   As PDEs globais apontam para tabelas compartilhadas e sao preservadas.  */
void vmm_destroy_pd(u32 pd_phys) {
    if (!pd_phys) return;
    u32 *pd = (u32 *)pd_phys;
    for (u32 i = identity_pdes; i < 1024; i++) {
        if (!(pd[i] & VMM_PRESENT)) continue;
        u32 *pt = (u32 *)(pd[i] & ~0xFFFu);
        for (u32 j = 0; j < 1024; j++)
            if (pt[j] & VMM_PRESENT) pmm_free(pt[j] & ~0xFFFu);
        pmm_free((u32)(uintptr_t)pt);
    }
    pmm_free(pd_phys);
}

void vmm_map_page(u32 pd_phys, u32 vaddr, u32 paddr, u32 flags) {
    u32 pde_i = vaddr >> 22, pte_i = (vaddr >> 12) & 0x3FF;
    u32 *pd = (u32 *)pd_phys;

    if (!(pd[pde_i] & VMM_PRESENT)) {
        u32 pt_phys = pmm_alloc();
        if (!pt_phys) panic("vmm_map_page: sem frames para nova page table");
        memset((void *)pt_phys, 0, PAGE_SIZE);
        /* PT de faixa userland precisa USER; PT global ja existe            */
        pd[pde_i] = pt_phys | VMM_PRESENT |
                    (flags & VMM_USER ? VMM_USER | VMM_WRITE : VMM_WRITE);
    }

    u32 *pt = (u32 *)(pd[pde_i] & ~0xFFFu);
    pt[pte_i] = (paddr & ~0xFFFu) | flags;

    if (!is_global_pde(pde_i)) invlpg(vaddr);
}

void vmm_unmap_page(u32 pd_phys, u32 vaddr) {
    u32 pde_i = vaddr >> 22, pte_i = (vaddr >> 12) & 0x3FF;
    u32 *pd = (u32 *)pd_phys;
    if (!(pd[pde_i] & VMM_PRESENT)) return;
    u32 *pt = (u32 *)(pd[pde_i] & ~0xFFFu);
    pt[pte_i] = 0;
    invlpg(vaddr);
}

bool vmm_is_mapped(u32 pd_phys, u32 vaddr) {
    u32 *pd = (u32 *)pd_phys;
    u32 pde_i = vaddr >> 22;
    if (!(pd[pde_i] & VMM_PRESENT)) return false;
    u32 *pt = (u32 *)(pd[pde_i] & ~0xFFFu);
    return (pt[(vaddr >> 12) & 0x3FF] & VMM_PRESENT) != 0;
}

u32 vmm_virt2phys(u32 pd_phys, u32 vaddr) {
    u32 *pd = (u32 *)pd_phys;
    u32 pde_i = vaddr >> 22;
    if (!(pd[pde_i] & VMM_PRESENT)) return 0;
    u32 *pt = (u32 *)(pd[pde_i] & ~0xFFFu);
    u32 pte = pt[(vaddr >> 12) & 0x3FF];
    return (pte & VMM_PRESENT) ? (pte & ~0xFFFu) : 0;
}
