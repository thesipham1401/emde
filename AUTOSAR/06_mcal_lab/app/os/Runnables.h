/* Runnables.h - the runnables of the application on the OS (integration lab, I1–I3). Provided: map them to tasks in Tasks.c.
 *
 * X(name, period in us, deadline in us, CPU cost in us): the table of the Requirements page, §5 Timing (tools/timing.py, which a
 * Python test holds against this one). A runnable must run once per period. Its deadline runs from the activation of the task job
 * that runs it (for a task an alarm activates: the alarm's expiry) to the runnable's end. The CPU cost is what the runnable's own
 * code takes (Vmcu_Compute); RE_Comms_10ms and RE_DoorLock_10ms also take the time of their driver calls.
 * The CPU load (tasks and ISRs) must stay at or below OS_APP_LOAD_BUDGET_PCT_X100 in every 10 ms window. */
#ifndef RUNNABLES_H
#define RUNNABLES_H

#include "Std_Types.h"

#define OS_APP_RUNNABLES(X) \
    X(RE_Ctrl_5ms,       5000u,   1000u,  400u)  /* a control loop stand-in: computes, then nothing else */ \
    X(RE_Comms_10ms,    10000u,   1000u,    0u)  /* Comms_MainFunction: starts the SPI items that are due (step 18) */ \
    X(RE_DoorLock_10ms, 10000u,   5000u,   50u)  /* DoorLock_MainFunction: switch debounce and the LED */ \
    X(RE_Diag_100ms,   100000u,  50000u, 4000u)  /* a diagnostic job stand-in: long, rare, not urgent */

#define OS_APP_LOAD_BUDGET_PCT_X100 6000u   /* 60 % */

#define OS_APP_RUNNABLE_ENUM(n, p, d, c) OS_APP_##n,
enum { OS_APP_RUNNABLES(OS_APP_RUNNABLE_ENUM) OS_APP_RUNNABLE_COUNT };
#undef OS_APP_RUNNABLE_ENUM

#define OS_APP_RUNNABLE_DECL(n, p, d, c) void n(void);
OS_APP_RUNNABLES(OS_APP_RUNNABLE_DECL)
#undef OS_APP_RUNNABLE_DECL

/* main_os.c, before StartOS: hands the table and the shared data to the OS's trace (statistics, the Timeline tab, the race
 * detector) */
void Runnables_Declare(void);

/* the RTE start (main_os.c, I4): starts the Gpt 10 ms sampling channel. EcuM's item Rte.Start; after StartOS (EcuM_StartupTwo) */
Std_ReturnType Rte_Start(void);

/* the shared data (I2): DiagData, a record RE_Diag_100ms writes (8 words, 10 us each) and RE_Ctrl_5ms reads (1 us each), in the
 * exclusive area EA_DiagData; Sample, the newest sample the Gpt 10 ms interrupt writes (4 words, 2 us each) and RE_Ctrl_5ms reads
 * (2 us each), in EA_Sample. The lock budgets are §5 of the Requirements page. */
#define OS_APP_DATA(X) X(DiagData) X(Sample)
#define OS_APP_DATA_ENUM(n) OS_APP_DATA_##n,
enum { OS_APP_DATA(OS_APP_DATA_ENUM) OS_APP_DATA_COUNT };
#undef OS_APP_DATA_ENUM
#define OS_APP_INT_LOCK_BUDGET_US 20u    /* an interrupt lock (DisableAll, SuspendAll, SuspendOS) holds off every ISR: at most 20 us */
#define OS_APP_RESOURCE_BUDGET_US 200u   /* a resource held blocks the tasks up to its ceiling: at most 200 us */

/* ISRs and stacks (I3; §5 of the Requirements page). The DMA end-of-sequence interrupt of the SPI (IsrSpiDmaRx) must start within
 * OS_APP_DMA_LATENCY_US of its request in the worst case: the longest lock that masks it plus every more urgent ISR once.
 * Stack: the bytes each runnable (or the Gpt sampler, on the interrupt stack) uses on top of the OS's frames. Every stack keeps
 * at least OS_APP_STACK_MARGIN_PCT of its size unused at its peak; the interrupt stack must hold every ISR nested at once; all
 * the stacks together fit in OS_APP_STACK_BUDGET_BYTES of RAM. */
#define OS_APP_DMA_LATENCY_US      5u
#define OS_APP_STACK_RE_Ctrl_5ms      240u   /* the control state copies */
#define OS_APP_STACK_RE_Comms_10ms    304u   /* Comms and the Spi calls */
#define OS_APP_STACK_RE_DoorLock_10ms 112u
#define OS_APP_STACK_RE_Diag_100ms    448u   /* the record is built on the stack */
#define OS_APP_STACK_SAMPLE_ISR        48u
#define OS_APP_STACK_MARGIN_PCT       20u
#define OS_APP_STACK_BUDGET_BYTES   2048u

/* the Gpt 10 ms channel's notification (main_os.c), in the Gpt interrupt: takes a new sample */
void Runnables_SampleIsr(void);

#endif /* RUNNABLES_H */
