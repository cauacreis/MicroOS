/* =============================================================================
 * MicroOS - syscall.h
 * Interface ring3 -> kernel via int 0x80.
 *
 *   eax = numero da syscall
 *   ebx, ecx, edx = argumentos
 *   eax = retorno (-1 = erro)
 * ============================================================================ */
#ifndef MOS_SYSCALL_H
#define MOS_SYSCALL_H

#include <mos/idt.h>

#define SYS_EXIT     1   /* ebx=code                                        */
#define SYS_PUTCHAR  2   /* ebx=c                                           */
#define SYS_SEND     3   /* ebx=dst_pid ecx=dst_port edx=msg*               */
#define SYS_RECV     4   /* ebx=port edx=out_msg*                           */
#define SYS_SPAWN    5   /* ebx=name*                                       */
#define SYS_GETPID   6
#define SYS_UPTIME   7   /* ms desde o boot                                 */
#define SYS_MEMINFO  8   /* KB livres da RAM fisica                         */
#define SYS_YIELD    9   /* cede a CPU voluntariamente                      */

void syscall_handler(regs_t *r);

#endif /* MOS_SYSCALL_H */
