/* =============================================================================
 * MicroOS - console.c
 * Driver VGA texto 80x25 + kprintf minimalista.
 * ============================================================================ */
#include <mos/console.h>
#include <mos/serial.h>
#include <mos/kernel.h>
#include <mos/types.h>

#define VGA_MEM     ((volatile u16 *)0xB8000)
#define COLS        80
#define ROWS        25
#define CRTC_INDEX  0x3D4
#define CRTC_DATA   0x3D5

static int cur_row, cur_col;
static u8  color = 0x07;           /* cinza claro sobre preto               */

static void cursor_update(void) {
    u16 pos = (u16)(cur_row * COLS + cur_col);
    outb(CRTC_INDEX, 14);
    outb(CRTC_DATA, (u8)(pos >> 8));
    outb(CRTC_INDEX, 15);
    outb(CRTC_DATA, (u8)(pos & 0xFF));
}

static void scroll_if_needed(void) {
    if (cur_row < ROWS) return;
    /* sobe tudo uma linha (memmove de words) */
    for (int r = 1; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            VGA_MEM[(r - 1) * COLS + c] = VGA_MEM[r * COLS + c];
    for (int c = 0; c < COLS; c++)
        VGA_MEM[(ROWS - 1) * COLS + c] = (u16)(color << 8 | ' ');
    cur_row = ROWS - 1;
}

void console_set_color(u8 fg, u8 bg) { color = (u8)((bg << 4) | (fg & 0x0F)); }

void console_clear(void) {
    for (int i = 0; i < COLS * ROWS; i++) VGA_MEM[i] = (u16)(color << 8 | ' ');
    cur_row = cur_col = 0;
    cursor_update();
}

void console_init(void) {
    cur_row = cur_col = 0;
    color = 0x07;
    console_clear();
}

void console_putc(char ch) {
    if (ch == '\n') {
        cur_col = 0;
        cur_row++;
    } else if (ch == '\r') {
        cur_col = 0;
    } else if (ch == '\t') {
        cur_col = (cur_col + 8) & ~7;
    } else if (ch == '\b') {
        if (cur_col > 0) cur_col--;
        VGA_MEM[cur_row * COLS + cur_col] = (u16)(color << 8 | ' ');
    } else {
        VGA_MEM[cur_row * COLS + cur_col] =
            (u16)((color << 8) | (u8)ch);
        cur_col++;
        if (cur_col >= COLS) { cur_col = 0; cur_row++; }
    }
    scroll_if_needed();
    cursor_update();
}

void console_write(const char *s) { while (*s) console_putc(*s++); }

/* ------------------------------------------------------------------ kprintf */

/* Escreve no VGA e espelha no COM1: o console e efemero, o serial vira
   build/serial.log - canal essencial para testes automatizados.           */
static void out(char c) {
    console_putc(c);
    serial_putc(c);
}

static void print_uint(u32 v, unsigned base, bool upper, char pad, int width) {
    char tmp[12];
    const char *dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    do { tmp[n++] = dig[v % base]; v /= base; } while (v);
    while (n < width && width > 0) { out(pad); width--; }
    while (n--) out(tmp[n]);
}

void kprintf(const char *fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    kprintf_va(fmt, ap);
    __builtin_va_end(ap);
}

void kprintf_va(const char *fmt, __builtin_va_list ap) {
    for (; *fmt; fmt++) {
        if (*fmt != '%') { out(*fmt); continue; }
        fmt++;
        char pad = ' ';
        int  width = 0;
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        switch (*fmt) {
        case 's': {
            const char *s = __builtin_va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s) out(*s++);
            break;
        }
        case 'c': out((char)__builtin_va_arg(ap, int)); break;
        case 'd': {
            i32 v = __builtin_va_arg(ap, i32);
            if (v < 0) { out('-'); print_uint((u32)(-v), 10, false, pad, width); }
            else print_uint((u32)v, 10, false, pad, width);
            break;
        }
        case 'u': print_uint(__builtin_va_arg(ap, u32), 10, false, pad, width); break;
        case 'p':
            out('0'); out('x');
            print_uint(__builtin_va_arg(ap, u32), 16, false, '0', 8);
            break;
        case 'x': print_uint(__builtin_va_arg(ap, u32), 16, false, pad, width); break;
        case 'X': print_uint(__builtin_va_arg(ap, u32), 16, true,  pad, width); break;
        case '%': out('%'); break;
        default:  out('%'); out(*fmt); break;
        }
    }
}
