/* =============================================================================
 * MicroOS - serial.h
 * Porta serial COM1 (0x3F8): log de depuracao. Com `qemu -serial stdio`
 * tudo que sai aqui aparece no terminal do hospedeiro - essencial para
 * testes automatizados sem janela grafica.
 * ============================================================================ */
#ifndef MOS_SERIAL_H
#define MOS_SERIAL_H

#include <mos/types.h>

void    serial_init(void);
void    serial_putc(char c);
void    serial_write(const char *s);
char    serial_read_nonblock(void); /* -1 se nada chegou */

#endif /* MOS_SERIAL_H */
