/* =============================================================================
 * MicroOS - clock.c
 * Timer PIT 8253/8254 a 100 Hz. Dois papeis:
 *   1. timekeeping: uptime_ms()
 *   2. preempcao: o idt.c chama schedule() a cada IRQ0 (vetor 32)
 * ============================================================================ */
#include <mos/clock.h>
#include <mos/idt.h>
#include <mos/types.h>

#define PIT_CH0   0x40
#define PIT_CMD   0x43
#define PIT_HZ    1193182u              /* oscilador base do PIT               */

static volatile u32 ticks;

static u32 divisor_for(u32 hz) { return (PIT_HZ + hz / 2) / hz; }

static void on_tick(regs_t *r) { (void)r; ticks++; }

void clock_init(void) {
    u16 div = (u16)(divisor_for(TIMER_HZ) & 0xFFFF);
    outb(PIT_CMD, 0x36);               /* ch0, access lo/hi, modo 3, binario */
    outb(PIT_CH0, (u8)(div & 0xFF));
    outb(PIT_CH0, (u8)(div >> 8));
    irq_set_handler(IRQ_TIMER, on_tick);
    /* Agora sim: libera a IRQ0 (estava mascarada desde o pic_remap)       */
    u8 mask = inb(0x21) & ~(1u << IRQ_TIMER);
    outb(0x21, mask);
}

u32 uptime_ms(void) {
    return ticks * (1000u / TIMER_HZ);
}
