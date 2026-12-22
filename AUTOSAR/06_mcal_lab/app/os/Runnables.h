/* Runnables.h - the runnables of the application on the OS (integration lab, I1). Provided: map them to tasks in Tasks.c.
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

/* the shared data (I2): DiagData, a record RE_Diag_100ms writes (8 words, 10 us each) and RE_Ctrl_5ms reads (1 us each), in the
 * exclusive area EA_DiagData; Sample, the newest sample the Gpt 10 ms interrupt writes (4 words, 2 us each) and RE_Ctrl_5ms reads
 * (2 us each), in EA_Sample. The lock budgets are §5 of the Requirements page. */
#define OS_APP_DATA(X) X(DiagData) X(Sample)
#define OS_APP_DATA_ENUM(n) OS_APP_DATA_##n,
enum { OS_APP_DATA(OS_APP_DATA_ENUM) OS_APP_DATA_COUNT };
#undef OS_APP_DATA_ENUM
#define OS_APP_INT_LOCK_BUDGET_US 20u    /* an interrupt lock (DisableAll, SuspendAll, SuspendOS) holds off every ISR: at most 20 us */
#define OS_APP_RESOURCE_BUDGET_US 200u   /* a resource held blocks the tasks up to its ceiling: at most 200 us */

/* the Gpt 10 ms channel's notification (main_os.c), in the Gpt interrupt: takes a new sample */
void Runnables_SampleIsr(void);

#endif /* RUNNABLES_H */
