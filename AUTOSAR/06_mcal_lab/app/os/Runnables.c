/* Runnables.c - the runnables of the application on the OS (integration lab, I1). Provided code.
 * Each runnable calls the OS's lab trace hooks around its work (an RTE's trace hooks would sit there), so the OS knows when
 * it began and ended and which task job ran it. */
#include "Runnables.h"
#include "Os.h"
#include "vmcu.h"
#include "DoorLock.h"
#include "Comms.h"

#define OS_APP_RUNNABLE_ROW(n, p, d, c) { #n, p, d },
static const Os_LabRunnableType s_table[OS_APP_RUNNABLE_COUNT] = { OS_APP_RUNNABLES(OS_APP_RUNNABLE_ROW) };
#undef OS_APP_RUNNABLE_ROW

#define OS_APP_RUNNABLE_COST(n, p, d, c) c,
static const uint32 s_costUs[OS_APP_RUNNABLE_COUNT] = { OS_APP_RUNNABLES(OS_APP_RUNNABLE_COST) };
#undef OS_APP_RUNNABLE_COST

void Runnables_Declare(void)
{
    Os_Lab_DeclareRunnables(s_table, (uint8)OS_APP_RUNNABLE_COUNT);
    Os_Lab_DeclareLoadBudget(OS_APP_LOAD_BUDGET_PCT_X100);
}

static void cost(uint8 id) { if (s_costUs[id] != 0u) Vmcu_Compute((uint64)s_costUs[id] * 1000u); }

void RE_Ctrl_5ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Ctrl_5ms);
    cost(OS_APP_RE_Ctrl_5ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Ctrl_5ms);
}

void RE_Comms_10ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Comms_10ms);
    Comms_MainFunction();
    cost(OS_APP_RE_Comms_10ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Comms_10ms);
}

void RE_DoorLock_10ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_DoorLock_10ms);
    DoorLock_MainFunction();
    cost(OS_APP_RE_DoorLock_10ms);
    Os_Lab_RunnableEnd(OS_APP_RE_DoorLock_10ms);
}

void RE_Diag_100ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Diag_100ms);
    cost(OS_APP_RE_Diag_100ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Diag_100ms);
}
