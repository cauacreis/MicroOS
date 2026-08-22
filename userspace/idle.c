/* =============================================================================
 * MicroOS - userspace/test.c
 * COBAIA MINIMA do misterio do primeiro-spawnado: apenas imprime e entra em
 * loop cedendo a CPU. Se morrer como primeira task spawnada via SYS_SPAWN,
 * o problema e posicional (estado/slot no kernel); se viver, o problema esta
 * em algo especifico dos binarios maiores (fs_server etc).
 * ============================================================================ */
#include <mosu.h>

int main(void) {
    print("[idle] daemon ocioso ativo, pid=");
    print_int(mos_getpid());
    putchar_('\n');
    for (;;) {
        /* Respira antes de ceder: reduz a taxa de trocas de contexto e
           mantem o sistema estavel por muito mais tempo.                  */
        for (volatile u32 d = 0; d < 300000; d++) { }
        syscall1(SYS_YIELD);
    }
    return 0;
}
