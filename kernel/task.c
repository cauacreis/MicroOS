/* =============================================================================
 * MicroOS - task.c
 * Processos userland em ring 3 e o scheduler round-robin.
 *
 * TROCA DE CONTEXTO - a ideia central:
 * Toda vez que uma interrupcao/syscall atinge uma task, o stub de assembly
 * empilha um frame regs_t completo NA PILHA KERNEL DA TASK e entrega o
 * ponteiro para interrupt_handler(). Se o scheduler decidir trocar, basta:
 *   1. salvar current->ctx = ponteiro desse frame
 *   2. escolher a proxima task, recarregar CR3 e esp0 da TSS
 *   3. devolver ao assembly o PONTEIRO DO FRAME SALVO da proxima task
 * O epilogo do stub faz "mov %eax,%esp" e desempilha - sem nenhum codigo
 * especial para "iniciar" uma task nova: o primeiro frame dela e construido
 * a mao dentro de task_spawn() com o mesmo formato.
 * ============================================================================ */
#include <mos/task.h>
#include <mos/vmm.h>
#include <mos/heap.h>
#include <mos/pmm.h>
#include <mos/gdt.h>
#include <mos/kernel.h>
#include <mos/console.h>

task_t  tasks[TASK_MAX];
task_t *current_task = NULL;
static int next_pid = 1;

void task_init(void) {
    memset(tasks, 0, sizeof(tasks));
    current_task = NULL;
    next_pid     = 1;
}

task_t *task_by_pid(int pid) {
    for (int i = 0; i < TASK_MAX; i++)
        if (tasks[i].pid == pid && tasks[i].state != T_UNUSED) return &tasks[i];
    return NULL;
}

u32 task_count(void) {
    u32 n = 0;
    for (int i = 0; i < TASK_MAX; i++)
        if (tasks[i].state != T_UNUSED && tasks[i].state != T_ZOMBIE) n++;
    return n;
}

/* -----------------------------------------------------------------------------
 * task_spawn: cria endereco virtual da task, carrega o binario flat,
 * monta o primeiro frame de execucao e deixa tudo pronto p/ o scheduler.
 *
 * Layout montado:
 *   USER_BASE ..            imagem do binario (text+rodata+data)
 *   ARG_BASE  ..            copia do initrd inteiro (argv simplificado)
 *   pilha userland 16KiB    zerada, abaixo de USER_STACK_TOP
 * --------------------------------------------------------------------------- */
int task_spawn(const char *name, const void *blob, u32 blob_size,
               const void *args_data, u32 args_len) {
    if (!name || !blob || blob_size == 0 || blob_size > 256 * 1024)
        return -1;
    int slot = -1;
    for (int i = 0; i < TASK_MAX; i++)
        if (tasks[i].state == T_UNUSED) { slot = i; break; }
    if (slot < 0) return -1;

    u32 pd = vmm_new_user_pd();
    if (!pd) return -1;

    /* --- cabecalho USEX: separa "bytes de arquivo" de "memoria total" ----
       Gerado por userspace/header.S e linkado no inicio de todo binario:
         u32 magic='USEX' | entry_off | file_len | mem_len
       A distincao e a mesma dos program headers ELF (filesz vs memsz):
       text/rodata/data existem no arquivo; a .bso so existe na memoria.
       Sem cabecalho valido, tratamos o blob inteiro como imagem crua.     */
    u32 entry_off = 0, file_len = blob_size, mem_len = blob_size;
    if (blob_size >= 16) {
        const u32 *h = (const u32 *)blob;
        if (h[0] == 0x58455355u) {                 /* magic "USEX"          */
            entry_off = h[1];
            file_len  = h[2];
            mem_len   = h[3];
            if (file_len > blob_size || mem_len < file_len ||
                entry_off >= mem_len || mem_len > 256 * 1024)
                goto fail;
        }
    }

    /* --- imagem: mapea mem_len inteira; so copia file_len ----------------*/
    u32 img_frames = (mem_len + PAGE_SIZE - 1) / PAGE_SIZE;
    for (u32 f = 0; f < img_frames; f++) {
        u32 frame = pmm_alloc();
        if (!frame) goto fail;
        memset((void *)frame, 0, PAGE_SIZE);       /* identidade: direto    */
        u32 off = f * PAGE_SIZE;                   /* bss ja nasce zerada   */
        if (off < file_len) {
            memcpy((void *)frame, (const u8 *)blob + off,
                   file_len - off >= PAGE_SIZE ? PAGE_SIZE : file_len - off);
        }
        vmm_map_page(pd, USER_BASE + off, frame,
                     VMM_PRESENT | VMM_WRITE | VMM_USER);
    }

    /* --- "argv": copia do initrid visivel em ARG_BASE --------------------*/
    if (args_data && args_len) {
        u32 arg_frames = (args_len + PAGE_SIZE - 1) / PAGE_SIZE;
        for (u32 f = 0; f < arg_frames; f++) {
            u32 frame = pmm_alloc();
            if (!frame) goto fail;
            memset((void *)frame, 0, PAGE_SIZE);
            memcpy((void *)frame, (const u8 *)args_data + f * PAGE_SIZE,
                   args_len - f * PAGE_SIZE >= PAGE_SIZE
                       ? PAGE_SIZE : args_len - f * PAGE_SIZE);
            vmm_map_page(pd, ARG_BASE + f * PAGE_SIZE, frame,
                         VMM_PRESENT | VMM_USER);
        }
    }

    /* --- pilha userland ---------------------------------------------------*/
    for (u32 off = 0; off < USER_STACK_BYTES; off += PAGE_SIZE) {
        u32 frame = pmm_alloc();
        if (!frame) goto fail;
        memset((void *)frame, 0, PAGE_SIZE);
        vmm_map_page(pd, USER_STACK_TOP - USER_STACK_BYTES + off, frame,
                     VMM_PRESENT | VMM_WRITE | VMM_USER);
    }

    /* --- estruturas kernel -------------------------------------------------*/
    task_t *t = &tasks[slot];
    memset(t, 0, sizeof(*t));
    strncpy(t->name, name, sizeof(t->name) - 1);
    t->pid         = next_pid++;
    t->pd_phys     = pd;
    t->kstack_base = kcalloc(KSTACK_SIZE);
    if (!t->kstack_base) goto fail;

    /* Primeiro frame "falso" no topo da pilha kernel                        */
    regs_t *r = (regs_t *)(t->kstack_base + KSTACK_SIZE - sizeof(regs_t));
    r->ds = r->es = r->fs = r->gs = SEL_UDATA;
    r->cs = SEL_UCODE;
    r->ss = SEL_UDATA;
    r->eip    = USER_BASE + entry_off; /* _start vem apos o header USEX      */
    r->uesp   = USER_STACK_TOP;        /* push cresce para baixo             */
    r->eflags = 0x202;                 /* IF=1 + bit reservado obrigatorio   */
    r->eax    = 0;                     /* ecx/edx recebem o blob de argv     */
    r->ecx    = args_len;
    r->edx    = args_data ? ARG_BASE : 0;

    t->ctx     = r;
    t->state   = T_RUNNABLE;
    t->quantum = SCHED_QUANTUM;
    kprintf("[spawn] '%s' = PID %d pronto\n", name, t->pid);
    return t->pid;

fail:
    vmm_destroy_pd(pd);
    return -1;
}

/* Liberacao diferida: roda no contexto de OUTRA task, quando e seguro.     */
void task_reap_zombies(void) {
    for (int i = 0; i < TASK_MAX; i++) {
        task_t *t = &tasks[i];
        if (t->state != T_ZOMBIE) continue;
        if (t->pd_phys) vmm_destroy_pd(t->pd_phys);
        if (t->kstack_base) kfree(t->kstack_base);
        memset(t, 0, sizeof(*t));
    }
}

/* -----------------------------------------------------------------------------
 * Scheduler: chamado em TODO tick do timer com o frame da task interrompida.
 * Round-robin com quantum; se nao houver outra task rodavel, segue em frente.
 * --------------------------------------------------------------------------- */
static task_t *pick_next(task_t *cur) {
    int start = cur ? ((uintptr_t)(cur - tasks)) : TASK_MAX - 1;
    for (int k = 1; k <= TASK_MAX; k++) {
        task_t *cand = &tasks[(start + k) % TASK_MAX];
        if (cand->state == T_RUNNABLE) return cand;
    }
    return NULL;
}

regs_t *schedule(regs_t *r) {
    if (current_task) current_task->ctx = r;

    task_reap_zombies();

    if (current_task && current_task->state == T_RUNNING &&
        --current_task->quantum > 0)
        return r;                      /* quantum ainda valido              */

    task_t *next = pick_next(current_task);
    if (!next || next == current_task) {
        if (current_task) { current_task->quantum = SCHED_QUANTUM; return r; }
        return r;                      /* nada a fazer (boot/idle)          */
    }

    if (current_task && current_task->state == T_RUNNING)
        current_task->state = T_RUNNABLE;

    next->state   = T_RUNNING;
    next->quantum = SCHED_QUANTUM;

    tss_set_esp0((u32)(next->kstack_base + KSTACK_SIZE));
    __asm__ volatile("movl %0, %%cr3" : : "r"(next->pd_phys));

    current_task = next;
    return next->ctx;
}

/* Cedencia cooperativa usada pelas syscalls que esperam (fila cheia/vazia).
   So troca se houver OUTRA task rodavel; sozinha, segue executando.       */
regs_t *task_yield(regs_t *r) {
    if (current_task) current_task->ctx = r;
    task_t *next = pick_next(current_task);
    if (!next || next == current_task) return r;   /* sozinhos: continue     */

    /* Zumbi NAO volta para a fila rodavel: ele esta morrendo.             */
    if (current_task->state == T_RUNNING)
        current_task->state = T_RUNNABLE;
    next->state         = T_RUNNING;
    next->quantum       = SCHED_QUANTUM;

    tss_set_esp0((u32)(next->kstack_base + KSTACK_SIZE));
    __asm__ volatile("movl %0, %%cr3" : : "r"(next->pd_phys));

    current_task = next;
    return next->ctx;
}

/* Task em processo de morte (SYS_EXIT): entrega a CPU para sempre.
   Diferente do yield, AQUI nao existe "voltar para a propria fila":
   quem chama acabou de virar zumbi e seu unico destino e o reap.          */
regs_t *task_abandon(regs_t *r) {
    if (!current_task) return r;
    current_task->ctx = r;

    task_t *next = pick_next(current_task);
    if (!next) {
        /* Ultima task do sistema: nada mais a fazer alem de dormir.       */
        for (;;) __asm__ volatile("hlt");
    }
    tss_set_esp0((u32)(next->kstack_base + KSTACK_SIZE));
    __asm__ volatile("movl %0, %%cr3" : : "r"(next->pd_phys));
    next->state   = T_RUNNING;
    next->quantum = SCHED_QUANTUM;
    current_task  = next;
    return next->ctx;
}

void task_exit(int code) {
    (void)code;
    if (current_task) {
        console_write("[kernel] task ");
        console_write(current_task->name);
        console_write(" finalizou\n");
        current_task->state = T_ZOMBIE;   /* reap diferido por outra task   */
    }
}
