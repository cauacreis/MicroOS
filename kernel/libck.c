/* =============================================================================
 * MicroOS - libck.c
 * Mini-libc freestanding do kernel (string/mem/itoa) + panic.
 * ============================================================================ */
#include <mos/kernel.h>
#include <mos/console.h>

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (u8)*a - (u8)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    for (; n && *a && *a == *b; n--) { a++; b++; }
    return n ? (u8)*a - (u8)*b : 0;
}

char *strcpy(char *d, const char *s) {
    char *p = d;
    while ((*p++ = *s++)) {}
    return d;
}

char *strncpy(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}

void *memset(void *d, int c, size_t n) {
    u8 *p = d;
    while (n--) *p++ = (u8)c;
    return d;
}

void *memcpy(void *d, const void *s, size_t n) {
    u8 *dp = d;
    const u8 *sp = s;
    while (n--) *dp++ = *sp++;
    return d;
}

int memcmp(const void *a, const void *b, size_t n) {
    const u8 *x = a, *y = b;
    for (; n--; x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

static char *digits_out(u32 v, char *buf, unsigned base, bool neg) {
    static const char dig[] = "0123456789abcdef";
    char tmp[12];
    int  n = 0;
    do { tmp[n++] = dig[v % base]; v /= base; } while (v);
    int i = 0;
    if (neg) buf[i++] = '-';
    while (n) buf[i++] = tmp[--n];
    buf[i] = 0;
    return buf;
}

char *utoa(u32 v, char *buf, int base) { return digits_out(v, buf, base, false); }

char *itoa(i32 v, char *buf, int base) {
    bool neg = v < 0 && base == 10;
    return digits_out(neg ? (u32)(-v) : (u32)v, buf, base, neg);
}

void panic(const char *fmt, ...) {
    cli_();
    console_write("\nPANIC DO KERNEL: ");
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    /* reaproveita kprintf via varargs simples: formata na mao               */
    extern void kprintf_va(const char *fmt, __builtin_va_list ap);
    kprintf_va(fmt, ap);
    __builtin_va_end(ap);
    console_write("\n");
    for (;;) hlt_();
}
