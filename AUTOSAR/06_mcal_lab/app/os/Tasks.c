/* Tasks.c - YOUR task bodies (integration lab, step 19). The reference is app/os/reference/Tasks.c: read it only after trying.
 *
 * Every OsTask of the Os module in config/aurix/Mcal.arxml needs a body here, named after the task:
 *
 *     TASK(Task_10ms)            the task's SHORT-NAME; the generator declares OsTask_Task_10ms in Os_Cfg.h
 *     {
 *         RE_Comms_10ms();       the runnables of app/os/Runnables.h that run in this task, in order
 *         TerminateTask();       every task ends with TerminateTask (a task that just returns is an E_OS_MISSINGEND error)
 *     }
 *
 * Which runnable goes into which task, and the tasks' priorities, preemption and alarm offsets, decide whether the runnables meet
 * §5 Timing of the Requirements page (step 20). Run python tools/build.py timing to see where the time goes, and the dashboard's
 * Timeline tab (node tools/dashboard.mjs --os) to watch it.
 *
 * Step 23 (the start-up, ecum/EcuM.h): EcuMLabDriverInitListTwo runs from EcuM_StartupTwo(), which one task calls once, the
 * task StartOS activates itself (OsTaskAutostart) and the most urgent, so the rest of the start-up is done before any runnable:
 *
 *     TASK(Task_Init) { EcuM_StartupTwo(); TerminateTask(); }      with #include "EcuM.h"
 *
 * Step 24 (the modes, bswm/BswM.h): BswM counts its timers and arbitrates its deferred requests in BswM_MainFunction(), which a
 * task calls every BswMMainFunctionPeriod (with #include "BswM.h"); the runnables already send BswM the KL15 and Comms requests
 * (app/os/Modes.h). */
#include "Os.h"
#include "Os_Cfg.h"
#include "Runnables.h"

/* TODO step 19: your TASK() bodies */
