/* =============================================================================
 * MicroOS - kernel.h
 * Cabecalho geral do kernel + utilidades libc-like.
 * ============================================================================ */
#ifndef MOS_KERNEL_H
#define MOS_KERNEL_H

#include <mos/types.h>

void panic(const char *fmt, ...) __attribute__((noreturn));

size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strcpy(char *d, const char *s);
char  *strncpy(char *d, const char *s, size_t n);
void  *memset(void *d, int c, size_t n);
void  *memcpy(void *d, const void *s, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
char  *itoa(i32 v, char *buf, int base);
char  *utoa(u32 v, char *buf, int base);

#endif /* MOS_KERNEL_H */
