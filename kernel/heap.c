/* =============================================================================
 * MicroOS - heap.c
 * Alocador kmalloc/kfree do kernel: lista livre first-fit com coalescencia
 * de blocos vizinhos. Reservatorio fixo dentro da regiao identidade.
 * ============================================================================ */
#include <mos/heap.h>
#include <mos/pmm.h>
#include <mos/console.h>
#include <mos/kernel.h>

#define BLOCK_MAGIC 0x48454C50u        /* "HELP" - ajuda na depuracao       */

typedef struct block {
    u32 magic_size;                    /* magic no byte alto, size no baixo */
    struct block *next;                /* lista ordenada por endereco      */
} block_t;

#define HDR_SIZE   ((u32)sizeof(block_t))
#define SIZE_OF(b) ((b)->magic_size & 0xFFFFFFu)

static block_t *freelist;
static bool inited;

void heap_init(void) {
    /* Garante que ninguem mais recebera os frames do reservatorio         */
    pmm_reserve_range(HEAP_POOL_ADDR, HEAP_POOL_SIZE);

    freelist = (block_t *)HEAP_POOL_ADDR;
    freelist->magic_size = BLOCK_MAGIC | (HEAP_POOL_SIZE - HDR_SIZE);
    freelist->next = NULL;
    inited = true;
    kprintf("[heap] pool de %d KiB em %p\n", HEAP_POOL_SIZE >> 10,
            HEAP_POOL_ADDR);
}

void *kmalloc(size_t n) {
    if (!inited || n == 0 || n > 0xFFFFFF) return NULL;
    n = (n + 3) & ~3u;                 /* alinhamento de 4 bytes            */

    block_t *prev = NULL, *b = freelist;
    while (b) {
        u32 avail = SIZE_OF(b);
        if (avail >= n) {
            /* Sobrou espaco para um bloco novo apos o corte?             */
            if (avail >= n + HDR_SIZE + 16) {
                block_t *rest = (block_t *)((u8 *)b + HDR_SIZE + n);
                rest->magic_size = BLOCK_MAGIC | (avail - n - HDR_SIZE);
                rest->next = b->next;
                b->magic_size = BLOCK_MAGIC | n;
                b->next = rest;
            }
            /* Remove da lista livre                                      */
            if (prev) prev->next = b->next;
            else      freelist  = b->next;
            return (u8 *)b + HDR_SIZE;
        }
        prev = b;
        b = b->next;
    }
    return NULL;                       /* fragmentacao / pool esgotado      */
}

void kfree(void *p) {
    if (!inited || !p) return;
    block_t *b = (block_t *)((u8 *)p - HDR_SIZE);
    if ((b->magic_size >> 24) != (BLOCK_MAGIC >> 24)) return; /* corrupto  */

    /* Reinsere mantendo ordem por endereco para permitir coalescencia     */
    block_t *prev = NULL, *cur = freelist;
    while (cur && cur < b) { prev = cur; cur = cur->next; }
    b->next = cur;
    if (prev) prev->next = b;
    else      freelist  = b;

    /* Merge com proximo se forem contiguos                                */
    if (b->next &&
        (u8 *)b + HDR_SIZE + SIZE_OF(b) == (u8 *)b->next) {
        b->magic_size = BLOCK_MAGIC | (SIZE_OF(b) + HDR_SIZE + SIZE_OF(b->next));
        b->next = b->next->next;
    }
    /* Merge com anterior                                                  */
    if (prev &&
        (u8 *)prev + HDR_SIZE + SIZE_OF(prev) == (u8 *)b) {
        prev->magic_size = BLOCK_MAGIC | (SIZE_OF(prev) + HDR_SIZE + SIZE_OF(b));
        prev->next = b->next;
    }
}

void *kcalloc(size_t n) {
    void *p = kmalloc(n);
    if (p) memset(p, 0, n);
    return p;
}
