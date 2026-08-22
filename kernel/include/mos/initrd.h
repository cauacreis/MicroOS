/* =============================================================================
 * MicroOS - initrd.h
 * Imagem "disco" embutida no kernel pelo build (initrd.S -> .incbin).
 * Formato (gerado por tools/mkinitrd.c):
 *
 *   u32 magic = 'IRD!'
 *   u32 count
 *   count x { char name[16]; u32 flags(EXEC|DATA); u32 size; u32 offset; }
 *   blobs ...
 * ============================================================================ */
#ifndef MOS_INITRD_H
#define MOS_INITRD_H

#include <mos/types.h>

#define INITRD_MAGIC  0x21445249u   /* "IRD!" little-endian                 */
#define INITRD_EXEC   1u            /* binario executavel userland          */
#define INITRD_DATA   2u            /* arquivo de dados p/ o fs_server      */
#define INITRD_NAME   16

typedef struct {
    u32 magic;
    u32 count;
} initrd_hdr_t;

typedef struct {
    char name[INITRD_NAME];
    u32  flags;
    u32  size;
    u32  offset;                    /* relativo ao inicio da imagem         */
} initrd_entry_t;

const void *initrd_base(void);
u32         initrd_size(void);

/* Procura entrada pelo nome. flags_filter: 0 = qualquer. */
const initrd_entry_t *initrd_find(const char *name, u32 flags_filter);
const initrd_entry_t *initrd_get(u32 idx);
const void           *initrd_data(const initrd_entry_t *e);

#endif /* MOS_INITRD_H */
