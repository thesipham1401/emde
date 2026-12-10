/* dev_tja1463.h - vmcu-internal: the NXP TJA1463 as the partner node on the CAN bus (datasheet Rev. 3.0, 12 Feb 2025).
 * Only what the lab needs: it transmits a wake-up pattern (WUP). Frames, the TJA1463's own Sleep and wake
 * and its other modes are not modelled. */
#ifndef DEV_TJA1463_H
#define DEV_TJA1463_H
#include "can_bus.h"

/* The TJA1463 data sheet gives only RECEIVE limits for a WUP, no transmit timing:
 *   - 7.2.2.2 (PDF page 12): the pattern is dominant (>= twake(busdom)), recessive (>= twake(busrec)), dominant
 *     (>= twake(busdom)), all within tto(wake)bus;
 *   - Table 9, Dynamic characteristics (PDF page 23): twake(busdom) and twake(busrec) 0.5 us min, 1.8 us max,
 *     for Standby or Sleep mode (a phase longer than 1.8 us is always taken as part of a WUP);
 *   - Table 9 continued (PDF page 24): tto(wake)bus 0.8 ms min, 9 ms max.
 * So the transmit phase lengths below are the lab's choice: each phase is longer than the largest receiver
 * filter time of the partner (1.8 us, TJA1463) and of the TCAN2451 (0.95 us, tWK_FILTER max, datasheet SLLSFO8C
 * 6.8 Timing Requirements, PDF page 21), so both always detect it, and the whole pattern (15 us) is far inside
 * the shortest wake-up timeout of both (0.8 ms). */
#define TJA_WUP_DOM_NS   5000ull    /* each dominant phase of a WUP sent by DevTja_SendWup */
#define TJA_WUP_REC_NS   5000ull    /* the recessive phase between them */

void DevTja_Init(void);                                 /* the partner joins the bus (after Vmcu_Reset: it clears the bus) */
void DevTja_SendWup(uint64_t at_ns);                    /* plans dominant, recessive, dominant starting at the simulated time at_ns */
#define TJA_PATTERN_EDGES 4u                            /* the bus edges one pattern plans */
int  DevTja_SendPattern(uint64_t dom1_ns, uint64_t rec_ns, uint64_t dom2_ns, uint64_t at_ns);   /* tests: any phase lengths; 1 if planned,
                                                                                                  0 if the bus has no room for all four edges (nothing is planned then) */

#endif /* DEV_TJA1463_H */
