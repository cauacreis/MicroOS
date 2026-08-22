/* =============================================================================
 * MicroOS - syscall.c
 * A fronteira ring3 -> kernel. Gate int 0x80 com DPL=3 na IDT.
 *
 *   eax = numero da syscall | ebx/ecx/edx = argumentos | eax = retorno
 *
 * Syscalls que podem esperar (SEND cheio, RECV vazio) usam laco cooperativo
 * com task_yield(): tentam, cedem a CPU, tentam de novo quando voltarem.
 * ============================================================================ */
#include <mos/syscall.h>
#include <mos/task.h>
#include <mos/ipc.h>
#include <mos/initrd.h>
#include <mos/console.h>
#include <mos/serial.h>
#include <mos/clock.h>
#include <mos/pmm.h>
#include <mos/kernel.h>

static int copy_name_from_user(const char *uptr, char *out, int max) {
    /* Com a identidade global ativa, ponteiros userland sao legiveis aqui.
       Ainda assim limitamos o tamanho para nunca passar de um nome valido. */
    for (int i = 0; i < max - 1; i++) {
        char c = uptr[i];
        out[i] = c;
        if (!c) return i;
    }
    out[max - 1] = 0;
    return max - 1;
}

void syscall_handler(regs_t *r) {
    task_t *cur = current_task;

    /* IMPORTANTE: syscalls de IPC sao de TENTATIVA UNICA (retornam
       IPC_EEMPTY / IPC_EFULL sem esperar). Quem precisa esperar faz o laco
       EM USERLAND alternando com SYS_YIELD - assim nenhuma task fica
       "abandonada" no meio de uma syscall apos uma troca de contexto.     */

    switch (r->eax) {

    case SYS_EXIT:
        task_exit((int)r->ebx);
        r = task_abandon(r);           /* nao retorna mais a esta task      */
        break;

    case SYS_PUTCHAR: {
        char c = (char)r->ebx;
        console_putc(c);
        serial_putc(c);                /* espelha no log serial             */
        r->eax = 0;
        break;
    }

    case SYS_SEND:
        r->eax = (u32)ipc_send((int)r->ebx, (int)r->ecx,
                               (const msg_t *)r->edx);
        break;

    case SYS_RECV:
        /* ATENCAO: o buffer sai em ECX (syscall3 usa b="c"), NAO em edx!   */
        r->eax = (u32)ipc_try_recv((int)r->ebx, (msg_t *)r->ecx);
        break;

    case SYS_YIELD:
        r = task_yield(r);             /* cede; volta depois pelo mesmo caminho */
        break;

    case SYS_SPAWN: {
        char name[INITRD_NAME];
        copy_name_from_user((const char *)r->ebx, name, sizeof(name));
        const initrd_entry_t *e = initrd_find(name, INITRD_EXEC);
        if (!e) { r->eax = (u32)-1; break; }
        int pid = task_spawn(e->name, initrd_data(e), e->size,
                             initrd_base(), initrd_size());
        r->eax = (u32)pid;
        break;
    }

    case SYS_GETPID:
        r->eax = (u32)(cur ? cur->pid : 0);
        break;

    case SYS_UPTIME:
        r->eax = uptime_ms();
        break;

    case SYS_MEMINFO:
        r->eax = pmm_free_bytes() / 1024;
        break;

    default:
        kprintf("[syscall] %d desconhecida (task %d)\n",
                r->eax, cur ? cur->pid : -1);
        r->eax = (u32)-1;
        break;
    }

    /* 'r' pode ter sido substituido por task_yield/task_abandon; o frame
       apontado por ele e o que o stub de interrupcao vai restaurar.        */
}
