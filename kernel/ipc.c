/* =============================================================================
 * MicroOS - ipc.c
 * Passagem de mensagens entre processos - o servico central do microkernel.
 * ============================================================================ */
#include <mos/ipc.h>
#include <mos/task.h>
#include <mos/console.h>
#include <mos/kernel.h>

/* Fila global de teclado (propriedade do kernel)                        */
static msg_t key_q[KEY_QUEUE_CAP];
static u8    key_head, key_tail, key_count;



void ipc_init(void) {
    key_head = key_tail = key_count = 0;
}

int ipc_deliver_key(u8 scancode) {
    if (key_count >= KEY_QUEUE_CAP) return -1; /* cheio: tecla perdida     */
    msg_t *m = &key_q[key_tail];
    m->src  = 0;                   /* origem = kernel                      */
    m->type = MSG_KEY;
    m->a    = scancode;
    m->b = m->c = 0;
    memset(m->data, 0, sizeof(m->data));
    key_tail = (u8)((key_tail + 1) % KEY_QUEUE_CAP);
    key_count++;
    return 0;
}

static int try_recv_key(msg_t *out) {
    if (!key_count) return 0;
    *out = key_q[key_head];
    key_head = (u8)((key_head + 1) % KEY_QUEUE_CAP);
    key_count--;
    return 1;
}

int ipc_send(int dst_pid, int dst_port, const msg_t *m) {
    task_t *dst = task_by_pid(dst_pid);
    if (!dst || dst->state == T_UNUSED) return IPC_EBADPID;
    if (dst_port < 0 || dst_port >= PORTS_PER_TASK || dst_port == KEY_PORT)
        return IPC_EBADPORT;

    port_t *p = &dst->ports[dst_port];
    if (p->count >= MSG_QUEUE_SLOTS) return IPC_EFULL;

    /* Copia para dentro da fila com carimbo de origem                     */
    msg_t *slot = &p->q[p->tail];
    *slot        = *m;
    slot->src    = current_task ? current_task->pid : 0;
    p->tail      = (u8)((p->tail + 1) % MSG_QUEUE_SLOTS);
    p->count++;
    return IPC_OK;
}

int ipc_try_recv(int local_port, msg_t *out) {
    if (!current_task) return IPC_EBADPID;
    if (local_port < 0 || local_port >= PORTS_PER_TASK) return IPC_EBADPORT;

    if (local_port == KEY_PORT) return try_recv_key(out) ? IPC_OK : IPC_EEMPTY;

    port_t *p = &current_task->ports[local_port];
    if (!p->count) return IPC_EEMPTY;

    *out    = p->q[p->head];
    p->head = (u8)((p->head + 1) % MSG_QUEUE_SLOTS);
    p->count--;
    return IPC_OK;
}
