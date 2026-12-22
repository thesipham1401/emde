/* Runnables.c - the runnables of the application on the OS (integration lab, I1–I3). Provided code.
 * Each runnable calls the OS's lab trace hooks around its work (an RTE's trace hooks would sit there), so the OS knows when
 * it began and ended and which task job ran it. The shared data is framed by Os_Lab_DataBegin/End for the lab's race detector
 * and protected by the exclusive areas (Rte_Ea.h), whose mechanism the configuration chooses. */
#include "Runnables.h"
#include "Os.h"
#include "Rte_Ea.h"
#include "vmcu.h"
#include "DoorLock.h"
#include "Comms.h"
#include "Modes.h"

#define OS_APP_RUNNABLE_ROW(n, p, d, c) { #n, p, d },
static const Os_LabRunnableType s_table[OS_APP_RUNNABLE_COUNT] = { OS_APP_RUNNABLES(OS_APP_RUNNABLE_ROW) };
#undef OS_APP_RUNNABLE_ROW

#define OS_APP_RUNNABLE_COST(n, p, d, c) c,
static const uint32 s_costUs[OS_APP_RUNNABLE_COUNT] = { OS_APP_RUNNABLES(OS_APP_RUNNABLE_COST) };
#undef OS_APP_RUNNABLE_COST

#define OS_APP_DATA_NAME(n) #n,
static const char *const s_dataNames[OS_APP_DATA_COUNT] = { OS_APP_DATA(OS_APP_DATA_NAME) };
#undef OS_APP_DATA_NAME

void Runnables_Declare(void)
{
    Os_Lab_DeclareRunnables(s_table, (uint8)OS_APP_RUNNABLE_COUNT);
    Os_Lab_DeclareLoadBudget(OS_APP_LOAD_BUDGET_PCT_X100);
    Os_Lab_DeclareData(s_dataNames, (uint8)OS_APP_DATA_COUNT);
    Os_Lab_DeclareLockBudgets(OS_APP_INT_LOCK_BUDGET_US, OS_APP_RESOURCE_BUDGET_US);
    Os_Lab_DeclareStackBudget(OS_APP_STACK_BUDGET_BYTES, OS_APP_STACK_MARGIN_PCT);
}

/* ---------------------------------------------------------------- the shared data (I2) */
#define DIAG_WORDS 8u
#define SAMPLE_WORDS 4u
#define DIAG_WRITE_NS_PER_WORD 10000u   /* RE_Diag_100ms: 80 us to write the record */
#define DIAG_READ_NS_PER_WORD   1000u   /* RE_Ctrl_5ms: 8 us to copy it */
#define SAMPLE_NS_PER_WORD      2000u   /* both sides: 8 us */
static volatile uint32 s_diagData[DIAG_WORDS];
static volatile uint32 s_sample[SAMPLE_WORDS];
static uint32 s_diagSeq, s_sampleSeq;
static uint32 s_ctrlDiag[DIAG_WORDS], s_ctrlSample[SAMPLE_WORDS];   /* RE_Ctrl_5ms's copies */

void Runnables_SampleIsr(void)
{
    uint8 i;
    Os_Lab_StackPush(OS_APP_STACK_SAMPLE_ISR);
    s_sampleSeq++;
    Rte_Enter(EA_Sample);
    Os_Lab_DataBegin(OS_APP_DATA_Sample, TRUE);
    for (i = 0u; i < SAMPLE_WORDS; i++) { s_sample[i] = s_sampleSeq; Vmcu_Compute(SAMPLE_NS_PER_WORD); }
    Os_Lab_DataEnd(OS_APP_DATA_Sample);
    Rte_Exit(EA_Sample);
    Os_Lab_StackPop(OS_APP_STACK_SAMPLE_ISR);
}

static void ctrl_read_inputs(void)
{
    uint8 i;
    Rte_Enter(EA_Sample);
    Os_Lab_DataBegin(OS_APP_DATA_Sample, FALSE);
    for (i = 0u; i < SAMPLE_WORDS; i++) { s_ctrlSample[i] = s_sample[i]; Vmcu_Compute(SAMPLE_NS_PER_WORD); }
    Os_Lab_DataEnd(OS_APP_DATA_Sample);
    Rte_Exit(EA_Sample);
    Rte_Enter(EA_DiagData);
    Os_Lab_DataBegin(OS_APP_DATA_DiagData, FALSE);
    for (i = 0u; i < DIAG_WORDS; i++) { s_ctrlDiag[i] = s_diagData[i]; Vmcu_Compute(DIAG_READ_NS_PER_WORD); }
    Os_Lab_DataEnd(OS_APP_DATA_DiagData);
    Rte_Exit(EA_DiagData);
}
#define CTRL_READ_NS (SAMPLE_WORDS * SAMPLE_NS_PER_WORD + DIAG_WORDS * DIAG_READ_NS_PER_WORD)

static void diag_write_record(void)
{
    uint8 i;
    s_diagSeq++;
    Rte_Enter(EA_DiagData);
    Os_Lab_DataBegin(OS_APP_DATA_DiagData, TRUE);
    for (i = 0u; i < DIAG_WORDS; i++) { s_diagData[i] = s_diagSeq; Vmcu_Compute(DIAG_WRITE_NS_PER_WORD); }
    Os_Lab_DataEnd(OS_APP_DATA_DiagData);
    Rte_Exit(EA_DiagData);
}
#define DIAG_WRITE_NS (DIAG_WORDS * DIAG_WRITE_NS_PER_WORD)

static void cost(uint8 id) { if (s_costUs[id] != 0u) Vmcu_Compute((uint64)s_costUs[id] * 1000u); }
/* the cost minus the part the shared-data accesses already took */
static void cost_less(uint8 id, uint64 ns) { uint64 c = (uint64)s_costUs[id] * 1000u; if (c > ns) Vmcu_Compute(c - ns); }

void RE_Ctrl_5ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Ctrl_5ms);
    Os_Lab_StackPush(OS_APP_STACK_RE_Ctrl_5ms);
    ctrl_read_inputs();
    cost_less(OS_APP_RE_Ctrl_5ms, CTRL_READ_NS);
    Os_Lab_StackPop(OS_APP_STACK_RE_Ctrl_5ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Ctrl_5ms);
}

void RE_Comms_10ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Comms_10ms);
    Os_Lab_StackPush(OS_APP_STACK_RE_Comms_10ms);
    Comms_MainFunction();
    Modes_CommsRequest();   /* I6 */
    cost(OS_APP_RE_Comms_10ms);
    Os_Lab_StackPop(OS_APP_STACK_RE_Comms_10ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Comms_10ms);
}

void RE_DoorLock_10ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_DoorLock_10ms);
    Os_Lab_StackPush(OS_APP_STACK_RE_DoorLock_10ms);
    DoorLock_MainFunction();
    Modes_Kl15Request();    /* I6 */
    cost(OS_APP_RE_DoorLock_10ms);
    Os_Lab_StackPop(OS_APP_STACK_RE_DoorLock_10ms);
    Os_Lab_RunnableEnd(OS_APP_RE_DoorLock_10ms);
}

void RE_Diag_100ms(void)
{
    Os_Lab_RunnableBegin(OS_APP_RE_Diag_100ms);
    Os_Lab_StackPush(OS_APP_STACK_RE_Diag_100ms);
    cost_less(OS_APP_RE_Diag_100ms, DIAG_WRITE_NS);
    diag_write_record();
    Os_Lab_StackPop(OS_APP_STACK_RE_Diag_100ms);
    Os_Lab_RunnableEnd(OS_APP_RE_Diag_100ms);
}
