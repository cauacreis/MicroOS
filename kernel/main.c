/* =============================================================================
 * MicroOS - main.c
 * kmain: orquestra o boot e depois vira o processo idle.
 *
 * Ordem de inicializacao (cada passo depende do anterior):
 *   serial -> console -> GDT/IDT -> PMM -> VMM(paging) -> heap ->
 *   IPC -> tasks -> PIT/teclado -> sti -> spawn do init (PID 1)
 *
 * Depois disso o kernel nao faz nada alem de dormir em hlt: TUDO util
 * acontece em processos ring 3 conversando por mensagens. Esse e o ponto
 * da arquitetura microkernel.
 * ============================================================================ */
#include <mos/types.h>
#include <mos/multiboot.h>
#include <mos/console.h>
#include <mos/serial.h>
#include <mos/gdt.h>
#include <mos/idt.h>
#include <mos/pmm.h>
#include <mos/vmm.h>
#include <mos/heap.h>
#include <mos/ipc.h>
#include <mos/task.h>
#include <mos/clock.h>
#include <mos/kbd.h>
#include <mos/initrd.h>
#include <mos/kernel.h>

static void banner(void) {
    console_set_color(11, 0);          /* ciano                             */
    console_write("\n");
    console_write("  ##     ##  #######   #####  ######## ####  #######\n");
    console_write("  ###   ### ##     ## ##   ##    ##     ##  ##     ##\n");
    console_write("  #### #### ##     ## ##   ##    ##     ##  ##     ##\n");
    console_write("  ## ### ## ##     ## ##   ##    ##     ##  ##     ##\n");
    console_write("  ##     ##  #######   #####     ##    ####  #######\n");
    console_set_color(7, 0);
    console_write("  microkernel educacional | C + clang | i386 multiboot\n\n");
}

static void selftest(void) {
    /* PMM -----------------------------------------------------------------*/
    u32 a = pmm_alloc(), b = pmm_alloc();
    if (!a || !b || a == b) panic("selftest pmm: alocacao quebrada");
    u32 livres_antes = pmm_free_bytes();
    pmm_free(a);
    if (pmm_free_bytes() != livres_antes + PAGE_SIZE)
        panic("selftest pmm: contabilidade de free errada");
    pmm_free(b);
    /* Next-fit nao garante mesma ordem; garantimos apenas que dois novos
       allocs sao distintos e bem-sucedidos                                 */
    u32 c = pmm_alloc(), d = pmm_alloc();
    if (!c || !d || c == d) panic("selftest pmm: realocacao quebrada");
    pmm_free(c);
    pmm_free(d);

    /* VMM ------------------------------------------------------------------*/
    u32 pd = vmm_new_user_pd();
    if (!pd) panic("selftest vmm: sem PD");
    u32 frame = pmm_alloc();
    vmm_map_page(pd, USER_BASE, frame, VMM_PRESENT | VMM_WRITE | VMM_USER);
    if (vmm_virt2phys(pd, USER_BASE) != frame)
        panic("selftest vmm: mapa/virt2phys divergiram");
    vmm_unmap_page(pd, USER_BASE);
    pmm_free(frame);
    vmm_destroy_pd(pd);

    /* Heap -------------------------------------------------------------------*/
    char *p1 = kmalloc(100), *p2 = kmalloc(200);
    if (!p1 || !p2) panic("selftest heap: kmalloc falhou");
    kfree(p1);
    kfree(p2);

    kprintf("[boot] selftests: PASS (pmm, vmm, heap)\n");
    serial_write("[boot] selftests: PASS (pmm, vmm, heap)\n");
}

void kmain(u32 magic, struct multiboot_info *mbi_phys) {
    serial_init();                     /* log primeiro: sobrevive a panics  */
    console_init();
    banner();

    kprintf("[boot] magic=%x mbi=%p\n", magic, (u32)(uintptr_t)mbi_phys);

    gdt_install();
    idt_install();
    kprintf("[boot] GDT/IDT/PIC ok\n");

    pmm_init(magic, (u32)(uintptr_t)mbi_phys);

    /* Identidade cobre toda a RAM rastreavel (limitada pelo teto do VMM). */
    vmm_init(pmm_total_bytes());

    heap_init();
    ipc_init();
    task_init();
    kprintf("[boot] ipc/tasks prontos\n");

    clock_init();                      /* PIT 100Hz: preempcao + uptime     */
    kbd_init();                        /* IRQ1 -> mensagens KEY_PORT        */

    selftest();

    /* Sobem os servidores userland a partir do initrd.
       Extrai TUDO que o spawn precisa para variaveis locais ANTES de
       habilitar interrupcoes: depois de sti_(), qualquer funcao pode ser
       interrompida e depender de ponteiros "vivos" para estruturas globais
       e fragilidade gratuita.                                                 */
    const initrd_entry_t *e = initrd_find("init", INITRD_EXEC);
    if (!e) panic("initrd sem 'init' - nada para executar");

    char nome[16];
    u32  img_off, img_size;
    strncpy(nome, e->name, sizeof(nome));
    nome[sizeof(nome) - 1] = 0;
    img_off  = e->offset;
    img_size = e->size;
    if (img_size == 0 || img_size > 256 * 1024)
        panic("binario userland com tamanho absurdo: %d", img_size);

    sti_();

    int pid = task_spawn(nome, initrd_base() + img_off, img_size,
                         initrd_base(), initrd_size());
    if (pid < 0) panic("falha ao criar PID 1");

    /* No modo cooperativo o kernel entrega a CPU ao init e nao volta mais:
       a partir daqui quem gerencia o sistema sao os processos.             */
    {
        extern int microos_preempt_enabled;
        extern void ctx_resume(u32 ksp);
        task_t *it = NULL;
        for (int i = 0; i < TASK_MAX; i++)
            if (tasks[i].pid == pid && tasks[i].state == T_RUNNABLE)
                { it = &tasks[i]; break; }
        if (!microos_preempt_enabled && it) {
            tss_set_esp0((u32)(it->kstack_base + KSTACK_SIZE));
            __asm__ volatile("movl %0, %%cr3" : : "r"(it->pd_phys));
            current_task = it;
            ctx_resume((u32)it->ctx);           /* nunca retorna           */
        }
    }

    kprintf("[boot] init lancado como PID %d - kernel agora so dorme (hlt)\n", pid);
    kprintf("[boot] MicroOS pronto.\n");
    serial_write("[boot] MicroOS pronto.\n");

    for (;;) hlt_();                   /* kernel-idle: o resto e userspace  */
}
