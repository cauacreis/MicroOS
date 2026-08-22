/* =============================================================================
 * MicroOS - initrd.c
 * Acesso read-only a imagem "disco" embutida no kernel pelo build
 * (kernel/initrd.S gerado com .incbin). Formato descrito em initrd.h.
 * ============================================================================ */
#include <mos/initrd.h>
#include <mos/kernel.h>

extern u8 _binary_initrd_start[];
extern u8 _binary_initrd_end[];

const void *initrd_base(void) { return _binary_initrd_start; }
u32         initrd_size(void) {
    return (u32)(_binary_initrd_end - _binary_initrd_start);
}

const initrd_entry_t *initrd_get(u32 idx) {
    const initrd_hdr_t *h = (const initrd_hdr_t *)_binary_initrd_start;
    if (h->magic != INITRD_MAGIC || idx >= h->count) return NULL;
    return (const initrd_entry_t *)(_binary_initrd_start +
                                    sizeof(initrd_hdr_t)) + idx;
}

const initrd_entry_t *initrd_find(const char *name, u32 flags_filter) {
    const initrd_hdr_t *h = (const initrd_hdr_t *)_binary_initrd_start;
    if (h->magic != INITRD_MAGIC) return NULL;
    for (u32 i = 0; i < h->count; i++) {
        const initrd_entry_t *e = initrd_get(i);
        if (flags_filter && e->flags != flags_filter) continue;
        if (!strncmp(e->name, name, INITRD_NAME)) return e;
    }
    return NULL;
}

const void *initrd_data(const initrd_entry_t *e) {
    return _binary_initrd_start + e->offset;
}
