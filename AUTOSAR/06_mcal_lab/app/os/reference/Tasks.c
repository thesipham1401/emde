/* reference/Tasks.c - the reference task bodies (integration lab, step 19), for the reference Os configuration of
 * tools/oscfg.py (REFERENCE): one task per period, rate-monotonic priorities (the shorter the period, the more urgent),
 * all fully preemptive, so the long Diag job never holds up Ctrl or Comms. */
#include "Os.h"
#include "Os_Cfg.h"
#include "Runnables.h"
#include "EcuM.h"
#include "BswM.h"

/* I4: autostart (StartOS activates it) and the most urgent task, so the rest of the start-up (the RTE start) is done before the
 * first runnable runs */
TASK(Task_Init)
{
    EcuM_StartupTwo();
    TerminateTask();
}

TASK(Task_5ms)
{
    RE_Ctrl_5ms();
    TerminateTask();
}

TASK(Task_10ms)
{
    RE_Comms_10ms();      /* first: its SPI items have 1 ms deadlines of their own (§4) */
    RE_DoorLock_10ms();
    BswM_MainFunction();  /* I6: its timers (the post-run) count here and its deferred ports are arbitrated (§7) */
    TerminateTask();
}

TASK(Task_100ms)
{
    RE_Diag_100ms();
    TerminateTask();
}
