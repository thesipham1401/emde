/* test_os_aurix.c - step 0 (provided code): the integration lab's OS kernel (os/Os.c, os/Os_Trace.c, os/Os_Race.c) and the
 * virtual MCU's interrupt nesting and mask, on configurations built here in C (the kernel never sees the generated Os_Cfg.c in the test program). */
#include <string.h>
#include "lab_test.h"
#include "Os.h"

#define MS 1000000ull
#define US 1000ull

enum { T_LOW, T_MID, T_MID2, T_HIGH, T_NON, T_COUNT };
enum { A_LOW, A_HIGH, A_NON, A_SPARE, A_COUNT };
#define SRC_A IRQ_QSPI1_TX   /* two interrupt sources the SPI bench never uses */
#define SRC_B IRQ_QSPI2_TX

/* ---------------------------------------------------------------- what the tasks and ISRs do (set per test) */
static char     s_log[512];
static uint64   s_lowCost, s_highCost, s_nonCost, s_aCost;
static int      s_lowActivatesHigh, s_highActivates, s_lowChains, s_lowNested, s_noTerminate, s_nonSchedules;
static int      s_afterTerminate, s_aRequestsB, s_bRequestsA, s_bActivatesHigh, s_aTerminates;
/* I2: Low takes resource s_lowRes - 1 and/or an interrupt lock (1 SuspendAll, 2 SuspendOS, 3 DisableAll) around its work */
static int      s_lowTwo, s_lowRes, s_lowLock, s_lowInLock, s_lowRequestsA, s_lowData, s_lowKeepsLock, s_highData, s_aData, s_aRes;
/* I3: Low pushes s_lowStack bytes; IsrA suspends all interrupts around its work (allowed in category 1) */
static int      s_lowStack, s_aSuspendsAll, s_hookCalls;
static StatusType s_hookErr;
static ProtectionReturnType s_proAnswer;
static StatusType s_r1, s_r2, s_r3;
static TaskType s_seenId;
static ISRType  s_seenIsr;

static void log_it(const char *s) { strncat(s_log, s, sizeof s_log - strlen(s_log) - 1u); }

ProtectionReturnType ProtectionHook(StatusType FatalError)
{
    s_hookCalls++;
    s_hookErr = FatalError;
    return s_proAnswer;
}

static void nested_terminate(void) { (void)TerminateTask(); s_afterTerminate = 1; }

static TASK(Low)
{
    log_it("L+ ");
    if (s_lowStack) Os_Lab_StackPush((uint16)s_lowStack);
    (void)GetTaskID(&s_seenId);
    if (s_lowTwo) { (void)GetResource(0u); (void)GetResource(1u); s_r1 = ReleaseResource(0u); s_r2 = ReleaseResource(1u); s_r3 = ReleaseResource(0u); }
    if (s_lowRes) s_r2 = GetResource((ResourceType)(s_lowRes - 1));
    if (s_lowLock == 1) SuspendAllInterrupts(); else if (s_lowLock == 2) SuspendOSInterrupts(); else if (s_lowLock == 3) DisableAllInterrupts();
    if (s_lowInLock == 1) s_r1 = ActivateTask(T_HIGH); else if (s_lowInLock == 2) s_r1 = TerminateTask();
    if (s_lowData) Os_Lab_DataBegin(0u, TRUE);
    if (s_lowCost) Vmcu_Compute(s_lowCost / 2u);
    if (s_lowActivatesHigh) (void)ActivateTask(T_HIGH);
    if (s_lowRequestsA) Vmcu_RequestIrq(SRC_A);
    if (s_lowCost) Vmcu_Compute(s_lowCost - s_lowCost / 2u);
    if (s_lowData) Os_Lab_DataEnd(0u);
    if (s_lowKeepsLock) return;   /* ends without TerminateTask, still holding what it took */
    if (s_lowLock || s_lowRes) log_it("r ");
    if (s_lowLock == 1) ResumeAllInterrupts(); else if (s_lowLock == 2) ResumeOSInterrupts(); else if (s_lowLock == 3) EnableAllInterrupts();
    if (s_lowRes) s_r3 = ReleaseResource((ResourceType)(s_lowRes - 1));
    if (s_lowNested) nested_terminate();
    log_it("L- ");
    if (s_lowChains) (void)ChainTask(T_MID);
    if (s_lowStack) Os_Lab_StackPop((uint16)s_lowStack);
    if (s_noTerminate) return;
    (void)TerminateTask();
}

static int s_midHalts;   /* I6: Mid shuts the OS down as EcuM_GoDownHaltPoll does, then halts */
static TASK(Mid)
{
    log_it("M+ ");
    if (s_midHalts) { ShutdownOS(E_OK); Os_Lab_Halt(); log_it("after-halt "); }
    log_it("M- ");
    (void)TerminateTask();
}
static TASK(Mid2) { log_it("M2+ M2- "); (void)TerminateTask(); }

static TASK(High)
{
    log_it("H+ ");
    if (s_highData) { Os_Lab_DataBegin(0u, FALSE); Os_Lab_DataEnd(0u); }
    if (s_highCost) Vmcu_Compute(s_highCost);
    if (s_highActivates == 1) { (void)ActivateTask(T_MID2); (void)ActivateTask(T_MID); }
    if (s_highActivates == 2) { s_r1 = ActivateTask(T_LOW); s_r2 = ActivateTask(T_LOW); s_r3 = ActivateTask(T_LOW); }
    log_it("H- ");
    (void)TerminateTask();
}

static TASK(Non)
{
    log_it("N+ ");
    Vmcu_Compute(s_nonCost);
    if (s_nonSchedules) (void)Schedule();
    log_it("N- ");
    (void)TerminateTask();
}

static void isr_a(void)
{
    log_it("A+ ");
    s_seenIsr = GetISRID();
    if (s_aSuspendsAll) SuspendAllInterrupts();
    if (s_aRes) s_r2 = GetResource(0u);
    if (s_aData) { Os_Lab_DataBegin(0u, TRUE); Vmcu_Compute(1u * US); Os_Lab_DataEnd(0u); }
    if (s_aRes == 1) s_r3 = ReleaseResource(0u);
    if (s_aCost) Vmcu_Compute(s_aCost / 2u);
    if (s_aRequestsB) Vmcu_RequestIrq(SRC_B);
    if (s_aCost) Vmcu_Compute(s_aCost - s_aCost / 2u);
    if (s_aTerminates) s_r1 = TerminateTask();
    if (s_aSuspendsAll) ResumeAllInterrupts();
    log_it("A- ");
}

static void isr_b(void)
{
    log_it("B+ ");
    if (s_bRequestsA) Vmcu_RequestIrq(SRC_A);
    if (s_bActivatesHigh) (void)ActivateTask(T_HIGH);
    Vmcu_Compute(10u * US);
    log_it("B- ");
}

/* ---------------------------------------------------------------- the configuration */
static Os_TaskConfigType s_tasks[T_COUNT];
static Os_CounterConfigType s_counter;
static Os_AlarmConfigType s_alarms[A_COUNT];
static Os_IsrConfigType s_isrs[2];
static Os_ResourceConfigType s_res[2];
static Os_ConfigType s_cfg;
static const char *const s_dataNames[1] = { "D" };

static void set_src(Irq_SourceType src, uint8 prio)
{
    if (src == SRC_A) Vmcu_AurixSrc.QSPISR[1][0] = SRC_SRE | prio;
    else Vmcu_AurixSrc.QSPISR[2][0] = SRC_SRE | prio;
}

static void alarm(int a, int task, TickType at, TickType cycle)
{
    s_alarms[a].Task = (TaskType)task;
    s_alarms[a].Autostart = TRUE;
    s_alarms[a].AlarmTime = at;
    s_alarms[a].CycleTime = cycle;
}

static void setup(void)
{
    static const char *const names[T_COUNT] = { "Low", "Mid", "Mid2", "High", "Non" };
    static void (*const entries[T_COUNT])(void) = { OsTask_Low, OsTask_Mid, OsTask_Mid2, OsTask_High, OsTask_Non };
    static const uint8 prios[T_COUNT] = { 1u, 5u, 5u, 9u, 3u };
    static const char *const anames[A_COUNT] = { "AlarmLow", "AlarmHigh", "AlarmNon", "AlarmSpare" };
    int i;
    Lab_Fresh();
    Os_Lab_Reset();
    Vmcu_SetEventHook(NULL);
    s_log[0] = '\0';
    s_lowCost = s_highCost = s_nonCost = s_aCost = 0u;
    s_lowActivatesHigh = s_highActivates = s_lowChains = s_lowNested = s_noTerminate = s_nonSchedules = 0;
    s_afterTerminate = s_aRequestsB = s_bRequestsA = s_bActivatesHigh = s_aTerminates = 0;
    s_lowTwo = s_lowRes = s_lowLock = s_lowInLock = s_lowRequestsA = s_lowData = s_lowKeepsLock = s_highData = s_aData = s_aRes = 0;
    s_lowStack = s_aSuspendsAll = s_hookCalls = s_midHalts = 0;
    s_hookErr = E_OK;
    s_proAnswer = PRO_TERMINATETASKISR;
    s_r1 = s_r2 = s_r3 = 0xFFu;
    s_seenId = 0xEEu;
    s_seenIsr = 0xEEu;
    for (i = 0; i < T_COUNT; i++) {
        s_tasks[i].Name = names[i];
        s_tasks[i].Entry = entries[i];
        s_tasks[i].Priority = prios[i];
        s_tasks[i].Preemptive = i == T_NON ? FALSE : TRUE;
        s_tasks[i].MaxActivations = 1u;
        s_tasks[i].Resources = 0u;
        s_tasks[i].StackSize = 0u;
        s_tasks[i].Autostart = FALSE;
    }
    s_counter.Name = "SystemTimer";
    s_counter.HwChannel = 2u;   /* STM1_CMP0 */
    s_counter.MaxAllowedValue = 0xFFFFu;
    s_counter.TicksPerBase = 1u;
    s_counter.MinCycle = 1u;
    s_counter.TickNs = 1000000u;
    s_counter.TimerHz = Vmcu_TimerClockHz();
    s_counter.StmPerTick = Vmcu_TimerClockHz() / 1000u;
    s_counter.IsrPriority = 50u;
    for (i = 0; i < A_COUNT; i++) {
        s_alarms[i].Name = anames[i];
        s_alarms[i].Counter = 0u;
        s_alarms[i].Task = T_LOW;
        s_alarms[i].Autostart = FALSE;
        s_alarms[i].AlarmTime = 1u;
        s_alarms[i].CycleTime = 0u;
    }
    s_isrs[0].Name = "IsrA"; s_isrs[0].Source = SRC_A; s_isrs[0].Category = OS_ISR_CATEGORY_2; s_isrs[0].Priority = 10u;
    s_isrs[1].Name = "IsrB"; s_isrs[1].Source = SRC_B; s_isrs[1].Category = OS_ISR_CATEGORY_2; s_isrs[1].Priority = 20u;
    s_isrs[0].Resources = s_isrs[1].Resources = 0u;
    s_res[0].Name = "R0"; s_res[0].Ceiling = 0u; s_res[0].IsrMask = 0u;
    s_res[1].Name = "R1"; s_res[1].Ceiling = 0u; s_res[1].IsrMask = 0u;
    s_cfg.Resources = s_res;
    s_cfg.ResourceCount = 2u;
    Os_Lab_DeclareData(s_dataNames, 1u);
    s_cfg.Tasks = s_tasks;
    s_cfg.TaskCount = T_COUNT;
    s_cfg.Counter = &s_counter;
    s_cfg.Alarms = s_alarms;
    s_cfg.AlarmCount = A_COUNT;
    s_cfg.Isrs = s_isrs;
    s_cfg.IsrCount = 2u;
    s_cfg.IsrStackSize = 0u;
    Os_Lab_UseConfig(&s_cfg);
    set_src(SRC_A, 10u);
    set_src(SRC_B, 20u);
    Irq_Install(SRC_A, isr_a);
    Irq_Install(SRC_B, isr_b);
}

static Os_LabTaskStatsType task_stats(TaskType t)
{
    Os_LabTaskStatsType s;
    Os_Lab_GetTaskStats(t, &s);
    return s;
}

/* the OS ticks 1 ms after StartOS, which comes a few register accesses after time 0: read the counter just after a tick */
static void run_past_ms(uint64_t ms)
{
    Lab_RunToMs(ms);
    Vmcu_RunFor(50u * US);
}

static void expect_log(const char *want)
{
    if (strcmp(s_log, want) != 0) Tlib_Fail(__FILE__, __LINE__, "order of events: got \"%s\", expected \"%s\"", s_log, want);
}

/* ---------------------------------------------------------------- tests */
static void cyclic_alarm_activates_its_task_every_cycle(void)
{
    alarm(A_LOW, T_LOW, 1u, 5u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(50u);   /* expiries at 1, 6, ..., 46 ms */
    EXPECT_EQ(task_stats(T_LOW).activations, 10u);
    EXPECT_EQ(task_stats(T_LOW).jobs, 10u);
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void more_urgent_task_preempts_at_the_end_of_the_isr(void)
{
    s_lowCost = 3u * MS;
    s_highCost = 200u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(10u);
    expect_log("L+ H+ H- L- ");
    EXPECT_EQ(task_stats(T_LOW).preemptions, 1u);
    EXPECT_NEAR(task_stats(T_LOW).execMaxNs, 3u * MS, 1000u);      /* the preemption does not count as Low's execution time */
    EXPECT_NEAR(task_stats(T_LOW).respMaxNs, 3200u * US, 5000u);   /* but it does count in Low's response time */
    EXPECT_NEAR(task_stats(T_HIGH).respMaxNs, 200u * US, 5000u);
}

static void equal_priorities_run_in_activation_order(void)
{
    s_highActivates = 1;   /* High activates Mid2 then Mid: both less urgent, they wait */
    alarm(A_HIGH, T_HIGH, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("H+ H- M2+ M2- M+ M- ");
}

static void task_activating_a_more_urgent_task_is_preempted_at_once(void)
{
    s_lowCost = 1u * MS;
    s_lowActivatesHigh = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(5u);
    expect_log("L+ H+ H- L- ");
}

static void non_preemptive_task_runs_to_its_end(void)
{
    s_nonCost = 2u * MS;
    alarm(A_NON, T_NON, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(6u);
    expect_log("N+ N- H+ H- ");
    EXPECT_EQ(task_stats(T_NON).preemptions, 0u);
}

static void schedule_lets_the_more_urgent_task_run(void)
{
    s_nonCost = 2u * MS;
    s_nonSchedules = 1;
    alarm(A_NON, T_NON, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(6u);
    expect_log("N+ H+ H- N- ");
}

static void activation_beyond_the_limit_is_lost(void)
{
    s_highActivates = 2;   /* High activates Low three times; Low has one activation */
    alarm(A_HIGH, T_HIGH, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r1, E_OK);
    EXPECT_EQ(s_r2, E_OS_LIMIT);
    EXPECT_EQ(s_r3, E_OS_LIMIT);
    EXPECT_EQ(task_stats(T_LOW).jobs, 1u);
    EXPECT_EQ(task_stats(T_LOW).lost, 2u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_LIMIT);
}

static void multiple_activations_are_queued(void)
{
    s_tasks[T_LOW].MaxActivations = 3u;
    s_highActivates = 2;
    alarm(A_HIGH, T_HIGH, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r3, E_OK);
    EXPECT_EQ(task_stats(T_LOW).jobs, 3u);
    expect_log("H+ H- L+ L- L+ L- L+ L- ");
}

static void terminate_task_does_not_return(void)
{
    s_lowNested = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ ");
    EXPECT_EQ(s_afterTerminate, 0);
    EXPECT_EQ(task_stats(T_LOW).jobs, 1u);
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void chain_task_activates_the_successor_after_the_end(void)
{
    s_lowChains = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ L- M+ M- ");
}

static void task_without_terminate_task_is_ended_and_reported(void)
{
    TaskStateType st = 0xEEu;
    s_noTerminate = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_MISSINGEND);
    EXPECT_EQ(GetTaskState(T_LOW, &st), E_OK);
    EXPECT_EQ(st, SUSPENDED);
    EXPECT_EQ(task_stats(T_LOW).jobs, 1u);
}

static void task_services_from_an_isr_are_callevel_errors(void)
{
    s_aTerminates = 1;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    EXPECT_EQ(s_r1, E_OS_CALLEVEL);
    expect_log("A+ A- ");
    EXPECT_EQ(s_seenIsr, 0u);   /* GetISRID: IsrA */
}

static void isrs_nest_by_priority(void)
{
    s_aCost = 100u * US;
    s_aRequestsB = 1;   /* the more urgent B interrupts A */
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    expect_log("A+ B+ B- A- ");
}

static void less_urgent_isr_waits_for_the_running_one(void)
{
    s_bRequestsA = 1;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_B);
    Lab_RunToMs(1u);
    expect_log("B+ B- A+ A- ");
}

static void tasks_switch_only_after_the_outermost_isr(void)
{
    s_aCost = 100u * US;
    s_aRequestsB = 1;
    s_bActivatesHigh = 1;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    expect_log("A+ B+ B- A- H+ H- ");
}

static void interrupt_without_osisr_is_dropped(void)
{
    s_cfg.IsrCount = 1u;   /* IsrB is not configured */
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_B);
    Lab_RunToMs(1u);
    expect_log("");
    EXPECT_EQ(Os_Lab_ErrorCount(), 1u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_ID);
}

static void osisr_priority_that_differs_from_the_src_warns_once(void)
{
    s_isrs[0].Priority = 7u;   /* the SRC says 10 */
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(2u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "IsrA expects priority 7") != NULL);
    expect_log("A+ A- A+ A- ");
}

static void relative_alarm_services(void)
{
    TickType left = 0u;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    EXPECT_EQ(SetRelAlarm(A_SPARE, 0u, 0u), E_OS_VALUE);
    EXPECT_EQ(SetRelAlarm(A_SPARE, 3u, 0u), E_OK);
    EXPECT_EQ(SetRelAlarm(A_SPARE, 3u, 0u), E_OS_STATE);
    EXPECT_EQ(GetAlarm(A_SPARE, &left), E_OK);
    EXPECT_EQ(left, 3u);
    Lab_RunToMs(5u);
    EXPECT_EQ(task_stats(T_LOW).jobs, 1u);
    EXPECT_EQ(GetAlarm(A_SPARE, &left), E_OS_NOFUNC);
    EXPECT_EQ(CancelAlarm(A_SPARE), E_OS_NOFUNC);
    EXPECT_EQ(SetRelAlarm(A_SPARE, 1u, 2u), E_OK);
    EXPECT_EQ(CancelAlarm(A_SPARE), E_OK);
    Lab_RunToMs(10u);
    EXPECT_EQ(task_stats(T_LOW).jobs, 1u);
    EXPECT_EQ(SetRelAlarm(A_COUNT, 1u, 0u), E_OS_ID);
}

static void counter_value_and_elapsed(void)
{
    TickType v = 0u, then, el = 0u;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    run_past_ms(4u);
    EXPECT_EQ(GetCounterValue(0u, &v), E_OK);
    EXPECT_EQ(v, 4u);
    then = v;
    run_past_ms(9u);
    EXPECT_EQ(GetElapsedValue(0u, &then, &el), E_OK);
    EXPECT_EQ(el, 5u);
    EXPECT_EQ(then, 9u);
}

static void counter_catches_up_after_a_late_tick(void)
{
    TickType v = 0u;
    s_counter.IsrPriority = 5u;   /* below IsrA (10): IsrA holds the tick back */
    s_aCost = 3500u * US;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(1u);
    Vmcu_RequestIrq(SRC_A);
    run_past_ms(8u);
    EXPECT_EQ(GetCounterValue(0u, &v), E_OK);
    EXPECT_EQ(v, 8u);   /* no tick is lost, the late ones are counted when the ISR runs */
}

static void task_id_and_state_services(void)
{
    TaskType id = 0u;
    TaskStateType st = 0xEEu;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    EXPECT_EQ(GetTaskID(&id), E_OK);
    EXPECT_EQ(id, INVALID_TASK);
    EXPECT_EQ(GetTaskState(T_LOW, &st), E_OK);
    EXPECT_EQ(st, SUSPENDED);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_seenId, T_LOW);
    EXPECT_EQ(ActivateTask(T_COUNT), E_OS_ID);
    EXPECT_EQ(TerminateTask(), E_OS_CALLEVEL);   /* from the test: not a task */
    EXPECT_EQ(GetActiveApplicationMode(), OSDEFAULTAPPMODE);
}

static void wrong_timer_frequency_warns_at_start(void)
{
    s_counter.TimerHz = Vmcu_TimerClockHz() * 2u;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "Mcu_InitClock") != NULL);
}

static const Os_LabRunnableType s_runnables[1] = { { "RE_Low", 5000u, 500u } };

static TASK(Measured)
{
    Os_Lab_RunnableBegin(0u);
    Vmcu_Compute(1u * MS);
    Os_Lab_RunnableEnd(0u);
    (void)TerminateTask();
}

static void load_and_runnable_statistics(void)
{
    Os_LabLoadType load;
    Os_LabRunnableStatsType rs;
    s_tasks[T_LOW].Entry = OsTask_Measured;
    alarm(A_LOW, T_LOW, 1u, 5u);
    Os_Lab_DeclareRunnables(s_runnables, 1u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(100u);
    Os_Lab_GetLoad(&load);
    Os_Lab_GetRunnableStats(0u, &rs);
    EXPECT_EQ(load.windows, 10u);
    EXPECT_NEAR(load.maxPctX100, 2000u, 20u);   /* two 1 ms jobs in each 10 ms window, the ticks' ISRs a little more */
    EXPECT_EQ(rs.runs, 20u);
    EXPECT_EQ(rs.misses, 20u);                  /* 1 ms is over the 500 us deadline */
    EXPECT_NEAR(rs.respMaxNs, 1u * MS, 5000u);
}

static int s_metaSeen;
static void meta_hook(const char *line) { if (strstr(line, "\"type\":\"osMeta\"") != NULL) s_metaSeen = strstr(line, "\"name\":\"High\",\"prio\":9") != NULL ? 2 : 1; }

static void start_emits_the_meta_event(void)
{
    s_metaSeen = 0;
    Vmcu_SetEventHook(meta_hook);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_metaSeen, 2);
}

static void reset_switches_nesting_off(void)
{
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_Reset();   /* a fresh MCU: no OS, one ISR at a time */
    Irq_Install(SRC_A, isr_a);
    Irq_Install(SRC_B, isr_b);
    set_src(SRC_A, 10u);
    set_src(SRC_B, 20u);
    s_aCost = 100u * US;
    s_aRequestsB = 1;
    Vmcu_RequestIrq(SRC_A);
    Vmcu_RunFor(1u * MS);
    expect_log("A+ A- B+ B- ");
}

static void nested_isr_time_is_counted_once(void)
{
    Vmcu_LoadStats ls;
    Vmcu_SetIrqNesting(1);   /* the virtual MCU alone, no OS */
    Vmcu_LoadReset();
    s_aCost = 1u * MS;
    s_aRequestsB = 1;        /* B (10 us) nests in the middle of A (1 ms) */
    Vmcu_RequestIrq(SRC_A);
    Vmcu_RunFor(15u * MS);
    expect_log("A+ B+ B- A- ");
    Vmcu_LoadGet(&ls);
    EXPECT_NEAR(ls.isrPctMaxX100, 1010u, 2u);   /* 1.01 ms of a 10 ms window */
}


/* ---------------------------------------------------------------- I2: resources, interrupt locks, the race detector */
static Os_LabLockStatsType lock_stats(uint8 lock)
{
    Os_LabLockStatsType s;
    Os_Lab_GetLockStats(lock, &s);
    return s;
}
static Os_LabDataStatsType data_stats(void)
{
    Os_LabDataStatsType s;
    Os_Lab_GetDataStats(0u, &s);
    return s;
}
/* R0 shared by Low and High: ceiling 9 */
static void r0_for_low_and_high(void)
{
    s_tasks[T_LOW].Resources = s_tasks[T_HIGH].Resources = 1u;
    s_res[0].Ceiling = 9u;
}

static void resource_ceiling_holds_off_a_more_urgent_task_until_release(void)
{
    r0_for_low_and_high();
    s_lowRes = 1;
    s_lowCost = 3u * MS;
    alarm(A_LOW, T_LOW, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(8u);
    expect_log("L+ r H+ H- L- ");   /* High runs at ReleaseResource, not at its activation */
    EXPECT_EQ(s_r2, E_OK);
    EXPECT_EQ(s_r3, E_OK);
    EXPECT_EQ(lock_stats(0u).count, 1u);
    EXPECT_NEAR(lock_stats(0u).holdMaxNs, 3u * MS, 5000u);
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void task_above_the_ceiling_still_preempts(void)
{
    s_tasks[T_LOW].Resources = s_tasks[T_MID].Resources = 1u;
    s_res[0].Ceiling = 5u;   /* Mid's priority: High (9) is above it */
    s_lowRes = 1;
    s_lowCost = 3u * MS;
    alarm(A_LOW, T_LOW, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(8u);
    expect_log("L+ H+ H- r L- ");
}

static void resource_the_task_does_not_reference_is_an_access_error(void)
{
    s_res[0].Ceiling = 9u;   /* Low has no OsTaskResourceRef to it */
    s_lowRes = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r2, E_OS_ACCESS);
    EXPECT_EQ(s_r3, E_OS_NOFUNC);   /* the release of a resource it never got */
}

static void terminate_task_holding_a_resource_is_refused(void)
{
    r0_for_low_and_high();
    s_lowRes = 1;
    s_lowInLock = 2;   /* TerminateTask while holding R0 */
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r1, E_OS_RESOURCE);
    expect_log("L+ r L- ");          /* refused: the task carried on, released R0 and terminated */
    EXPECT_EQ(s_r3, E_OK);
}

static void task_ending_with_a_resource_gets_it_released(void)
{
    r0_for_low_and_high();
    s_lowRes = 1;
    s_lowKeepsLock = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    alarm(A_HIGH, T_HIGH, 3u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(5u);
    expect_log("L+ H+ H- ");         /* R0 was released at Low's end, so High ran */
    EXPECT_EQ(Os_Lab_LastError(), E_OS_RESOURCE);
}

static void resources_are_released_in_reverse_order(void)
{
    s_tasks[T_LOW].Resources = 3u;
    s_res[0].Ceiling = s_res[1].Ceiling = 1u;
    s_lowTwo = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r1, E_OS_NOFUNC);   /* R0 before R1: refused */
    EXPECT_EQ(s_r2, E_OK);
    EXPECT_EQ(s_r3, E_OK);
    EXPECT_EQ(GetResource(0u), E_OS_CALLEVEL);   /* from no task and no ISR */
}

static void isr_resource_masks_the_isr_while_held(void)
{
    s_tasks[T_LOW].Resources = 1u;
    s_isrs[0].Resources = 1u;
    s_res[0].Ceiling = 1u;
    s_res[0].IsrMask = 11u;   /* IsrA's priority 10, plus one */
    s_lowRes = 1;
    s_lowRequestsA = 1;
    s_lowCost = 200u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ r A+ A- L- ");
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void isr_takes_a_resource_it_references(void)
{
    s_isrs[0].Resources = 1u;
    s_res[0].IsrMask = 11u;
    s_aRes = 1;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    EXPECT_EQ(s_r2, E_OK);
    EXPECT_EQ(s_r3, E_OK);
    EXPECT_EQ(Vmcu_IrqMask(), 0u);
    s_isrs[0].Resources = 0u;   /* not referenced: refused */
    s_aRes = 2;
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(2u);
    EXPECT_EQ(s_r2, E_OS_ACCESS);
}

static void isr_ending_with_a_resource_gets_it_released(void)
{
    s_isrs[0].Resources = 1u;
    s_res[0].IsrMask = 11u;
    s_aRes = 2;   /* no release */
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_RESOURCE);
    EXPECT_EQ(Vmcu_IrqMask(), 0u);
}

static void suspend_all_defers_interrupts_and_measures_the_lock(void)
{
    s_lowLock = 1;
    s_lowRequestsA = 1;
    s_lowCost = 100u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ r A+ A- L- ");
    EXPECT_EQ(lock_stats(OS_LAB_LOCK_ALL_INTERRUPTS(&s_cfg)).count, 1u);
    EXPECT_NEAR(lock_stats(OS_LAB_LOCK_ALL_INTERRUPTS(&s_cfg)).holdMaxNs, 100u * US, 2000u);
}

static void disable_all_defers_interrupts(void)
{
    s_lowLock = 3;
    s_lowRequestsA = 1;
    s_lowCost = 100u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ r A+ A- L- ");
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void suspend_os_masks_the_os_isrs(void)
{
    s_lowLock = 2;
    s_lowRequestsA = 1;
    s_lowCost = 100u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ r A+ A- L- ");
    EXPECT_EQ(lock_stats(OS_LAB_LOCK_OS_INTERRUPTS(&s_cfg)).count, 1u);
}

static void os_service_with_interrupts_suspended_is_disabledint(void)
{
    s_lowLock = 1;
    s_lowInLock = 1;   /* ActivateTask(High) inside the lock */
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(s_r1, E_OS_DISABLEDINT);
    expect_log("L+ r L- ");
}

static void task_ending_with_interrupts_suspended_gets_them_back(void)
{
    s_lowLock = 1;
    s_lowKeepsLock = 1;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_DISABLEDINT);
    EXPECT_EQ(Vmcu_IrqMask(), 0u);
    Lab_RunToMs(5u);
    EXPECT_TRUE(task_stats(T_LOW).jobs == 1u);   /* the OS ticks on: the counter's ISR was not left masked */
}

static void resume_without_suspend_is_reported(void)
{
    Os_Lab_Start(OSDEFAULTAPPMODE);
    ResumeAllInterrupts();
    EXPECT_EQ(Os_Lab_LastError(), E_OS_NOFUNC);
    DisableAllInterrupts();
    DisableAllInterrupts();
    EXPECT_EQ(Os_Lab_ErrorCount(), 2u);
    EnableAllInterrupts();
    EXPECT_EQ(Vmcu_IrqMask(), 0u);
}

static void unprotected_shared_data_is_a_race(void)
{
    s_lowData = 1;     /* Low writes D for 3 ms */
    s_highData = 1;    /* High reads D */
    s_lowCost = 3u * MS;
    alarm(A_LOW, T_LOW, 1u, 5u);
    alarm(A_HIGH, T_HIGH, 2u, 5u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(20u);
    EXPECT_TRUE(data_stats().races >= 1u);   /* Low's writes: High could preempt them (it does) */
    EXPECT_TRUE(data_stats().torn >= 1u);    /* High read D in the middle of Low's write */
}

static void resource_protected_shared_data_is_no_race(void)
{
    r0_for_low_and_high();
    s_lowRes = 1;
    s_lowData = 1;
    s_highData = 1;
    s_lowCost = 3u * MS;
    alarm(A_LOW, T_LOW, 1u, 5u);
    alarm(A_HIGH, T_HIGH, 2u, 5u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(20u);
    EXPECT_EQ(data_stats().races, 0u);
    EXPECT_EQ(data_stats().torn, 0u);
    EXPECT_TRUE(data_stats().accesses >= 6u);
}

static void isr_shared_data_needs_an_interrupt_lock(void)
{
    int locked;
    for (locked = 0; locked <= 1; locked++) {
        setup();
        s_aData = 1;       /* IsrA writes D */
        s_lowData = 1;     /* Low writes D and requests IsrA in the middle */
        s_lowRequestsA = 1;
        s_lowLock = locked ? 2 : 0;   /* SuspendOSInterrupts around it */
        s_lowCost = 100u * US;
        alarm(A_LOW, T_LOW, 1u, 0u);
        Os_Lab_Start(OSDEFAULTAPPMODE);
        Vmcu_RequestIrq(SRC_A);       /* IsrA runs once first, so the detector knows it writes D */
        Lab_RunToMs(3u);
        if (locked) {
            EXPECT_EQ(data_stats().races, 0u);
            EXPECT_EQ(data_stats().torn, 0u);
        } else {
            EXPECT_TRUE(data_stats().races >= 1u);
            EXPECT_EQ(data_stats().torn, 1u);
        }
    }
}

static int s_raceSeen;
static void race_hook(const char *line) { if (strstr(line, "\"type\":\"race\"") != NULL && strstr(line, "\"kind\":\"possible\"") != NULL) s_raceSeen++; }

static void a_race_is_reported_once_per_pair(void)
{
    s_raceSeen = 0;
    s_lowData = 1;
    s_highData = 1;
    s_lowCost = 3u * MS;
    alarm(A_LOW, T_LOW, 1u, 5u);
    alarm(A_HIGH, T_HIGH, 2u, 5u);
    Vmcu_SetEventHook(race_hook);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(30u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_raceSeen, 1);
    EXPECT_TRUE(data_stats().races >= 4u);
}

/* ---------------------------------------------------------------- I3: category 1 ISRs and stacks */
static void make_a_category_1(void)
{
    s_isrs[0].Category = OS_ISR_CATEGORY_1;
    s_isrs[0].Priority = 60u;   /* above every category 2 ISR and the counter (50) */
    set_src(SRC_A, 60u);
}

static void category_1_isr_is_not_masked_by_suspend_os(void)
{
    make_a_category_1();
    s_lowLock = 2;
    s_lowRequestsA = 1;
    s_lowCost = 100u * US;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    expect_log("L+ A+ A- r L- ");   /* category 2 waits for ResumeOSInterrupts: "L+ r A+ A- L- " */
}

static void category_1_isr_calling_the_os_is_a_callevel_error(void)
{
    make_a_category_1();
    s_aSuspendsAll = 1;   /* SuspendAll/ResumeAll are allowed */
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(1u);
    expect_log("A+ A- ");
    EXPECT_EQ(s_seenIsr, INVALID_ISR);   /* GetISRID is refused */
    EXPECT_EQ(Os_Lab_ErrorCount(), 1u);
    EXPECT_EQ(Os_Lab_LastError(), E_OS_CALLEVEL);
}

static void task_stack_peak_counts_the_frame_and_the_pushes(void)
{
    Os_LabStackStatsType st;
    s_lowStack = 200;
    alarm(A_LOW, T_LOW, 1u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(3u);
    Os_Lab_GetTaskStackStats(T_LOW, &st);
    EXPECT_EQ(st.size, OS_LAB_DEFAULT_STACK_BYTES);
    EXPECT_EQ(st.peak, OS_LAB_TASK_FRAME_BYTES + 200u);
    Os_Lab_GetTaskStackStats(T_HIGH, &st);
    EXPECT_EQ(st.peak, 0u);   /* never ran */
}

static void nested_isrs_add_up_on_the_interrupt_stack(void)
{
    Os_LabStackStatsType st;
    s_aCost = 100u * US;
    s_aRequestsB = 1;
    s_cfg.IsrStackSize = 512u;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(3u);
    Os_Lab_GetIsrStackStats(&st);
    EXPECT_EQ(st.size, 512u);
    EXPECT_EQ(st.peak, 2u * OS_LAB_ISR_FRAME_BYTES);
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void task_stack_overflow_ends_the_task_through_the_protection_hook(void)
{
    Os_LabStackStatsType st;
    s_lowStack = 200;
    s_tasks[T_LOW].StackSize = 256u;   /* 96 + 200 does not fit */
    alarm(A_LOW, T_LOW, 1u, 5u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(8u);
    expect_log("L+ L+ ");               /* ended at the push both times, the next activation runs again */
    EXPECT_EQ(s_hookCalls, 2);
    EXPECT_EQ(s_hookErr, E_OS_STACKFAULT);
    EXPECT_EQ(task_stats(T_LOW).jobs, 2u);
    Os_Lab_GetTaskStackStats(T_LOW, &st);
    EXPECT_EQ(st.peak, OS_LAB_TASK_FRAME_BYTES + 200u);   /* the peak shows the need, above the size */
    EXPECT_EQ(Os_Lab_LastError(), E_OS_STACKFAULT);
}

static void interrupt_stack_overflow_shuts_the_os_down(void)
{
    s_aCost = 100u * US;
    s_aRequestsB = 1;
    s_cfg.IsrStackSize = 100u;          /* one ISR fits, two nested do not */
    alarm(A_LOW, T_LOW, 2u, 0u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Vmcu_RequestIrq(SRC_A);
    Lab_RunToMs(4u);
    EXPECT_EQ(s_hookCalls, 1);
    EXPECT_TRUE(strstr(s_log, "L+") == NULL);   /* the OS is down: the alarm no longer activates Low */
}

/* ---------------------------------------------------------------- I4: autostart */
static void autostart_tasks_run_at_start_by_priority(void)
{
    s_tasks[T_LOW].Autostart = TRUE;
    s_tasks[T_HIGH].Autostart = TRUE;
    Os_Lab_Start(OSDEFAULTAPPMODE);
    expect_log("H+ H- L+ L- ");   /* both activated by StartOS, the more urgent first, before any tick */
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);
}

static void shutdown_and_halt_from_a_task_end_everything(void)
{
    s_midHalts = 1;
    s_tasks[T_MID].Autostart = TRUE;
    s_tasks[T_LOW].Autostart = TRUE;
    alarm(A_LOW, T_LOW, 1u, 1u);
    Os_Lab_Start(OSDEFAULTAPPMODE);
    Lab_RunToMs(5u);
    expect_log("M+ ");   /* the code after Os_Lab_Halt never runs; Low, ready behind Mid, and the alarm never run either */
    EXPECT_EQ(Os_Lab_ErrorCount(), 0u);   /* ShutdownOS(E_OK) is an orderly shutdown, no error */
}

static const Tlib_Case cases[] = {
    TLIB_CASE(0, cyclic_alarm_activates_its_task_every_cycle),
    TLIB_CASE(0, more_urgent_task_preempts_at_the_end_of_the_isr),
    TLIB_CASE(0, equal_priorities_run_in_activation_order),
    TLIB_CASE(0, task_activating_a_more_urgent_task_is_preempted_at_once),
    TLIB_CASE(0, non_preemptive_task_runs_to_its_end),
    TLIB_CASE(0, schedule_lets_the_more_urgent_task_run),
    TLIB_CASE(0, activation_beyond_the_limit_is_lost),
    TLIB_CASE(0, multiple_activations_are_queued),
    TLIB_CASE(0, terminate_task_does_not_return),
    TLIB_CASE(0, chain_task_activates_the_successor_after_the_end),
    TLIB_CASE(0, task_without_terminate_task_is_ended_and_reported),
    TLIB_CASE(0, task_services_from_an_isr_are_callevel_errors),
    TLIB_CASE(0, isrs_nest_by_priority),
    TLIB_CASE(0, less_urgent_isr_waits_for_the_running_one),
    TLIB_CASE(0, tasks_switch_only_after_the_outermost_isr),
    TLIB_CASE(0, interrupt_without_osisr_is_dropped),
    TLIB_CASE(0, osisr_priority_that_differs_from_the_src_warns_once),
    TLIB_CASE(0, relative_alarm_services),
    TLIB_CASE(0, counter_value_and_elapsed),
    TLIB_CASE(0, counter_catches_up_after_a_late_tick),
    TLIB_CASE(0, task_id_and_state_services),
    TLIB_CASE(0, wrong_timer_frequency_warns_at_start),
    TLIB_CASE(0, load_and_runnable_statistics),
    TLIB_CASE(0, start_emits_the_meta_event),
    TLIB_CASE(0, reset_switches_nesting_off),
    TLIB_CASE(0, nested_isr_time_is_counted_once),
    TLIB_CASE(0, resource_ceiling_holds_off_a_more_urgent_task_until_release),
    TLIB_CASE(0, task_above_the_ceiling_still_preempts),
    TLIB_CASE(0, resource_the_task_does_not_reference_is_an_access_error),
    TLIB_CASE(0, terminate_task_holding_a_resource_is_refused),
    TLIB_CASE(0, task_ending_with_a_resource_gets_it_released),
    TLIB_CASE(0, resources_are_released_in_reverse_order),
    TLIB_CASE(0, isr_resource_masks_the_isr_while_held),
    TLIB_CASE(0, isr_takes_a_resource_it_references),
    TLIB_CASE(0, isr_ending_with_a_resource_gets_it_released),
    TLIB_CASE(0, suspend_all_defers_interrupts_and_measures_the_lock),
    TLIB_CASE(0, disable_all_defers_interrupts),
    TLIB_CASE(0, suspend_os_masks_the_os_isrs),
    TLIB_CASE(0, os_service_with_interrupts_suspended_is_disabledint),
    TLIB_CASE(0, task_ending_with_interrupts_suspended_gets_them_back),
    TLIB_CASE(0, resume_without_suspend_is_reported),
    TLIB_CASE(0, unprotected_shared_data_is_a_race),
    TLIB_CASE(0, resource_protected_shared_data_is_no_race),
    TLIB_CASE(0, isr_shared_data_needs_an_interrupt_lock),
    TLIB_CASE(0, a_race_is_reported_once_per_pair),
    TLIB_CASE(0, category_1_isr_is_not_masked_by_suspend_os),
    TLIB_CASE(0, category_1_isr_calling_the_os_is_a_callevel_error),
    TLIB_CASE(0, task_stack_peak_counts_the_frame_and_the_pushes),
    TLIB_CASE(0, nested_isrs_add_up_on_the_interrupt_stack),
    TLIB_CASE(0, task_stack_overflow_ends_the_task_through_the_protection_hook),
    TLIB_CASE(0, interrupt_stack_overflow_shuts_the_os_down),
    TLIB_CASE(0, autostart_tasks_run_at_start_by_priority),
    TLIB_CASE(0, shutdown_and_halt_from_a_task_end_everything),
};

const Tlib_Suite Suite_Os = { "Os", setup, cases, TLIB_COUNT(cases) };
