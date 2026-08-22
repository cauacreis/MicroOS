/* =============================================================================
 * MicroOS - console.h
 * Driver de video VGA texto 80x25 (roda no kernel; e o "console de fabrica").
 * ============================================================================ */
#ifndef MOS_CONSOLE_H
#define MOS_CONSOLE_H

#include <mos/types.h>

void console_init(void);
void console_clear(void);
void console_putc(char c);            /* um caractere com scroll automatico   */
void console_write(const char *s);    /* string inteira                       */
void console_set_color(u8 fg, u8 bg);

/* mini-printf do kernel: %s %c %d %u %x %p %% */
void kprintf(const char *fmt, ...);
void kprintf_va(const char *fmt, __builtin_va_list ap);

#endif /* MOS_CONSOLE_H */
