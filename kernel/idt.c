/* =============================================================================
 * MicroOS - idt.c
 * IDT, remapeamento do PIC 8259, despacho de interrupcoes e o ponto onde o
 * scheduler se encaixa no fluxo de interrupcoes.
 * ============================================================================ */
#include <mos/idt.h>
#include <mos/gdt.h>
#include <mos/console.h>
#include <mos/clock.h>
#include <mos/task.h>
#include <mos/syscall.h>
#include <mos/kernel.h>
#include <mos/types.h>

/* =============================================================================
 * MODO DE ESCALONAMENTO
 *
 * 1 = COOPERATIVO (padrao): tasks trocam exclusivamente via SYS_YIELD,
 *     quando userland decide ceder. Deterministico e estavel - e o modo
 *     usado pelo sistema.
 *
 * 0 = PREEMPTIVO: o tick do timer tambem força trocas via schedule().
 *     O caminho existe e compila, mas apresenta uma corrupcao intermitente
 *     de contexto ainda nao diagnosticada (ver KNOWN-ISSUES.md).
 * ============================================================================ */
int microos_preempt_enabled = 1;
#include <mos/types.h>

typedef struct {
    u16 lo;
    u16 sel;
    u8  reserved;
    u8  flags;                     /* tipo | DPL<<5 | present              */
    u16 hi;
} __attribute__((packed)) idt_gate_t;

typedef struct { u16 limit; u32 base; } __attribute__((packed)) idtr_t;

static idt_gate_t idt[256];
static idtr_t     idtr;

extern void *vec_stub_table[];     /* definido no fim de interrupts.S      */

static void (*irq_handlers[16])(regs_t *);

#define GATE_INT_RING0 0x8E         /* interrupt gate, DPL 0                */
#define GATE_INT_RING3 0xEE         /* interrupt gate, DPL 3 (syscall)      */

static void idt_set(int n, void (*handler)(void), u16 sel, u8 flags) {
    u32 h = (u32)handler;
    idt[n].lo   = (u16)(h & 0xFFFF);
    idt[n].hi   = (u16)((h >> 16) & 0xFFFF);
    idt[n].sel  = sel;
    idt[n].flags = flags;
    idt[n].reserved = 0;
}

const char *exception_name(u8 n) {
    static const char *names[20] = {
        "#DE divisao por zero", "#DB debug", "NMI", "#BP breakpoint",
        "#OF overflow", "#BR bound", "#UD opcode invalido",
        "#NM sem FPU", "#DF double fault", "(reservado)",
        "#TS invalid TSS", "#NP segment ausente", "#SF stack fault",
        "#GP general protection", "#PF page fault", "(reservado)",
        "#MF x87", "#AC alignment", "#MC machine check", "#XM SIMD"
    };
    return n < 20 ? names[n] : "(desconhecido)";
}

void irq_set_handler(u8 irq, void (*fn)(regs_t *)) {
    if (irq < 16) irq_handlers[irq] = fn;
}

static void pic_remap(void) {
    outb(0x20, 0x11); io_wait();   /* ICW1: init + ICW4                    */
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait();   /* ICW2: vetores 0x20..0x27 (IRQ0-7)    */
    outb(0xA1, 0x28); io_wait();   /* ICW2: vetores 0x28..0x2F (IRQ8-15)   */
    outb(0x21, 0x04); io_wait();   /* ICW3: slave no pino 2 do master      */
    outb(0xA1, 0x02); io_wait();   /* ICW3: slave responde como ID 2       */
    outb(0x21, 0x01); io_wait();   /* ICW4: modo x86                       */
    outb(0xA1, 0x01); io_wait();

    /* IRQ0 permanece MASCARADO aqui: o PIT herdado do BIOS continua a
       disparar (~18Hz). Quem libera e clock_init(), depois de reprogramar
       o timer - assim nenhuma tick chega antes da hora.                     */
    outb(0x21, 0xF9);              /* master: IRQ1 teclado + IRQ2 cascade  */
    outb(0xA1, 0xFF);              /* slave: tudo mascarado por ora        */
}

static void pic_eoi(u8 irq) {
    if (irq >= 8) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void idt_install(void) {
    memset(idt, 0, sizeof(idt));

    for (int v = 0; v < 48; v++)   /* excecoes + IRQs                      */
        idt_set(v, vec_stub_table[v], SEL_KCODE, GATE_INT_RING0);

    idt_set(INT_SYSCALL, vec_stub_table[48], SEL_KCODE, GATE_INT_RING3);

    idtr.limit = sizeof(idt) - 1;
    idtr.base  = (u32)idt;
    __asm__ volatile("lidt %0" : : "m"(idtr));

    pic_remap();
}

/* -----------------------------------------------------------------------------
 * Despacho central. Chamado pelos stubs em interrupts.S.
 * DEVOLVE o frame a ser restaurado - e aqui que a magia do scheduler entra.
 * --------------------------------------------------------------------------- */
regs_t *interrupt_handler(regs_t *r) {
    if (r->int_no < 32) {
        /* Excecao de CPU: em um kernel educacional, panic com dump completo */
        cli_();
        console_write("\n*** EXCECAO DE CPU ***\n");
        kprintf("%s (vetor %d) err=%p\n",
                exception_name(r->int_no), r->int_no, r->err_code);
        if (r->int_no == 14) { u32 cr2; __asm__("movl %%cr2, %0" : "=r"(cr2));
            kprintf("CR2 (endereco faltante) = %p\n", cr2); }
        kprintf("EIP=%p CS=%x EFLAGS=%p ESP=%p SS=%x\n",
                r->eip, r->cs, r->eflags, r->uesp, r->ss);
        kprintf("EAX=%p EBX=%p ECX=%p EDX=%p\n", r->eax, r->ebx, r->ecx, r->edx);
        kprintf("kernel parado. reinicie a VM.\n");
        for (;;) hlt_();
    }

    u8 vec = (u8)r->int_no;
    if (vec >= 32 && vec <= 47) {
        u8 irq = (u8)(vec - 32);
        if (irq_handlers[irq]) irq_handlers[irq](r);
        pic_eoi(irq);
        /* Preempcao por timer: veja o comentario sobre modo de escalonamento */
        if (irq == IRQ_TIMER && microos_preempt_enabled) return schedule(r);
        return r;
    }

    if (vec == INT_SYSCALL) {
        syscall_handler(r);        /* retorno escrito em r->eax            */
        return r;
    }

    return r;
}
