/* DetLog_Cfg.h - DetLog on the virtual MCU. For a real ECU start from target/DetLog_Cfg.h. */
#ifndef DETLOG_CFG_H
#define DETLOG_CFG_H

#include "vmcu.h"

#define DETLOG_LAB

#define DETLOG_SLOTS      16u
#define DETLOG_KEEP_FIRST 4u
#define DETLOG_BOOTS      8u
#define DETLOG_BUILD_ID   0x00010000u

#define DETLOG_TIME()     ((uint32)(Vmcu_Now() / 100000u))   /* 0.1 ms, runs over after 119 hours */
#define DETLOG_TICK_NS    100000u

#define DETLOG_NOINIT                  /* Vmcu_NoInitRam makes it behave like RAM that nobody clears (det/DetLog_Lab.c) */

#define DETLOG_ENTER() ((void)0)       /* the virtual MCU takes interrupts only at register accesses, and DetLog makes none */
#define DETLOG_EXIT()  ((void)0)

#endif /* DETLOG_CFG_H */
