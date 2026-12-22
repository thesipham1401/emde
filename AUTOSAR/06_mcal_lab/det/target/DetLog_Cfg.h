/* DetLog_Cfg.h - starting point for an AURIX TC3xx project. NOT compiled or run on hardware yet: check every line marked CHECK
 * against your compiler, linker file and user manual. See docs/det-log-guide.md. */
#ifndef DETLOG_CFG_H
#define DETLOG_CFG_H

#include "IfxStm_reg.h"
#include "IfxCpu.h"                    /* iLLD; or your own interrupt lock */

#define DETLOG_SLOTS      16u          /* 32 bytes each; every report searches all slots with interrupts locked */
#define DETLOG_KEEP_FIRST 4u           /* the first errors after a clear are never overwritten */
#define DETLOG_BOOTS      8u           /* 16 bytes each */
#define DETLOG_BUILD_ID   0x00000000u  /* a number that identifies your build, for example from the version of the release */

/* bits 47:16 of the system timer in one 32-bit read: one tick is 65536 / fSTM. CHECK fSTM: 100 MHz gives 655360 ns, and the
 * counter runs over after 32 days */
#define DETLOG_TIME()     (MODULE_STM0.TIM4.U)
#define DETLOG_TICK_NS    655360u

/* CHECK: the section must be excluded from clearing by the start-up code, and lie in memory that is not cached.
 *   GCC (HighTec):  as below, with a NOLOAD output section for .noinit in the linker file
 *   TASKING:        leave it empty and put  #pragma noclear  /  #pragma clear  around the definition in DetLog.c
 *   AUTOSAR MemMap: leave it empty and include your <..>_START_SEC_VAR_NO_INIT_32 / _STOP_SEC_ headers there */
#define DETLOG_NOINIT     __attribute__((section(".noinit")))

/* Locks this core only: use one DetLog per core, or add a spinlock. CHECK: needs supervisor or user-1 mode. */
#define DETLOG_ENTER()    boolean detLogIrq = IfxCpu_disableInterrupts()
#define DETLOG_EXIT()     IfxCpu_restoreInterrupts(detLogIrq)

#endif /* DETLOG_CFG_H */
