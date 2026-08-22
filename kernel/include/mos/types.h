/* =============================================================================
 * MicroOS - types.h
 * Tipos basicos freestanding (sem libc).
 * ============================================================================ */
#ifndef MOS_TYPES_H
#define MOS_TYPES_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long long u64;
typedef signed   char  i8;
typedef signed   short i16;
typedef signed   int   i32;
typedef signed   long long i64;

typedef u32 size_t;
typedef u32 uintptr_t;

#define NULL ((void *)0)
#define true  1
#define false 0
typedef int bool;

static inline void outb(u16 port, u8 val) {
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}
static inline u8 inb(u16 port) {
    u8 v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}
static inline void outw(u16 port, u16 val) {
    __asm__ volatile("outw %0, %1" : : "a"(val), "Nd"(port));
}
static inline void io_wait(void) {
    outb(0x80, 0);
}
static inline void cli_(void) { __asm__ volatile("cli"); }
static inline void sti_(void) { __asm__ volatile("sti"); }
static inline void hlt_(void) { __asm__ volatile("hlt"); }

#endif /* MOS_TYPES_H */
