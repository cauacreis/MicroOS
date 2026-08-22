/* =============================================================================
 * MicroOS - userspace/fs_server.c
 * SERVIDOR DE ARQUIVOS em userland - o "driver de FS" do microkernel.
 *
 * O kernel nao sabe nada sobre arquivos: este processo implementa a
 * semantica (abrir, ler, listar) e conversa com os clientes por RPC:
 *
 *   cliente -> send(FS_PORT): {type=FS_OPEN, data="nome"}   resposta a=fd
 *             send(FS_PORT): {type=FS_READ, a=fd}           resposta c=len,
 *                                                            data=chunk
 *             send(FS_PORT): {type=FS_LIST,a=i}             resposta data=nome
 *                                                            b=tamanho | a=-1
 * Toda resposta vai para a porta que o cliente indicou em m.b.
 *
 * Fonte dos dados: a copia do initrd que o kernel entregou em ARG_BASE
 * (o "disco" somente-leitura). Gravacao ficaria aqui como overlay em RAM -
 * exercicio sugerido no README.
 * ============================================================================ */
#include <mosu.h>

typedef struct {
    const char *name;
    u32         size;
    const u8   *data;                /* aponta DENTRO da imagem em ARG_BASE */
} vfile_t;

static vfile_t files[16];
static int     file_count = 0;

static void load_catalog(void) {
    if (!arg_ptr || arg_size < sizeof(initrd_hdr_t)) return;

    const initrd_hdr_t  *hdr = arg_ptr;
    if (hdr->magic != INITRD_MAGIC) {
        print("[fs] initrd com magic invalido!\n");
        return;
    }

    const u8 *base = arg_ptr;
    const initrd_entry_t *entries =
        (const initrd_entry_t *)(base + sizeof(initrd_hdr_t));
    for (u32 i = 0; i < hdr->count && file_count < 16; i++) {
        const initrd_entry_t *e = &entries[i];
        if (e->flags != INITRD_DATA) continue;
        /* O nome vive DENTRO da entrada, que por sua vez esta no blob
           mapeado em ARG_BASE - os ponteiros permanecem validos.           */
        files[file_count].name = e->name;
        files[file_count].size = e->size;
        files[file_count].data = base + e->offset;
        file_count++;
    }
}

/* Cada cliente usa um fd proprio por arquivo aberto                        */
typedef struct { int used, file_idx, pos; } fdslot_t;
static fdslot_t fds[8];

static int find_file(const char *path) {
    for (int i = 0; i < file_count; i++)
        if (!strcmp(files[i].name, path)) return i;
    return -1;
}

static void reply(const msg_t *req, msg_t *resp) {
    memset(resp, 0, sizeof(*resp));
    mos_send((int)req->src, (int)req->b, resp);
}

int main(void) {
    load_catalog();
    print("[fs] servidor de arquivos pronto: ");
    print_int(file_count);
    print(" arquivo(s)\n");

    msg_t req, resp;
    for (;;) {
        if (mos_recv(FS_PORT, &req) != IPC_OK) continue;

        switch (req.type) {

        case FS_OPEN: {
            int idx = find_file(req.data);
            if (idx < 0) { reply(&req, &resp); break; }       /* a=0/-1?   */
            int fd = -1;
            for (int i = 0; i < 8; i++)
                if (!fds[i].used) { fds[i].used = 1; fds[i].file_idx = idx;
                                    fds[i].pos = 0; fd = i; break; }
            memset(&resp, 0, sizeof(resp));
            resp.a = (u32)(fd >= 0 ? fd : -1);
            resp.b = (u32)(idx >= 0 ? files[idx].size : 0);
            reply(&req, &resp);
            break;
        }

        case FS_READ: {
            int fd = (int)req.a;
            memset(&resp, 0, sizeof(resp));
            if (fd < 0 || fd >= 8 || !fds[fd].used) { resp.a = (u32)-1; reply(&req, &resp); break; }
            vfile_t *f = &files[fds[fd].file_idx];
            u32 left = f->size - fds[fd].pos;
            if (left == 0) { resp.c = 0; reply(&req, &resp); break; }
            u32 chunk = left < 20 ? left : 20;
            memcpy(resp.data, f->data + fds[fd].pos, chunk);
            fds[fd].pos += chunk;
            resp.c = chunk;
            reply(&req, &resp);
            break;
        }

        case FS_LIST: {
            int i = (int)req.a;
            memset(&resp, 0, sizeof(resp));
            if (i >= 0 && i < file_count) {
                strncpy(resp.data, files[i].name, sizeof(resp.data) - 1);
                resp.a = i;
                resp.b = files[i].size;
            } else {
                resp.a = (u32)-1;
            }
            reply(&req, &resp);
            break;
        }

        default:                              /* opcao desconhecida        */
            memset(&resp, 0, sizeof(resp));
            resp.a = (u32)-2;
            reply(&req, &resp);
            break;
        }
    }
    return 0;
}
