/* =============================================================================
 * MicroOS - userspace/libmos.c
 * Biblioteca de suporte aos processos userland: wrappers das syscalls,
 * utilidades de string e saida formatada. Roda 100% em ring 3.
 * ============================================================================ */
#include <mosu.h>

/* Globals publicados pelo crt0.S com os registradores da primeira entrada */
const void *arg_ptr = NULL;
u32         arg_size = 0;

long syscall1(long n) {
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"(n));
    return r;
}

long syscall2(long n, long a) {
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a));
    return r;
}

long syscall3(long n, long a, long b) {
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b));
    return r;
}

long syscall4(long n, long a, long b, long c) {
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c));
    return r;
}

/* IPC com espera EM USERLAND: tentativa unica por chamada de kernel;
   entre tentativas cedemos a CPU via SYS_YIELD. Nada "dorme" dentro do
   kernel - o modelo inteiro fica visivel (e depuravel) aqui.              */
int mos_send(int dst_pid, int dst_port, const msg_t *m) {
    for (;;) {
        int rc = (int)syscall4(SYS_SEND, dst_pid, dst_port, (long)m);
        if (rc != IPC_EFULL) return rc;
        syscall1(SYS_YIELD);
    }
}

int mos_recv(int port, msg_t *m) {
    for (;;) {
        int rc = (int)syscall3(SYS_RECV, port, (long)m);
        if (rc != IPC_EEMPTY) return rc;
        syscall1(SYS_YIELD);
    }
}

int mos_spawn(const char *name) {
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"(SYS_SPAWN), "b"(name));
    return (int)r;
}

int mos_getpid(void)    { return (int)syscall1(SYS_GETPID); }
u32 mos_uptime_ms(void) { return (u32)syscall1(SYS_UPTIME); }
u32 mos_free_kb(void)   { return (u32)syscall1(SYS_MEMINFO); }

void putchar_(char c) {
    __asm__ volatile("int $0x80" : : "a"(SYS_PUTCHAR), "b"((long)(u8)c));
}

void print(const char *s) { while (*s) putchar_(*s++); }

void print_int(i32 v) {
    char b[12];
    int  i = 0;
    u32  u = (v < 0) ? -(u32)v : (u32)v;
    if (v < 0) putchar_('-');
    do { b[i++] = '0' + (u % 10); } while ((u /= 10));
    while (i--) putchar_(b[i]);
}

void print_u(u32 v) {
    char b[11];
    int  i = 0;
    do { b[i++] = '0' + (v % 10); } while ((v /= 10));
    while (i--) putchar_(b[i]);
}

void print_hex(u32 v) {
    static const char d[] = "0123456789abcdef";
    print("0x");
    for (int i = 28; i >= 0; i -= 4) putchar_(d[(v >> i) & 0xF]);
}

/* ------------------------------------------------------------- strings --- */
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (u8)*a - (u8)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    for (; n && *a && *a == *b; n--) { a++; b++; }
    return n ? (u8)*a - (u8)*b : 0;
}

char *strcpy(char *d, const char *s) { char *p = d; while ((*p++ = *s++)) {} return d; }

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

/* Bump allocator userland: 64 KiB estaticos na .bss. free() nao existe -
   suficiente para os buffers dos servidores.                             */
static u8  umem[64 * 1024];
static u32 uptr = 0;

void *umalloc(size_t n) {
    if (uptr + n > sizeof(umem)) return NULL;
    void *p = &umem[uptr];
    uptr += (u32)((n + 15) & ~15u);
    return p;
}
