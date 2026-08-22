/* =============================================================================
 * MicroOS - task.h
 * Processos userland (ring 3), scheduler round-robin e troca de contexto.
 *
 * Modelo de bloqueio educacional: NAO existem estados "blocked" no kernel.
 * Syscalls que esperam (recv em fila vazia, send em fila cheia) entram num
 * laco cooperativo: tentam de novo e chamam task_yield(), cedendo a CPU.
 * Simples de entender e impossivel de esquecer de acordar alguem; o preco
 * e gastar alguns ciclos girando (raro neste sistema).
 * ============================================================================ */
#ifndef MOS_TASK_H
#define MOS_TASK_H

#include <mos/types.h>
#include <mos/idt.h>
#include <mos/ipc.h>

#define TASK_MAX        8
#define KSTACK_ORDER    12               /* 4 KiB                        */
#define KSTACK_SIZE     (1u << KSTACK_ORDER)
#define SCHED_QUANTUM   5                /* ticks por rodada @100Hz      */

enum task_state {
    T_UNUSED = 0,
    T_RUNNABLE,
    T_RUNNING,
    T_ZOMBIE,
};

typedef struct {
    msg_t   q[MSG_QUEUE_SLOTS];          /* fila circular bounded        */
    u8      head, tail, count;
} port_t;

typedef struct task {
    char        name[16];
    int         pid;
    int         state;
    u32         pd_phys;                 /* page directory fisico        */
    u8         *kstack_base;             /* pilha kernel (kmalloc)       */
    regs_t     *ctx;                     /* frame salvo dentro da pilha  */
    int         quantum;

    port_t      ports[PORTS_PER_TASK];

    struct task *next_runnable;          /* anel do scheduler            */
} task_t;

extern task_t tasks[TASK_MAX];
extern task_t *current_task;

void    task_init(void);
/* args_data/args_len: blob extra mapeado em ARG_BASE (argv simplificado). */
int     task_spawn(const char *name, const void *blob, u32 blob_size,
                   const void *args_data, u32 args_len);
void    task_exit(int code);
regs_t *schedule(regs_t *r);             /* chamado no tick do timer     */
regs_t *task_yield(regs_t *r);           /* cedencia cooperativa         */
regs_t *task_abandon(regs_t *r);         /* task morrendo: nunca mais volta */
void    task_reap_zombies(void);

task_t *task_by_pid(int pid);
u32     task_count(void);

#endif /* MOS_TASK_H */
