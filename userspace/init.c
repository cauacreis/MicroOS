/* =============================================================================
 * MicroOS - userspace/init.c
 * PID 1: sobe os servidores do sistema e distribui os pids por mensagens.
 *
 * Este processo e a prova viva do microkernel: o kernel NAO conhece fs_server
 * nem kbd_server - quem monta a "mesa" de servicos e este programa comum,
 * em ring 3, usando exatamente as mesmas syscalls que qualquer app.
 * ============================================================================ */
#include <mosu.h>

void main(void) {
    print("[init] PID 1 subindo servidores do sistema\n");

    /* O daemon idle ocupa o primeiro slot: cede a CPU eternamente e mantem
       o sistema "respirando" mesmo sem carga util.                          */
    int idle_pid = mos_spawn("idle");
    print("[init] daemon idle lancado como PID ");
    print_int(idle_pid);
    putchar_('\n');

    int fs_pid = mos_spawn("fs_server");
    if (fs_pid < 0) { print("[init] ERRO: falha ao lancar fs_server\n"); return; }

    int shell_pid = mos_spawn("shell");
    if (shell_pid < 0) { print("[init] ERRO: falha ao lancar shell\n"); return; }

    int kbd_pid = mos_spawn("kbd_server");
    if (kbd_pid < 0) { print("[init] ERRO: falha ao lancar kbd_server\n"); return; }

    /* Configura os servidores (IPC basico entre processos)                 */
    msg_t m;
    memset(&m, 0, sizeof(m));
    m.type = MSG_CFG_SHELL_PID;
    m.a    = shell_pid;
    mos_send(kbd_pid, KBD_PORT, &m);

    m.type = MSG_CFG_FS_PID;
    m.a    = fs_pid;
    mos_send(shell_pid, SHELL_PORT, &m);

    print("[init] servidores no ar: kbd=");
    print_int(kbd_pid);
    print(" fs=");
    print_int(fs_pid);
    print(" shell=");
    print_int(shell_pid);
    print("\n[init] missao cumprida, encerrando\n");

    /* PID 1 sai; o kernel reaproveita a slot quando der.                   */
}
