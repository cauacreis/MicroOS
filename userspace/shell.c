/* =============================================================================
 * MicroOS - userspace/shell.c
 * Shell interativo. Tudo que ele faz passa por IPC:
 *
 *   - teclas chegam do kbd_server na SHELL_PORT
 *   - comandos de arquivo viram RPC para o fs_server (FS_PORT)
 *
 * O kernel nao conhece nenhum desses servicos: este programa e userland puro.
 * ============================================================================ */
#include <mosu.h>

#define LINE_MAX 96

static int fs_pid = -1;

/* RPC generico: envia pedido, espera resposta na porta 5 desta task        */
#define MY_RPC_PORT 5

static int rpc(msg_t *req, msg_t *resp) {
    req->src = 0;
    req->b   = MY_RPC_PORT;              /* onde quero a resposta            */
    if (mos_send(fs_pid, FS_PORT, req) != IPC_OK) return -1;
    return mos_recv(MY_RPC_PORT, resp);
}

static void cmd_ls(void) {
    print("arquivos:\n");
    for (int i = 0;; i++) {
        msg_t q, r;
        memset(&q, 0, sizeof(q));
        q.type = FS_LIST;
        q.a    = i;
        if (rpc(&q, &r) != IPC_OK || (int)r.a < 0) break;
        print("  ");
        print(r.data);
        print("  (");
        print_u(r.b);
        print(" bytes)\n");
    }
}

static void cmd_cat(const char *path) {
    if (!*path) { print("uso: cat <arquivo>\n"); return; }

    msg_t q, r;
    memset(&q, 0, sizeof(q));
    strncpy(q.data, path, sizeof(q.data) - 1);
    q.type = FS_OPEN;
    if (rpc(&q, &r) != IPC_OK || (int)r.a < 0) {
        print("cat: arquivo nao encontrado\n");
        return;
    }
    u32 fd = r.a;

    for (;;) {
        memset(&q, 0, sizeof(q));
        q.type = FS_READ;
        q.a    = fd;
        if (rpc(&q, &r) != IPC_OK || (int)r.c <= 0) break;
        for (u32 i = 0; i < r.c; i++) putchar_(r.data[i]);
        if ((int)r.c > 0 && (int)r.c < 20) break;      /* fim do arquivo     */
    }
    putchar_('\n');
}

static void exec_line(char *line) {
    /* remove espacos iniciais                                              */
    while (*line == ' ') line++;
    if (!*line) return;

    char *arg = line;
    while (*arg && *arg != ' ') arg++;
    if (*arg) { *arg = 0; arg++; }
    while (*arg == ' ') arg++;

    if (!strcmp(line, "ajuda") || !strcmp(line, "help")) {
        print("comandos:\n"
              "  ajuda          esta lista\n"
              "  ls             lista arquivos do ramfs\n"
              "  cat <arq>      mostra um arquivo\n"
              "  eco <texto>    repete o texto\n"
              "  mem            memoria livre (KiB)\n"
              "  tempo          ms desde o boot\n"
              "  pid            pid deste shell\n"
              "  limpar         limpa a tela\n");
    } else if (!strcmp(line, "ls")) {
        cmd_ls();
    } else if (!strcmp(line, "cat")) {
        cmd_cat(arg);
    } else if (!strcmp(line, "eco") || !strcmp(line, "echo")) {
        print(arg); putchar_('\n');
    } else if (!strcmp(line, "mem")) {
        print("livre: "); print_u(mos_free_kb()); print(" KiB\n");
    } else if (!strcmp(line, "tempo") || !strcmp(line, "uptime")) {
        print_u(mos_uptime_ms()); print(" ms desde o boot\n");
    } else if (!strcmp(line, "pid")) {
        print("shell pid: "); print_int(mos_getpid()); putchar_('\n');
    } else if (!strcmp(line, "limpar") || !strcmp(line, "clear")) {
        print("\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n");
    } else {
        print("comando desconhecido: ");
        print(line);
        print("  (tente 'ajuda')\n");
    }
}

int main(void) {
    msg_t m;

    /* Config vinda do init: pid do fs_server                               */
    mos_recv(SHELL_PORT, &m);
    if (m.type == MSG_CFG_FS_PID) fs_pid = (int)m.a;

    print("\n[microos] shell pronto. digite 'ajuda' e Enter.\n");

    static char line[LINE_MAX];
    int len = 0;

    print("microos> ");
    for (;;) {
        if (mos_recv(SHELL_PORT, &m) != IPC_OK || m.type != MSG_KEY) continue;

        char c = (char)m.a;
        if (c == '\b') {
            if (len > 0) { len--; print("\b \b"); }
            continue;
        }
        if (c == '\n') {
            line[len] = 0;
            putchar_('\n');
            exec_line(line);
            len = 0;
            print("microos> ");
            continue;
        }
        if (c >= 32 && len < LINE_MAX - 1) {
            line[len++] = c;
            putchar_(c);                   /* eco local                      */
        }
    }
    return 0;
}
