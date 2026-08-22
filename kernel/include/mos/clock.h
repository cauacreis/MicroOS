/* =============================================================================
 * MicroOS - clock.h
 * Timer PIT 8253/8254 a 100 Hz: tick do scheduler e uptime.
 * ============================================================================ */
#ifndef MOS_CLOCK_H
#define MOS_CLOCK_H

#include <mos/types.h>

#define TIMER_HZ 100

void clock_init(void);
u32  uptime_ms(void);          /* ms desde o boot                          */

#endif /* MOS_CLOCK_H */
