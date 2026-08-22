/* =============================================================================
 * MicroOS - idt.h
 * IDT + stubs de interrupcao/excecao + IRQs do PIC.
 * ============================================================================ */
#ifndef MOS_IDT_H
#define MOS_IDT_H

#include <mos/types.h>

#define IRQ_TIMER   0
#define IRQ_KBD     1

#define INT_SYSCALL 0x80

/* Frame completo salvo pelos stubs em interrupts.S (ordem tem que casar!).
 *
 * ATENCAO ao bloco de registradores gerais: o pusha empilha AX,CX,DX,BX,
 * SP,BP,SI,DI - logo, na MEMORIA ascendente fica DI no inicio e AX no fim.
 * Declarar "eax" primeiro aqui foi o bug mais sutil do projeto: o caminho
 * asm de salvar/restaurar e simetrico (funciona), mas todo acesso EM C ao
 * frame lia/escrevia o registrador ERRADO.
 * ============================================================================ */
typedef struct regs {
    u32 gs, fs, es, ds;
    u32 edi, esi, ebp, oesp;       /* ordem FISICA do pusha na memoria     */
    u32 ebx, edx, ecx, eax;
    u32 int_no, err_code;
    u32 eip, cs, eflags, uesp, ss;
} regs_t;

void idt_install(void);
void irq_set_handler(u8 irq, void (*fn)(regs_t *));
const char *exception_name(u8 n);

/* Retorno de isr_handler: ponteiro do frame que deve ser restaurado
   (o mesmo recebido, ou o da proxima task apos uma troca de contexto). */
regs_t *interrupt_handler(regs_t *r);

#endif /* MOS_IDT_H */
