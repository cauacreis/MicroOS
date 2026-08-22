/* =============================================================================
 * MicroOS - gdt.c
 * GDT com segmentos kernel/ring0 e user/ring3 + TSS para transicoes.
 *
 * A TSS existe por um unico motivo aqui: quando uma task em ring 3 sofre
 * interrupcao ou faz syscall, a CPU precisa saber ONDE colocar a pilha do
 * kernel. Isso e o par ss0/esp0 da TSS, atualizado a cada troca de contexto.
 * ============================================================================ */
#include <mos/gdt.h>
#include <mos/types.h>
#include <mos/kernel.h>

typedef struct {
    u16 limit_lo, base_lo;
    u8  base_mid;
    u8  access;
    u8  granularity;               /* flags nos bits altos                 */
    u8  base_hi;
} __attribute__((packed)) gdt_entry_t;

typedef struct {
    u16 limit;
    u32 base;
} __attribute__((packed)) gdtr_t;

/* Estrutura minima da TSS x86 (o hardware so usa os primeiros campos). */
typedef struct {
    u32 prev, esp0, ss0, esp1, ss1, esp2, ss2, cr3;
    u32 eip, eflags, eax, ecx, edx, ebx, esp, ebp, esi, edi;
    u32 es, cs, ss, ds, fs, gs, ldtr;
    u16 iopb_off, iomap_base_pad;
} __attribute__((packed, aligned(4))) tss_t;

static gdt_entry_t gdt[6];
static gdtr_t      gdtr;
static tss_t       tss;

static void gdt_set(int i, u32 base, u32 limit, u8 access, u8 gran) {
    gdt[i].limit_lo = (u16)(limit & 0xFFFF);
    gdt[i].base_lo  = (u16)(base & 0xFFFF);
    gdt[i].base_mid = (u8)((base >> 16) & 0xFF);
    gdt[i].access   = access;
    gdt[i].granularity = (u8)(((gran & 0xF0) | ((limit >> 16) & 0x0F)));
    gdt[i].base_hi  = (u8)((base >> 24) & 0xFF);
}

void tss_set_esp0(u32 esp0) {
    tss.esp0 = esp0;
    tss.ss0  = SEL_KDATA;
}

void gdt_install(void) {
    memset(gdt, 0, sizeof(gdt));
    memset(&tss, 0, sizeof(tss));

    gdt_set(0, 0, 0x00000000, 0x00, 0x00);  /* nulo                        */
    gdt_set(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);  /* ring0 codigo (exec/read)    */
    gdt_set(2, 0, 0xFFFFFFFF, 0x92, 0xCF);  /* ring0 dados  (read/write)   */
    gdt_set(3, 0, 0xFFFFFFFF, 0xFA, 0xCF);  /* ring3 codigo                */
    gdt_set(4, 0, 0xFFFFFFFF, 0xF2, 0xCF);  /* ring3 dados                 */

    /* Descritor de TSS: type=0x89 (presente, 32-bit, disponivel)          */
    u32 tss_base = (u32)&tss;
    gdt_set(5, tss_base, (u32)sizeof(tss) - 1, 0x89, 0x00);

    gdtr.limit = (u16)(sizeof(gdt) - 1);
    gdtr.base  = (u32)gdt;

    /* Recarrega todos os seletores: salto far obrigatorio para CS         */
    __asm__ volatile(
        "lgdt %1\n"
        "ljmp $0x08, $1f\n"
        "1:\n"
        "movl %%eax, %%ds\n"
        "movl %%eax, %%es\n"
        "movl %%eax, %%fs\n"
        "movl %%eax, %%gs\n"
        "movl %%eax, %%ss\n"
        : : "a"(SEL_KDATA), "m"(gdtr));

    /* Sem bitmap de I/O: processos ring3 nao podem tocar portas de HW     */
    tss.iopb_off = (u16)sizeof(tss);
    __asm__ volatile("ltr %%ax" : : "a"(SEL_TSS));
}
