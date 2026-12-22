/* Os.h - the integration lab's OS (I1–I3): an OSEK/AUTOSAR OS subset on the virtual MCU (AURIX only).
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
 *   - I2 adds resources (priority ceiling, shared with tasks and ISRs: OsTaskResourceRef, OsIsrResourceRef) and the interrupt
 *     locks (DisableAll/EnableAll, SuspendAll/ResumeAll, SuspendOS/ResumeOS). RES_SCHEDULER is a fixed ID, not a generated one.
 *     Calling EnableAll/ResumeAll/ResumeOS without its pair, or DisableAllInterrupts twice, is refused with an oserr E_OS_NOFUNC
 *     (AUTOSAR ignores it silently); the lab reports it so you see it.
 *   - I3 adds category 1 ISRs and a stack model. A category 1 ISR must not call the OS (only the four All-interrupt services):
 *     the lab refuses the call with E_OS_CALLEVEL where AUTOSAR leaves it undefined, and still records the ISR for the Timeline
 *     (a real OS does not see it). SuspendOSInterrupts and the resources mask only category 2 ISRs and the counter's ISR.
 *     Stacks: the host runs everything on its own stack, so the lab counts bytes instead. Each task has a stack of
 *     OsTaskLabStackSize bytes; every ISR runs on one interrupt stack of OsLabIsrStackSize bytes (OsOS), so nested ISRs add up.
 *     A task starts with OS_LAB_TASK_FRAME_BYTES used, an ISR adds OS_LAB_ISR_FRAME_BYTES, and the application declares the
 *     rest (Os_Lab_StackPush/Pop). Running past the end is a stack fault, found at the push (as a guard region or the MPU
 *     would): ProtectionHook(E_OS_STACKFAULT) decides. PRO_TERMINATETASKISR ends a task; an ISR cannot be ended halfway in
 *     the lab, so there, and for any other answer, the OS shuts down. The lab always calls ProtectionHook (AUTOSAR calls it
 *     only when OsProtectionHook is configured, else ShutdownOS).
 *   - I4 adds OsTaskAutostart (one application mode: OSDEFAULTAPPMODE): StartOS activates those tasks and runs them before it
 *     idles (EcuM_StartupTwo runs in one, ecum/EcuM.h).
 *   - Not yet: extended tasks, events, schedule tables, timing protection. */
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
#define E_OS_DISABLEDINT ((StatusType)11u)   /* AUTOSAR: an OS service called with interrupts disabled or suspended; lab value */
#define E_OS_STACKFAULT  ((StatusType)12u)   /* AUTOSAR: a stack fault (I3); lab value */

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

typedef uint8  ResourceType;
#define RES_SCHEDULER ((ResourceType)0xFEu)   /* every task's priority: a task holding it is not preempted by other tasks */

typedef uint8  ProtectionReturnType;   /* the ProtectionHook's answer (I3) */
#define PRO_IGNORE                ((ProtectionReturnType)0u)
#define PRO_TERMINATETASKISR      ((ProtectionReturnType)1u)
#define PRO_TERMINATEAPPL         ((ProtectionReturnType)2u)
#define PRO_TERMINATEAPPL_RESTART ((ProtectionReturnType)3u)
#define PRO_SHUTDOWN              ((ProtectionReturnType)4u)
/* provided by the application: called on a stack fault; the lab acts on PRO_TERMINATETASKISR (a task) and shuts down otherwise */
ProtectionReturnType ProtectionHook(StatusType FatalError);

typedef uint8  AppModeType;
#define OSDEFAULTAPPMODE ((AppModeType)0u)

/* a task body: TASK(Task_10ms) { RE_...(); TerminateTask(); }. The task's ID is its configuration name (Os_Cfg.h) */
#define TASK(name)        void OsTask_##name(void)
#define DeclareTask(name) extern void OsTask_##name(void)

/* ---------------------------------------------------------------- services */
void          StartOS(AppModeType Mode);          /* initialises, starts the autostart alarms, then idles until the run ends */
void          ShutdownOS(StatusType Error);
/* I6: after ShutdownOS the CPU runs nothing more. Called from a task after the shutdown (EcuM_GoDownHaltPoll), it ends that task's
 * job at once, as if the code after the call never ran; elsewhere, or while the OS runs, it does nothing. */
void          Os_Lab_Halt(void);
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
StatusType    GetResource(ResourceType ResID);    /* tasks and ISRs: the caller runs at the resource's ceiling until ReleaseResource */
StatusType    ReleaseResource(ResourceType ResID);/* in the reverse order of GetResource */
void          DisableAllInterrupts(void);         /* not nestable; no OS service until EnableAllInterrupts */
void          EnableAllInterrupts(void);
void          SuspendAllInterrupts(void);         /* nestable */
void          ResumeAllInterrupts(void);
void          SuspendOSInterrupts(void);          /* nestable; masks the category 2 ISRs and the counter's ISR, not category 1 */
void          ResumeOSInterrupts(void);

/* ---------------------------------------------------------------- configuration (generated: os/Os_Cfg.c from the Os module) */
typedef struct {
    const char *Name;
    void      (*Entry)(void);
    uint8       Priority;          /* OsTaskPriority: higher = more urgent */
    boolean     Preemptive;        /* OsTaskSchedule FULL (TRUE) or NON (FALSE) */
    uint8       MaxActivations;    /* OsTaskActivation, 1..OS_MAX_ACTIVATIONS */
    uint32      Resources;         /* OsTaskResourceRef: bit r for resource r */
    uint16      StackSize;         /* OsTaskLabStackSize in bytes (I3); 0: OS_LAB_DEFAULT_STACK_BYTES */
    boolean     Autostart;         /* OsTaskAutostart (I4): activated by StartOS, before the first alarm */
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

#define OS_ISR_CATEGORY_1 1u
#define OS_ISR_CATEGORY_2 2u
typedef struct {
    const char    *Name;
    Irq_SourceType Source;         /* OsIsrLabSource */
    uint8          Category;       /* OsIsrCategory: 1 (no OS service, not masked by the OS) or 2 */
    uint8          Priority;       /* OsIsrLabPriority: the priority the OS expects the source to have */
    uint32         Resources;      /* OsIsrResourceRef: bit r for resource r */
} Os_IsrConfigType;

typedef struct {
    const char *Name;
    uint8       Ceiling;           /* generated: the highest OsTaskPriority of the tasks that reference it (0: none) */
    uint16      IsrMask;           /* generated: 1 + the highest priority of the ISRs that reference it (0: none): the interrupt
                                      mask while it is held (Vmcu_SetIrqMask) */
} Os_ResourceConfigType;

typedef struct {
    const Os_TaskConfigType    *Tasks;
    uint8                       TaskCount;
    const Os_CounterConfigType *Counter;          /* one counter in I1 (ID 0) */
    const Os_AlarmConfigType   *Alarms;
    uint8                       AlarmCount;
    const Os_IsrConfigType     *Isrs;
    uint8                       IsrCount;
    const Os_ResourceConfigType *Resources;
    uint8                       ResourceCount;
    uint16                      IsrStackSize;     /* OsOS/OsLabIsrStackSize in bytes (I3); 0: OS_LAB_DEFAULT_STACK_BYTES */
} Os_ConfigType;

#define OS_MAX_TASKS        32u
#define OS_MAX_ALARMS       32u
#define OS_MAX_ISRS         32u
#define OS_MAX_ACTIVATIONS  8u
#define OS_MAX_RUNNABLES    32u
#define OS_MAX_RESOURCES    30u
#define OS_MAX_DATA         16u
#define OS_LAB_TASK_FRAME_BYTES     96u    /* I3: what a task uses before its body does anything */
#define OS_LAB_ISR_FRAME_BYTES      64u    /* I3: what each ISR adds to the interrupt stack */
#define OS_LAB_DEFAULT_STACK_BYTES 1024u   /* I3: a stack whose size is not configured */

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
void Os_Lab_DeclareLockBudgets(uint32 IntLockUs, uint32 ResourceUs);   /* I2: the longest interrupt lock and resource hold, ditto */
void Os_Lab_RunnableBegin(uint8 Id);
void Os_Lab_RunnableEnd(uint8 Id);

/* shared data (I2, the lab's race detector): the application declares its shared data by name and frames every access to it.
 * At each access the OS asks: could another context that accesses the same data (one of them writing) preempt this one now?
 * If so the access is unprotected: a "race" event and a count, whether or not the preemption happens this time. An access that
 * really was interleaved with another context's unfinished access is counted as torn. */
void Os_Lab_DeclareData(const char *const *Names, uint8 Count);
void Os_Lab_DataBegin(uint8 Id, boolean Write);
void Os_Lab_DataEnd(uint8 Id);

/* stacks (I3): a function of the application that needs Bytes of stack frames itself with Push and Pop (on the running task's
 * stack, or on the interrupt stack in an ISR). DeclareStackBudget gives the requirements to the osMeta event (the Timeline tab) */
void Os_Lab_StackPush(uint16 Bytes);
void Os_Lab_StackPop(uint16 Bytes);
void Os_Lab_DeclareStackBudget(uint32 TotalBytes, uint32 MarginPct);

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
/* locks (I2): resource r is lock r, RES_SCHEDULER lock ResourceCount, the interrupt locks the two after it */
typedef struct {
    uint32 count;
    uint64 holdMaxNs;
} Os_LabLockStatsType;
#define OS_LAB_LOCK_ALL_INTERRUPTS(cfg) ((uint8)((cfg)->ResourceCount + 1u))   /* DisableAll and SuspendAll */
#define OS_LAB_LOCK_OS_INTERRUPTS(cfg)  ((uint8)((cfg)->ResourceCount + 2u))
void       Os_Lab_GetLockStats(uint8 LockId, Os_LabLockStatsType *Stats);
typedef struct {
    uint32 accesses, races, torn;
} Os_LabDataStatsType;
void       Os_Lab_GetDataStats(uint8 Id, Os_LabDataStatsType *Stats);
typedef struct {
    uint16 size, peak;             /* bytes; peak above size: it overflowed */
} Os_LabStackStatsType;
void       Os_Lab_GetTaskStackStats(TaskType TaskID, Os_LabStackStatsType *Stats);
void       Os_Lab_GetIsrStackStats(Os_LabStackStatsType *Stats);
uint32     Os_Lab_ErrorCount(void);
StatusType Os_Lab_LastError(void);
const char *Os_Lab_StatusName(StatusType Status);
#define OS_LAB_SYSTEM_TIMER ((ISRType)0xFEu)

#endif /* OS_H */
