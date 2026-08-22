/* =============================================================================
 * MicroOS - kbd.c
 * Shim kernel-side do teclado PS/2: o handler do IRQ1 apenas LE o scancode
 * do controlador (obrigatorio para limpar o buffer de hardware) e entrega
 * o byte bruto como mensagem na pseudo-porta KEY_PORT.
 *
 * Em um microkernel "puro" o driver inteiro rodaria em ring 3 recebendo a
 * interrupcao como mensagem com permissao de I/O via bitmap da TSS. Aqui
 * mantemos so este minimo no kernel por didatica; o resto (traducao de
 * scancodes, shift, layout ABNT2...) vive no kbd_server em userland.
 * ============================================================================ */
#include <mos/kbd.h>
#include <mos/idt.h>
#include <mos/ipc.h>
#include <mos/types.h>

static void on_key(regs_t *r) {
    (void)r;
    /* Bit 7 do status = buffer de saida tem dado? Le sempre que chegar.   */
    u8 scancode = inb(0x60);
    ipc_deliver_key(scancode);         /* descarta silenciosamente se cheio */
}

void kbd_init(void) {
    irq_set_handler(IRQ_KBD, on_key);
}
