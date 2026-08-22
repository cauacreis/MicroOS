/* =============================================================================
 * MicroOS - userspace/include/mosu.h
 * Contrato userland <-> kernel. ESPELHA as constantes de kernel/include/mos:
 * se mudar um lado, mude o outro (em um OS real isso viveria num header
 * compartilhado; aqui ficam separados para reforcar que sao mundos distintos).
 * ============================================================================ */
#ifndef MOSU_H
#define MOSU_H

typedef unsigned int   u32;
typedef unsigned short u16;
typedef unsigned char  u8;
typedef signed int     i32;
typedef unsigned long long u64;
typedef u32 size_t;



#define NULL ((void *)0)

/* ---------------------------------------------------------------- syscalls */
#define SYS_EXIT     1
#define SYS_PUTCHAR  2
#define SYS_SEND     3
#define SYS_RECV     4
#define SYS_SPAWN    5
#define SYS_GETPID   6
#define SYS_UPTIME   7
#define SYS_MEMINFO  8
#define SYS_YIELD    9

/* --------------------------------------------------------------- enderecos */
#define ARG_BASE       0x60000000u   /* blob "argv" entregue pelo kernel    */

/* ------------------------------------------------------------------- IPC */
#define PORTS_PER_TASK 16

#define FS_PORT    1                  /* servidor de arquivos                */
#define SHELL_PORT 2                  /* teclas + config                     */
#define KBD_PORT   3                  /* config do kbd_server                */
#define KEY_PORT   15                 /* pseudo-porta DO KERNEL (scancodos)  */

#define MSG_KEY           0x4B455900u
#define MSG_CFG_KBD_PID   0x434B4231u
#define MSG_CFG_FS_PID    0x43465331u
#define MSG_CFG_SHELL_PID 0x43534831u

#define FS_OPEN 1
#define FS_READ 2
#define FS_LIST 3

#define IPC_OK       0
#define IPC_EFULL   -1
#define IPC_EEMPTY  -2
#define IPC_EBADPID -3
#define IPC_EBADPORT -4

typedef struct {
    u32  src;                        /* preenchido pelo kernel               */
    u32  type;
    u32  a, b, c;
    char data[20];
} msg_t;

/* -------------------------------------------------- formato do initrd ---- */
#define INITRD_MAGIC  0x21445249u      /* "IRD!"                              */
#define INITRD_EXEC   1u
#define INITRD_DATA   2u
#define INITRD_NAME   16

typedef struct { u32 magic, count; } initrd_hdr_t;

typedef struct {
    char name[INITRD_NAME];
    u32  flags;
    u32  size;
    u32  offset;
} initrd_entry_t;

/* ------------------------------------------------------------- libmos API */
long  syscall1(long n);
long  syscall2(long n, long a);
long  syscall3(long n, long a, long b);
long  syscall4(long n, long a, long b, long c);

int   mos_send(int dst_pid, int dst_port, const msg_t *m);
int   mos_recv(int local_port, msg_t *out);   /* retorna quando chega algo   */
int   mos_spawn(const char *name);
int   mos_getpid(void);
u32   mos_uptime_ms(void);
u32   mos_free_kb(void);

void  putchar_(char c);                       /* via SYS_PUTCHAR             */
void  print(const char *s);
void  print_int(i32 v);
void  print_u(u32 v);
void  print_hex(u32 v);

size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strcpy(char *d, const char *s);
char  *strncpy(char *d, const char *s, size_t n);
void  *memset(void *d, int c, size_t n);
void  *memcpy(void *d, const void *s, size_t n);
void  *umalloc(size_t n);                     /* bump allocator userland     */

extern const void *arg_ptr;                   /* blob argv (ARG_BASE)        */
extern u32         arg_size;

#endif /* MOSU_H */
