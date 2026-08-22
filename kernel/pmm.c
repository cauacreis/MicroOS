/* =============================================================================
 * MicroOS - pmm.c
 * Physical Memory Manager: bitmap de frames de 4 KiB.
 *
 * Fonte da verdade: o mapa de memoria (mmap) que o bootloader Multiboot
 * entrega. Bit=1 significa frame OCUPADO. Comecamos com tudo ocupado e
 * liberamos apenas as regioes que o mmap declara disponiveis - assim o que
 * o mapa nao mencionar (BIOS, buracos de hardware) fica reservado por padrao.
 * ============================================================================ */
#include <mos/pmm.h>
#include <mos/multiboot.h>
#include <mos/vmm.h>
#include <mos/kernel.h>
#include <mos/console.h>

#define FRAME          PAGE_SIZE
#define PMM_FLOOR      0x00100000u              /* abaixo de 1MiB: sagrado */
#define MAX_RAM        (256u * 1024 * 1024)     /* teto suportado          */

/* 64 KiB de bitmap = 512K frames = 2 GiB de capacidade teorica.           */
static u8  bitmap[64 * 1024];
static u32 frames_total;               /* frames representados             */
static u32 frames_used;

extern u8 kernel_end[];                /* do linker.ld                     */

static inline void bit_set(u32 f)   { bitmap[f >> 3] |=  (u8)(1u << (f & 7)); }
static inline void bit_clear(u32 f) { bitmap[f >> 3] &= ~(u8)(1u << (f & 7)); }
static inline bool bit_get(u32 f)   { return bitmap[f >> 3] & (1u << (f & 7)); }

/* Marca [start,end) como ocupada (alinhando para dentro). */
static void reserve(u32 start, u32 end) {
    u32 f = (start + FRAME - 1) / FRAME;
    u32 e = end / FRAME;
    for (; f < e && f < frames_total; f++)
        if (!bit_get(f)) { bit_set(f); frames_used++; }
}

/* Marca [start,end) como livre (alinhando para dentro). */
static void release(u32 start, u32 end) {
    u32 f = (start + FRAME - 1) / FRAME;
    u32 e = end / FRAME;
    for (; f < e && f < frames_total; f++)
        if (bit_get(f)) { bit_clear(f); frames_used--; }
}

void pmm_init(u32 mb_magic, u32 mb_info_phys) {
    if (mb_magic != MB_BOOT_MAGIC || !mb_info_phys)
        panic("PMM: sem informacoes validas do bootloader");

    struct multiboot_info *mbi = (struct multiboot_info *)mb_info_phys;
    if (!(mbi->flags & MB_FLAG_MMAP))
        panic("PMM: bootloader nao entregou mmap");

    /* Passada 1: descobre o topo real da RAM rastreavel                   */
    struct multiboot_mmap_entry *m =
        (struct multiboot_mmap_entry *)mbi->mmap_addr;
    struct multiboot_mmap_entry *end =
        (struct multiboot_mmap_entry *)(mbi->mmap_addr + mbi->mmap_length);
    u32 ram_top = PMM_FLOOR;

    for (; m < end;
         m = (struct multiboot_mmap_entry *)((u32)m + m->size + 4)) {
        if (m->type != 1) continue;
        u64 e = m->addr + m->len;
        if (e > MAX_RAM) e = MAX_RAM;
        if (e > ram_top) ram_top = (u32)e;
    }

    frames_total = ram_top / FRAME;
    frames_used  = frames_total;       /* tudo ocupado ate prova em contrario */
    memset(bitmap, 0xFF, sizeof(bitmap));

    /* Passada 2: libera as regioes tipo-1 ("available") do firmware       */
    m = (struct multiboot_mmap_entry *)mbi->mmap_addr;
    for (; m < end;
         m = (struct multiboot_mmap_entry *)((u32)m + m->size + 4)) {
        if (m->type != 1) continue;
        u64 s = m->addr, e = m->addr + m->len;
        if (e > ram_top) e = ram_top;
        if (s < PMM_FLOOR) s = PMM_FLOOR;
        if (s >= e) continue;
        release((u32)s, (u32)e);
    }

    /* O proprio kernel (+ initrd embutido) nunca pode ser entregue        */
    reserve(0x100000, (u32)kernel_end);

    kprintf("[pmm] %d MiB de RAM | %d KiB livres\n",
            (frames_total * FRAME) >> 20,
            ((frames_total - frames_used) * FRAME) >> 10);
}

u32 pmm_alloc(void) {
    static u32 hint = 0;               /* alocacao "next fit" simples       */
    for (u32 i = 0; i < frames_total; i++) {
        u32 f = (hint + i) % frames_total;
        if (!bit_get(f)) {
            bit_set(f);
            frames_used++;
            hint = (f + 1) % frames_total;
            return f * FRAME;
        }
    }
    return 0;                          /* sem memoria fisica                */
}

void pmm_free(u32 paddr) {
    u32 f = paddr / PAGE_SIZE;
    if (bit_get(f)) { bit_clear(f); frames_used--; }
}

void pmm_reserve_range(u32 addr, u32 len) { reserve(addr, addr + len); }

u32 pmm_free_bytes(void)  { return (frames_total - frames_used) * FRAME; }
u32 pmm_total_bytes(void) { return frames_total * FRAME; }
