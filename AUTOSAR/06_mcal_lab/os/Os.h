/* Os.h - the integration lab's OS (I1): an OSEK/AUTOSAR OS subset on the virtual MCU (AURIX only).
 * Provided code: read it, configure it (module Os in config/aurix/Mcal.arxml), do not change it. Design:
 * docs/2026-12-22-integration-lab-design.md §6.
 *
 * What it is: basic tasks (BCC1, BCC2) with fixed priorities (a higher number is more urgent; equal priorities in activation order),
 * full or no preemption, one hardware counter on an STM compare channel, alarms that activate tasks, and an OS frame around every
 * CPU interrupt (OsIsr, category 2): ISRs nest by priority and tasks switch at the end of the outermost ISR.
 *
 * How it runs on one stack: a task is a C call. A task that becomes more urgent than the running one is called on top of it at
 * the next preemption point (the end of the outermost ISR, ActivateTask or ChainTask from a task, Schedule); the preempted task
 * carries on when that call returns. TerminateTask and ChainTask do not return (longjmp to the frame that started the task).
 *
 * Lab deviations from AUTOSAR:
 *   - StartOS returns when the simulation ends or the MCU resets: it is the run's idle loop.
 *   - The drivers' Irq_Install stands in for the vector table an OS generator writes, and the driver's handler for the body of ISR().
 *   - A failing service returns its status and emits an "oserr" event; there are no ErrorHook/StartupHook calls in I1.
 *   - Not in I1: resources and interrupt locks (I2), category 1 ISRs and stacks (I3), extended tasks, events, schedule tables. */
#ifndef OS_H
#define OS_H

#include "Std_Types.h"
#include "vmcu.h"

/* ---------------------------------------------------------------- types and status codes (OSEK/AUTOSAR names) */
typedef uint8  StatusType;
#define E_OS_ACCESS      ((StatusType)1u)
#define E_OS_CALLEVEL    ((StatusType)2u)
#define E_OS_ID          ((StatusType)3u)
#define E_OS_LIMIT       ((StatusType)4u)
#define E_OS_NOFUNC      ((StatusType)5u)
#define E_OS_RESOURCE    ((StatusType)6u)
#define E_OS_STATE       ((StatusType)7u)
#define E_OS_VALUE       ((StatusType)8u)
#define E_OS_MISSINGEND  ((StatusType)10u)   /* AUTOSAR; the value is the lab's */

typedef uint8  TaskType;
typedef TaskType *TaskRefType;
typedef uint8  TaskStateType;
typedef TaskStateType *TaskStateRefType;
#define SUSPENDED ((TaskStateType)0u)
#define READY     ((TaskStateType)1u)
#define RUNNING   ((TaskStateType)2u)
#define INVALID_TASK ((TaskType)0xFFu)

typedef uint8  ISRType;
#define INVALID_ISR ((ISRType)0xFFu)

typedef uint8  CounterType;
typedef uint8  AlarmType;
typedef uint32 TickType;
typedef TickType *TickRefType;
typedef struct {
    TickType maxallowedvalue;
    TickType ticksperbase;
    TickType mincycle;
} AlarmBaseType;
typedef AlarmBaseType *AlarmBaseRefType;

typedef uint8  AppModeType;
#define OSDEFAULTAPPMODE ((AppModeType)0u)

/* a task body: TASK(Task_10ms) { RE_...(); TerminateTask(); }. The task's ID is its configuration name (Os_Cfg.h) */
#define TASK(name)        void OsTask_##name(void)
#define DeclareTask(name) extern void OsTask_##name(void)

/* ---------------------------------------------------------------- services */
void          StartOS(AppModeType Mode);          /* initialises, starts the autostart alarms, then idles until the run ends */
void          ShutdownOS(StatusType Error);
StatusType    ActivateTask(TaskType TaskID);
StatusType    TerminateTask(void);                /* does not return when it succeeds */
StatusType    ChainTask(TaskType TaskID);         /* does not return when it succeeds */
StatusType    Schedule(void);
StatusType    GetTaskID(TaskRefType TaskID);
StatusType    GetTaskState(TaskType TaskID, TaskStateRefType State);
AppModeType   GetActiveApplicationMode(void);
ISRType       GetISRID(void);
StatusType    GetCounterValue(CounterType CounterID, TickRefType Value);
StatusType    GetElapsedValue(CounterType CounterID, TickRefType Value, TickRefType ElapsedValue);
StatusType    GetAlarmBase(AlarmType AlarmID, AlarmBaseRefType Info);
StatusType    GetAlarm(AlarmType AlarmID, TickRefType Tick);
StatusType    SetRelAlarm(AlarmType AlarmID, TickType increment, TickType cycle);
StatusType    SetAbsAlarm(AlarmType AlarmID, TickType start, TickType cycle);
StatusType    CancelAlarm(AlarmType AlarmID);

/* ---------------------------------------------------------------- configuration (generated: os/Os_Cfg.c from the Os module) */
typedef struct {
    const char *Name;
    void      (*Entry)(void);
    uint8       Priority;          /* OsTaskPriority: higher = more urgent */
    boolean     Preemptive;        /* OsTaskSchedule FULL (TRUE) or NON (FALSE) */
    uint8       MaxActivations;    /* OsTaskActivation, 1..OS_MAX_ACTIVATIONS */
} Os_TaskConfigType;

typedef struct {
    const char *Name;
    uint8       HwChannel;         /* OsCounterLabHwChannel: STM(h / 2) compare (h % 2), as GptHwChannel */
    TickType    MaxAllowedValue;   /* OsCounterMaxAllowedValue */
    TickType    TicksPerBase;      /* OsCounterTicksPerBase */
    TickType    MinCycle;          /* OsCounterMinCycle */
    uint32      TickNs;            /* OsSecondsPerTick in ns */
    uint32      TimerHz;           /* the STM frequency of the Mcu clock setting the generator saw */
    uint32      StmPerTick;        /* STM ticks per OS tick */
    uint8       IsrPriority;       /* OsCounterLabIsrPriority: the SRPN of the counter's interrupt */
} Os_CounterConfigType;

typedef struct {
    const char *Name;
    CounterType Counter;
    TaskType    Task;              /* OsAlarmActivateTaskRef */
    boolean     Autostart;
    TickType    AlarmTime;         /* OsAlarmAlarmTime (relative to StartOS) */
    TickType    CycleTime;         /* OsAlarmCycleTime, 0 = single */
} Os_AlarmConfigType;

#define OS_ISR_CATEGORY_2 2u
typedef struct {
    const char    *Name;
    Irq_SourceType Source;         /* OsIsrLabSource */
    uint8          Category;       /* OsIsrCategory (2 only in I1) */
    uint8          Priority;       /* OsIsrLabPriority: the priority the OS expects the source to have */
} Os_IsrConfigType;

typedef struct {
    const Os_TaskConfigType    *Tasks;
    uint8                       TaskCount;
    const Os_CounterConfigType *Counter;          /* one counter in I1 (ID 0) */
    const Os_AlarmConfigType   *Alarms;
    uint8                       AlarmCount;
    const Os_IsrConfigType     *Isrs;
    uint8                       IsrCount;
} Os_ConfigType;

#define OS_MAX_TASKS        32u
#define OS_MAX_ALARMS       32u
#define OS_MAX_ISRS         32u
#define OS_MAX_ACTIVATIONS  8u
#define OS_MAX_RUNNABLES    32u

/* ---------------------------------------------------------------- lab interface (not AUTOSAR) */
/* The configuration StartOS uses (main_os.c: Os_Lab_UseConfig(&Os_Config)); tests hand in their own */
void Os_Lab_UseConfig(const Os_ConfigType *Config);
/* StartOS without its idle loop: the tests then move time themselves (Vmcu_RunFor) */
void Os_Lab_Start(AppModeType Mode);
/* the OS forgets everything (a reset of the virtual MCU leaves the host's RAM as it was) */
void Os_Lab_Reset(void);

/* runnables (the lab's stand-in for an RTE's trace hooks): the application declares them; each runnable calls Begin and End */
typedef struct {
    const char *Name;
    uint32      PeriodUs;
    uint32      DeadlineUs;        /* from the activation of the task job that runs it to its end */
} Os_LabRunnableType;
void Os_Lab_DeclareRunnables(const Os_LabRunnableType *Runnables, uint8 Count);
void Os_Lab_DeclareLoadBudget(uint32 PctX100);   /* the CPU load budget of a 10 ms window, for the osMeta event (the Timeline tab) */
void Os_Lab_RunnableBegin(uint8 Id);
void Os_Lab_RunnableEnd(uint8 Id);

/* statistics since StartOS (Os_Trace.c); times in ns */
typedef struct {
    uint32 activations, lost, preemptions, jobs;
    uint64 execMaxNs, respMaxNs, execTotalNs;
} Os_LabTaskStatsType;
typedef struct {
    uint32 count;
    uint64 execMaxNs, execTotalNs;
} Os_LabIsrStatsType;
typedef struct {
    uint32 runs, misses;
    uint64 respMaxNs;
} Os_LabRunnableStatsType;
typedef struct {
    uint32 windows;                /* complete load windows */
    uint32 maxPctX100, avgPctX100; /* busy (tasks and ISRs) share of a window, in 1/100 % */
} Os_LabLoadType;
#define OS_LOAD_WINDOW_NS 10000000ull   /* 10 ms */
#define OS_STATS_EVERY_NS 100000000ull  /* an osStats event every 100 ms */

void       Os_Lab_GetTaskStats(TaskType TaskID, Os_LabTaskStatsType *Stats);
void       Os_Lab_GetIsrStats(ISRType IsrID, Os_LabIsrStatsType *Stats);   /* IsrID OS_LAB_SYSTEM_TIMER: the counter's ISR */
void       Os_Lab_GetRunnableStats(uint8 Id, Os_LabRunnableStatsType *Stats);
void       Os_Lab_GetLoad(Os_LabLoadType *Load);
uint32     Os_Lab_ErrorCount(void);
StatusType Os_Lab_LastError(void);
const char *Os_Lab_StatusName(StatusType Status);
#define OS_LAB_SYSTEM_TIMER ((ISRType)0xFEu)

#endif /* OS_H */
