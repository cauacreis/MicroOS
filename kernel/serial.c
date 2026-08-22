/* =============================================================================
 * MicroOS - serial.c
 * UART 16550 na COM1 (0x3F8). Canal de log/depuracao: com `qemu -serial stdio`
 * tudo que sai aqui aparece no terminal do hospedeiro.
 * ============================================================================ */
#include <mos/serial.h>
#include <mos/types.h>

#define COM1 0x3F8

#define BAUD_DIVISOR 3              /* 38400 bps @ clock 1.8432 MHz         */

static bool ready = false;

void serial_init(void) {
    outb(COM1 + 1, 0x00);           /* sem interrupcoes da UART             */
    outb(COM1 + 3, 0x80);           /* DLAB=1: acessa divisor               */
    outb(COM1 + 0, (u8)(BAUD_DIVISOR & 0xFF));
    outb(COM1 + 1, (u8)(BAUD_DIVISOR >> 8));
    outb(COM1 + 3, 0x03);           /* 8 bits, sem paridade, 1 stop (8N1)   */
    outb(COM1 + 2, 0xC7);           /* FIFO habilitado e limpo, 14 bytes    */
    outb(COM1 + 4, 0x0B);           /* DTR + RTS + OUT2                     */
    outb(COM1 + 4, 0x1E);           /* loopback de teste                    */
    outb(COM1 + 0, 0xAE);
    if (inb(COM1 + 0) != 0xAE) { ready = false; return; } /* UART ausente */
    outb(COM1 + 4, 0x0F);           /* modo operacional normal              */
    ready = true;
}

void serial_putc(char c) {
    if (!ready) return;
    if (c == '\n') {                /* traduz LF para CRLF                  */
        while (!(inb(COM1 + 5) & 0x20)) {}
        outb(COM1 + 0, '\r');
    }
    while (!(inb(COM1 + 5) & 0x20)) {} /* espera THR livre                  */
    outb(COM1 + 0, (u8)c);
}

void serial_write(const char *s) { while (*s) serial_putc(*s++); }

char serial_read_nonblock(void) {
    if (!ready || !(inb(COM1 + 5) & 0x01)) return -1;
    return (char)inb(COM1 + 0);
}
