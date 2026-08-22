/* =============================================================================
 * MicroOS - ipc.h
 * Coracao do microkernel: passagem de mensagens entre processos.
 *
 * Modelo: cada task possui 16 portas numeradas; cada porta e uma fila bounded
 * de mensagens de tamanho FIXO que o kernel copia entre espacos de
 * enderecamento, carimbando o pid de origem (src).
 *
 * As mensagens carregam ate MSG_DATA_BYTES de payload INLINE - e por elas
 * que viajam caminhos de arquivo e blocos de conteudo (RPC simplificado,
 * estilo chunked transfer). Simples de entender e suficiente para o escopo.
 *
 * Portas conhecidas:
 *   FS_PORT    = 1  -> servidor de arquivos (requests RPC)
 *   SHELL_PORT = 2  -> teclas traduzidas + config enviada pelo init
 *   KBD_PORT   = 3  -> configuracao do kbd_server
 *   KEY_PORT   = 15 -> pseudo-porta DO KERNEL com scancodos crus (IRQ1)
 * ============================================================================ */
#ifndef MOS_IPC_H
#define MOS_IPC_H

#include <mos/types.h>

#define PORTS_PER_TASK  16
#define MSG_DATA_BYTES  20
#define MSG_QUEUE_SLOTS 16
#define KEY_QUEUE_CAP   64

#define FS_PORT    1
#define SHELL_PORT 2
#define KBD_PORT   3
#define KEY_PORT   15

/* Tipos de mensagem                                                     */
#define MSG_KEY           0x4B455900u   /* 'KEY'                             */
#define MSG_CFG_KBD_PID   0x434B4231u   /* init -> shell: pid do kbd         */
#define MSG_CFG_FS_PID    0x43465331u   /* init -> shell: pid do fs          */
#define MSG_CFG_SHELL_PID 0x43534831u   /* init -> kbd: pid do shell         */

/* Operacoes do servidor de arquivos                                     */
#define FS_OPEN 1                    /* data=path        -> a=fd | -err   */
#define FS_READ 2                    /* a=fd             -> c=len data=.. */
#define FS_LIST 3                    /* a=indice         -> data=nome b=sz*/

/* Codigos de retorno                                                    */
#define IPC_OK       0
#define IPC_EFULL   -1
#define IPC_EEMPTY  -2
#define IPC_EBADPID -3
#define IPC_EBADPORT -4

typedef struct {
    u32 src;                         /* preenchido PELO KERNEL no envio      */
    u32 type;
    u32 a, b, c;
    char data[MSG_DATA_BYTES];
} msg_t;

void ipc_init(void);
int  ipc_send(int dst_pid, int dst_port, const msg_t *m);
int  ipc_try_recv(int local_port, msg_t *out);

/* Chamado pelo shim do teclado (IRQ1): enfileira byte bruto se houver espaco */
int  ipc_deliver_key(u8 scancode);

#endif /* MOS_IPC_H */
