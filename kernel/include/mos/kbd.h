/* =============================================================================
 * MicroOS - kbd.h
 * Lado-kernel do driver de teclado: o IRQ1 apenas le o scancode e entrega
 * como mensagem ao servidor de teclado em userland (arquitetura microkernel).
 * ============================================================================ */
#ifndef MOS_KBD_H
#define MOS_KBD_H

#include <mos/types.h>

void kbd_init(void);                /* instala IRQ1                          */

#endif /* MOS_KBD_H */
