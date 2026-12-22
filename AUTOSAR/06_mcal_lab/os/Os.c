/* Os.c - the integration lab's OS kernel (I1–I3). See Os.h for what it is and how it runs on one stack, and
 * docs/2026-12-22-integration-lab-design.md §6 for the design. AURIX only: the counter is an STM compare channel. */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "Os_Int.h"

/* ---------------------------------------------------------------- state */
static const Os_ConfigType *s_cfg;      /* Os_Lab_UseConfig */
static int         s_started;           /* between StartOS and its return (or ShutdownOS) */
static AppModeType s_mode;

static TaskStateType s_state[OS_MAX_TASKS];
static uint8   s_act[OS_MAX_TASKS];                         /* activations pending, the running job included */
static uint64  s_actNs[OS_MAX_TASKS][OS_MAX_ACTIVATIONS];   /* their activation times, oldest first */
static uint32  s_readySeq[OS_MAX_TASKS];                    /* order in which tasks became ready (FIFO at equal priority) */
static uint32  s_seq;

/* the tasks that have started and not ended, bottom first: the running one is on top, the others are preempted */
static TaskType  s_run[OS_MAX_TASKS];
static jmp_buf  *s_runJmp[OS_MAX_TASKS];
static TaskType  s_chain[OS_MAX_TASKS];                     /* ChainTask's successor, INVALID_TASK if none */
static int       s_runDepth;

/* the OS frame of the running ISRs, innermost last: -1 a dropped request, 0 the counter's ISR, 1 + i OsIsr i */
static int     s_isrStack[OS_MAX_ISRS + 2];
static int     s_isrDepth;
static uint8   s_prioWarned[IRQ_COUNT];

/* the counter and the alarms */
static TickType s_counter;
static uint8    s_alarmOn[OS_MAX_ALARMS];
static TickType s_alarmAt[OS_MAX_ALARMS];
static TickType s_alarmCycle[OS_MAX_ALARMS];

static uint32     s_errors;
static StatusType s_lastError;

/* I2: the resources held, in the order they were taken; owner: the task's run depth, or OWNER_ISR + the ISR frame's depth */
#define OWNER_ISR 100
static struct { uint8 lock; int owner; } s_held[OS_MAX_RESOURCES + 1];
static int     s_heldCount;
/* I2: the interrupt locks; a task or ISR frame must end with them as it found them */
static uint8   s_disAll, s_susAll, s_susOs;
static uint32  s_runLocks[OS_MAX_TASKS];                    /* lock state when the task at that run depth started */
static uint32  s_isrLocks[OS_MAX_ISRS + 2];
static uint8   s_isrPrio[OS_MAX_ISRS + 2];                  /* the priority each running ISR frame was dispatched with */

/* I3: the stack model (bytes) */
static uint32  s_taskSp[OS_MAX_TASKS], s_taskPeak[OS_MAX_TASKS];
static uint32  s_isrSp, s_isrPeak;
static uint32  s_isrSpAt[OS_MAX_ISRS + 2];                  /* the interrupt stack's use when each ISR frame started */
static uint32  s_isrOwnPeak[OS_MAX_ISRS + 1];               /* what each ISR itself used at most (0: the counter's) */

/* ---------------------------------------------------------------- helpers */
static const char *const s_statusNames[] = { "E_OK", "E_OS_ACCESS", "E_OS_CALLEVEL", "E_OS_ID", "E_OS_LIMIT", "E_OS_NOFUNC",
                                             "E_OS_RESOURCE", "E_OS_STATE", "E_OS_VALUE", "E_OS_9", "E_OS_MISSINGEND",
                                             "E_OS_DISABLEDINT", "E_OS_STACKFAULT" };

const char *Os_Lab_StatusName(StatusType Status)
{
    return Status < sizeof s_statusNames / sizeof s_statusNames[0] ? s_statusNames[Status] : "E_OS_?";
}

/* the lab name of an AURIX interrupt source (OsIsrLabSource) */
void Os_Int_SourceName(Irq_SourceType src, char *buf)
{
    static const char *const kinds[4] = { "TX", "RX", "PT", "ERR" };
    int s = (int)src;
    if (s <= (int)IRQ_STM1_SR1) sprintf(buf, "STM%d_SR%d", s / 2, s % 2);
    else if (s < (int)IRQ_DMA_CH0) sprintf(buf, "QSPI%d_%s", (s - (int)IRQ_QSPI0_TX) / 4, kinds[(s - (int)IRQ_QSPI0_TX) % 4]);
    else sprintf(buf, "DMA_CH%d", s - (int)IRQ_DMA_CH0);
}

static int task_level(void) { return Vmcu_IsrDepth() == 0 && s_runDepth > 0; }

static StatusType os_error(const char *service, StatusType status, const char *what)
{
    s_errors++;
    s_lastError = status;
    Vmcu_Emitf("{\"type\":\"oserr\",\"t\":%llu,\"service\":\"%s\",\"error\":\"%s\",\"text\":\"%s\"}",
               (unsigned long long)Vmcu_Now(), service, Os_Lab_StatusName(status), what);
    return status;
}

static const Os_TaskConfigType *task_cfg(TaskType t) { return &s_cfg->Tasks[t]; }

/* ---------------------------------------------------------------- I2: locks */
static uint8 lock_count(void) { return (uint8)(s_cfg->ResourceCount + 3u); }
static uint8 lock_sched(void) { return s_cfg->ResourceCount; }
static uint8 lock_all(void)   { return (uint8)(s_cfg->ResourceCount + 1u); }
static uint8 lock_os(void)    { return (uint8)(s_cfg->ResourceCount + 2u); }

static uint8 max_task_prio(void)
{
    uint8 t, m = 0u;
    for (t = 0u; t < s_cfg->TaskCount; t++) if (s_cfg->Tasks[t].Priority > m) m = s_cfg->Tasks[t].Priority;
    return m;
}
static uint8 res_ceiling(uint8 lock) { return lock < s_cfg->ResourceCount ? s_cfg->Resources[lock].Ceiling : max_task_prio(); }
static uint16 res_isr_mask(uint8 lock) { return lock < s_cfg->ResourceCount ? s_cfg->Resources[lock].IsrMask : 0u; }

/* the mask of the category 2 ISRs: 1 + the highest priority of the counter's ISR and the category 2 OsIsrs */
static uint16 os_isr_mask(void)
{
    uint8 i;
    uint16 m = (uint16)(s_cfg->Counter->IsrPriority + 1u);
    for (i = 0u; i < s_cfg->IsrCount; i++) {
        uint16 p;
        if (s_cfg->Isrs[i].Category == OS_ISR_CATEGORY_1) continue;
        p = (uint16)(Vmcu_IrqSourcePriority(s_cfg->Isrs[i].Source) + 1u);
        if (p > m) m = p;
    }
    return m;
}

static int int_locked(void) { return s_disAll || s_susAll || s_susOs; }
static uint32 lock_state(void) { return (uint32)s_disAll | ((uint32)s_susAll << 8) | ((uint32)s_susOs << 16); }

/* the CPU's interrupt mask from the interrupt locks and the ISR resources held */
static void apply_mask(void)
{
    int i;
    uint16 m = (s_disAll || s_susAll) ? (uint16)VMCU_IRQ_MASK_ALL : s_susOs ? os_isr_mask() : 0u;
    for (i = 0; i < s_heldCount; i++) { uint16 r = res_isr_mask(s_held[i].lock); if (r > m) m = r; }
    Vmcu_SetIrqMask(m);
}

static int frame_owner(void) { return Vmcu_IsrDepth() > 0 ? OWNER_ISR + s_isrDepth : s_runDepth - 1; }

/* the priority the running task runs at: its own, or the ceiling of a resource it holds */
static uint8 run_prio(void)
{
    int i, owner = s_runDepth - 1;
    uint8 p;
    if (s_runDepth == 0) return 0u;
    p = task_cfg(s_run[owner])->Priority;
    for (i = 0; i < s_heldCount; i++) if (s_held[i].owner == owner && res_ceiling(s_held[i].lock) > p) p = res_ceiling(s_held[i].lock);
    return p;
}

static int holds_resource(int owner)
{
    int i;
    for (i = 0; i < s_heldCount; i++) if (s_held[i].owner == owner) return 1;
    return 0;
}

/* the interrupt locks back to state, each change a lock event */
static void restore_locks(uint32 state)
{
    uint8 wasAll = (uint8)(s_disAll || s_susAll), wasOs = (uint8)(s_susOs != 0u);
    s_disAll = (uint8)(state & 0xFFu);
    s_susAll = (uint8)((state >> 8) & 0xFFu);
    s_susOs  = (uint8)((state >> 16) & 0xFFu);
    if (wasAll && !(s_disAll || s_susAll)) Os_Trace_Lock(lock_all(), 0);
    if (wasOs && !s_susOs) Os_Trace_Lock(lock_os(), 0);
    apply_mask();
}

/* a frame (task or ISR) ends: what it still holds is given back, with an error (AUTOSAR: SWS_Os_00070, 00239, 00368) */
static void frame_end_checks(int owner, uint32 locksAtStart, const char *name)
{
    char what[128];
    int released = 0;
    while (s_heldCount > 0 && s_held[s_heldCount - 1].owner == owner) {
        s_heldCount--;
        Os_Trace_Lock(s_held[s_heldCount].lock, 0);
        released++;
    }
    if (released) {
        snprintf(what, sizeof what, "%s ended holding %d resource(s): the OS releases them", name, released);
        (void)os_error(owner >= OWNER_ISR ? "ISR end" : "TerminateTask", E_OS_RESOURCE, what);
    }
    if (lock_state() != locksAtStart) {
        snprintf(what, sizeof what, "%s ended with interrupts disabled or suspended: the OS enables them", name);
        restore_locks(locksAtStart);
        (void)os_error(owner >= OWNER_ISR ? "ISR end" : "TerminateTask", E_OS_DISABLEDINT, what);
    }
    apply_mask();
}

/* ---------------------------------------------------------------- I3: category 1 ISRs */
static int cat1_running(void)
{
    int m = s_isrDepth > 0 ? s_isrStack[s_isrDepth - 1] : -1;
    return m > 0 && s_cfg->Isrs[m - 1].Category == OS_ISR_CATEGORY_1;
}

/* a category 1 ISR called an OS service: refused (AUTOSAR: undefined; only the four All-interrupt services are allowed) */
static int cat1_call(const char *service)
{
    char what[128];
    if (!cat1_running()) return 0;
    snprintf(what, sizeof what, "%s is a category 1 ISR: it must not call the OS (make it category 2, or move the call)",
             s_cfg->Isrs[s_isrStack[s_isrDepth - 1] - 1].Name);
    (void)os_error(service, E_OS_CALLEVEL, what);
    return 1;
}

/* ---------------------------------------------------------------- I3: stacks */
static uint32 task_stack_size(TaskType t) { return task_cfg(t)->StackSize ? task_cfg(t)->StackSize : OS_LAB_DEFAULT_STACK_BYTES; }
static uint32 isr_stack_size(void) { return s_cfg->IsrStackSize ? s_cfg->IsrStackSize : OS_LAB_DEFAULT_STACK_BYTES; }

/* the running frame needs bytes more: on the interrupt stack in an ISR, else on the running task's stack. Past the end: the
 * ProtectionHook decides (PRO_TERMINATETASKISR ends a task; anything else, or in an ISR, shuts the OS down) */
static void stack_grow(uint32 bytes)
{
    char what[160];
    uint32 *sp, *peak, size;
    const char *who;
    int inIsr = s_isrDepth > 0;
    if (!s_started) return;
    if (inIsr) {
        int m = s_isrStack[s_isrDepth - 1];
        sp = &s_isrSp; peak = &s_isrPeak; size = isr_stack_size();
        who = m > 0 ? s_cfg->Isrs[m - 1].Name : "Os_SystemTimer";
    } else if (s_runDepth > 0) {
        TaskType t = s_run[s_runDepth - 1];
        sp = &s_taskSp[t]; peak = &s_taskPeak[t]; size = task_stack_size(t);
        who = task_cfg(t)->Name;
    } else {
        return;   /* idle: the start-up stack, not modelled */
    }
    *sp += bytes;
    if (*sp > *peak) *peak = *sp;
    if (inIsr && s_isrStack[s_isrDepth - 1] >= 0) {
        uint32 own = *sp - s_isrSpAt[s_isrDepth - 1];
        if (own > s_isrOwnPeak[s_isrStack[s_isrDepth - 1]]) s_isrOwnPeak[s_isrStack[s_isrDepth - 1]] = own;
    }
    if (*sp <= size) return;
    *sp -= bytes;   /* the guard stopped the write */
    {
        int end = ProtectionHook(E_OS_STACKFAULT) == PRO_TERMINATETASKISR && !inIsr;
        snprintf(what, sizeof what, "%s needs %lu bytes of %s stack of %lu bytes: ProtectionHook, then %s", who,
                 (unsigned long)(*sp + bytes), inIsr ? "the interrupt" : "its", (unsigned long)size,
                 end ? "the OS ends the task's job (PRO_TERMINATETASKISR)" : "ShutdownOS");
        (void)os_error("stack", E_OS_STACKFAULT, what);
        if (end) longjmp(*s_runJmp[s_runDepth - 1], 2);
    }
    ShutdownOS(E_OS_STACKFAULT);
}

void Os_Lab_StackPush(uint16 Bytes) { stack_grow(Bytes); }

void Os_Lab_StackPop(uint16 Bytes)
{
    uint32 *sp;
    if (!s_started) return;
    if (s_isrDepth > 0) sp = &s_isrSp;
    else if (s_runDepth > 0) sp = &s_taskSp[s_run[s_runDepth - 1]];
    else return;
    *sp = *sp > Bytes ? *sp - Bytes : 0u;
}

void Os_Lab_GetTaskStackStats(TaskType TaskID, Os_LabStackStatsType *Stats)
{
    if (s_cfg == NULL_PTR || TaskID >= s_cfg->TaskCount || Stats == NULL_PTR) return;
    Stats->size = (uint16)task_stack_size(TaskID);
    Stats->peak = (uint16)(s_taskPeak[TaskID] > 0xFFFFu ? 0xFFFFu : s_taskPeak[TaskID]);
}

uint32 Os_Int_IsrStackPeak(int metaId) { return metaId >= 0 && metaId <= (int)OS_MAX_ISRS ? s_isrOwnPeak[metaId] : 0u; }

void Os_Lab_GetIsrStackStats(Os_LabStackStatsType *Stats)
{
    if (s_cfg == NULL_PTR || Stats == NULL_PTR) return;
    Stats->size = (uint16)isr_stack_size();
    Stats->peak = (uint16)(s_isrPeak > 0xFFFFu ? 0xFFFFu : s_isrPeak);
}

/* the ready task (not started yet) that would run next: the highest priority, then the one ready longest; -1 if none */
static int highest_ready(void)
{
    int t, best = -1;
    for (t = 0; t < (int)s_cfg->TaskCount; t++) {
        if (s_state[t] != READY) continue;
        if (best < 0 || task_cfg((TaskType)t)->Priority > task_cfg((TaskType)best)->Priority ||
            (task_cfg((TaskType)t)->Priority == task_cfg((TaskType)best)->Priority && s_readySeq[t] < s_readySeq[best])) best = t;
    }
    return best;
}

static void make_ready(TaskType t)
{
    s_state[t] = READY;
    s_readySeq[t] = ++s_seq;
}

/* one activation more (no scheduling here); E_OS_LIMIT when the task has all its activations already */
static StatusType activate(TaskType t, const char *service)
{
    char what[96];
    if (s_act[t] >= task_cfg(t)->MaxActivations) {
        Os_Trace_TaskLost(t);
        snprintf(what, sizeof what, "%s already has %u activation(s): this one is lost", task_cfg(t)->Name, (unsigned)s_act[t]);
        return os_error(service, E_OS_LIMIT, what);
    }
    s_actNs[t][s_act[t]] = Vmcu_Now();
    s_act[t]++;
    if (s_state[t] == SUSPENDED) make_ready(t);
    Os_Trace_TaskActivated(t);
    return E_OK;
}

static void run_task(TaskType t);

/* runs every ready task that is more urgent than the running one, each to its end (or until a more urgent one preempts it).
 * Only at task or idle level: at the end of an ISR the gate calls it once the outermost ISR has returned. schedule: called by
 * Schedule(), so a non-preemptive running task gives way too. */
static void os_dispatch(int schedule)
{
    int t;
    if (!s_started || Vmcu_IsrDepth() > 0) return;
    while (s_started && (t = highest_ready()) >= 0) {   /* s_started: a task that shut the OS down ends the dispatch */
        if (s_runDepth > 0) {
            const Os_TaskConfigType *cur = task_cfg(s_run[s_runDepth - 1]);
            if (!cur->Preemptive && !schedule) return;
            if (task_cfg((TaskType)t)->Priority <= run_prio()) return;   /* run_prio: a resource held raises it to the ceiling */
        }
        run_task((TaskType)t);
    }
}

static void run_task(TaskType t)
{
    jmp_buf jb;
    int depth = s_runDepth;
    s_state[t] = RUNNING;
    s_run[depth] = t;
    s_runJmp[depth] = &jb;
    s_chain[depth] = INVALID_TASK;
    s_runLocks[depth] = lock_state();
    s_runDepth = depth + 1;
    Os_Trace_TaskStart(t);
    s_taskSp[t] = 0u;
    if (setjmp(jb) == 0) {
        stack_grow(OS_LAB_TASK_FRAME_BYTES);
        task_cfg(t)->Entry();
        os_error("TerminateTask", E_OS_MISSINGEND, task_cfg(t)->Name);   /* returned without TerminateTask: the OS ends the job */
    }
    {
        TaskType next = s_chain[depth];
        uint64 actNs = s_actNs[t][0];
        uint8 i;
        if (s_started) frame_end_checks(depth, s_runLocks[depth], task_cfg(t)->Name);   /* not after a shutdown (Os_Lab_Halt) */
        s_taskSp[t] = 0u;
        Os_Race_FrameEnd((int)t);
        s_runDepth = depth;
        for (i = 1u; i < s_act[t]; i++) s_actNs[t][i - 1u] = s_actNs[t][i];
        s_act[t]--;
        if (s_act[t] > 0u) make_ready(t); else s_state[t] = SUSPENDED;
        Os_Trace_TaskEnd(t, actNs);
        if (next != INVALID_TASK && s_started) (void)activate(next, "ChainTask");
    }
}

/* ---------------------------------------------------------------- the counter (an STM compare channel) */
#define STM_OF(hw) (&Vmcu_AurixStm[(hw) / 2u])
#define CMP_OF(hw) ((hw) % 2u)

static void alarms_tick(void)
{
    uint8 a;
    for (a = 0u; a < s_cfg->AlarmCount; a++) {
        if (!s_alarmOn[a] || s_alarmAt[a] != s_counter) continue;
        if (s_alarmCycle[a] != 0u) s_alarmAt[a] = (TickType)(((uint64)s_alarmAt[a] + s_alarmCycle[a]) % ((uint64)s_cfg->Counter->MaxAllowedValue + 1u));
        else s_alarmOn[a] = 0u;
        (void)activate(s_cfg->Alarms[a].Task, "ActivateTask");
    }
}

static void counter_isr(void)
{
    const Os_CounterConfigType *c = s_cfg->Counter;
    Vmcu_StmRegs *stm = STM_OF(c->HwChannel);
    uint32 k = CMP_OF(c->HwChannel);
    uint32 next, ticks = 1u;
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(k));
    next = VMCU_READ32(stm->CMP[k]) + c->StmPerTick;   /* the next tick one period after this one, not after now */
    while ((sint32)(next - VMCU_READ32(stm->TIM0)) <= 0) {   /* this ISR came more than a period late: catch up the ticks it missed */
        next += c->StmPerTick;
        ticks++;
    }
    VMCU_WRITE32(stm->CMP[k], next);
    while (ticks-- > 0u) {
        s_counter = (TickType)(((uint64)s_counter + 1u) % ((uint64)c->MaxAllowedValue + 1u));
        alarms_tick();
    }
}

static void counter_start(void)
{
    const Os_CounterConfigType *c = s_cfg->Counter;
    Vmcu_StmRegs *stm = STM_OF(c->HwChannel);
    uint32 k = CMP_OF(c->HwChannel);
    uint32 hz = Vmcu_TimerClockHz();
    if (hz != c->TimerHz) {
        Vmcu_Warn("Os: the counter %s was configured for an STM clock of %lu Hz, but the STM runs at %lu Hz: the OS tick is %s than "
                  "OsSecondsPerTick says (was Mcu_InitClock done before StartOS?)", c->Name, (unsigned long)c->TimerHz,
                  (unsigned long)hz, hz > c->TimerHz ? "shorter" : "longer");
    }
    VMCU_MODIFY32(stm->CMCON, (STM_CMCON_FIELD_MASK << STM_CMCON_MSIZE_SHIFT(k)) | (STM_CMCON_FIELD_MASK << STM_CMCON_MSTART_SHIFT(k)),
                  31u << STM_CMCON_MSIZE_SHIFT(k));
    VMCU_WRITE32(SRC->STMSR[c->HwChannel / 2u][k], SRC_CLRR);
    VMCU_WRITE32(SRC->STMSR[c->HwChannel / 2u][k], SRC_SRE | ((uint32)c->IsrPriority & SRC_SRPN_MASK));
    Irq_Install((Irq_SourceType)(IRQ_STM0_SR0 + c->HwChannel), counter_isr);
    VMCU_WRITE32(stm->CMP[k], VMCU_READ32(stm->TIM0) + c->StmPerTick);
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(k));
    VMCU_MODIFY32(stm->ICR, 0u, STM_ICR_CMPEN(k));
}

static void counter_stop(void)
{
    const Os_CounterConfigType *c = s_cfg->Counter;
    VMCU_MODIFY32(STM_OF(c->HwChannel)->ICR, STM_ICR_CMPEN(CMP_OF(c->HwChannel)), 0u);
}

/* ---------------------------------------------------------------- the ISR frame (the virtual MCU's gate) */
static int isr_meta_id(Irq_SourceType src)
{
    uint8 i;
    if (s_cfg->Counter != NULL_PTR && src == (Irq_SourceType)(IRQ_STM0_SR0 + s_cfg->Counter->HwChannel)) return 0;
    for (i = 0u; i < s_cfg->IsrCount; i++) if (s_cfg->Isrs[i].Source == src) return 1 + (int)i;
    return -1;
}

static int gate_enter(Irq_SourceType src, uint8 prio)
{
    int id = isr_meta_id(src);
    char name[16], what[160];
    if (s_isrDepth >= (int)(sizeof s_isrStack / sizeof s_isrStack[0])) return 0;
    s_isrLocks[s_isrDepth] = lock_state();
    s_isrPrio[s_isrDepth] = prio;
    s_isrSpAt[s_isrDepth] = s_isrSp;
    s_isrStack[s_isrDepth++] = id;
    if (id < 0) {
        Os_Int_SourceName(src, name);
        snprintf(what, sizeof what, "interrupt %s (priority %u) has no OsIsr: the OS drops it and its handler does not run", name, (unsigned)prio);
        (void)os_error("interrupt", E_OS_ID, what);
        return 0;
    }
    if (id > 0 && s_cfg->Isrs[id - 1].Priority != prio && !s_prioWarned[src]) {
        s_prioWarned[src] = 1u;
        Os_Int_SourceName(src, name);
        Vmcu_Warn("Os: OsIsr %s expects priority %u, but interrupt %s runs at priority %u (its SRC SRPN, set by the driver): "
                  "the OS and the driver configurations disagree", s_cfg->Isrs[id - 1].Name, (unsigned)s_cfg->Isrs[id - 1].Priority,
                  name, (unsigned)prio);
    }
    Os_Trace_IsrEnter(id);
    stack_grow(OS_LAB_ISR_FRAME_BYTES);
    return 1;
}

static void gate_leave(Irq_SourceType src)
{
    (void)src;
    if (s_isrDepth == 0) return;
    if (s_isrStack[s_isrDepth - 1] > 0) frame_end_checks(OWNER_ISR + s_isrDepth, s_isrLocks[s_isrDepth - 1], s_cfg->Isrs[s_isrStack[s_isrDepth - 1] - 1].Name);
    s_isrSp = s_isrSpAt[s_isrDepth - 1];
    if (s_isrStack[s_isrDepth - 1] >= 0) Os_Race_FrameEnd(OS_CTX_ISR + s_isrStack[s_isrDepth - 1]);
    if (s_isrStack[--s_isrDepth] >= 0) Os_Trace_IsrLeave();
    if (Vmcu_IsrDepth() == 0) os_dispatch(0);   /* the outermost ISR has returned: switch to the most urgent task */
}

/* ---------------------------------------------------------------- lab interface */
const Os_ConfigType *Os_Int_Config(void) { return s_cfg; }

int Os_Int_Context(void)
{
    if (s_isrDepth > 0 && s_isrStack[s_isrDepth - 1] >= 0) return OS_CTX_ISR + s_isrStack[s_isrDepth - 1];
    return s_runDepth > 0 ? (int)s_run[s_runDepth - 1] : -1;
}

const char *Os_Int_ContextName(int ctx)
{
    if (ctx < 0) return "idle";
    if (ctx >= OS_CTX_ISR) return ctx == OS_CTX_ISR ? "Os_SystemTimer" : s_cfg->Isrs[ctx - OS_CTX_ISR - 1].Name;
    return s_cfg->Tasks[ctx].Name;
}

static uint8 ctx_isr_prio(int ctx)
{
    int m = ctx - OS_CTX_ISR;
    return m == 0 ? s_cfg->Counter->IsrPriority : Vmcu_IrqSourcePriority(s_cfg->Isrs[m - 1].Source);
}

int Os_Int_CouldPreempt(int ctx)
{
    uint16 mask = Vmcu_IrqMask();
    if (ctx >= OS_CTX_ISR) {                      /* an ISR: not masked, and above the running ISR if there is one */
        uint8 p = ctx_isr_prio(ctx);
        if (p < mask) return 0;
        return s_isrDepth == 0 || p > s_isrPrio[s_isrDepth - 1];
    }
    /* a task preempts only a preemptable task at a lower priority, and only when the counter's ISR can still activate it */
    if (s_isrDepth > 0 || s_runDepth == 0) return 0;
    if (s_cfg->Counter->IsrPriority < mask) return 0;
    if (!task_cfg(s_run[s_runDepth - 1])->Preemptive) return 0;
    return task_cfg((TaskType)ctx)->Priority > run_prio();
}

uint8 Os_Int_LockCount(void) { return lock_count(); }

const char *Os_Int_LockName(uint8 lock)
{
    if (lock < s_cfg->ResourceCount) return s_cfg->Resources[lock].Name;
    if (lock == lock_sched()) return "RES_SCHEDULER";
    return lock == lock_all() ? "AllInterrupts" : "OSInterrupts";
}

uint64 Os_Int_JobActivation(void)
{
    return s_runDepth > 0 ? s_actNs[s_run[s_runDepth - 1]][0] : Vmcu_Now();
}

void Os_Lab_UseConfig(const Os_ConfigType *Config) { s_cfg = Config; }

static void kernel_reset(void)
{
    s_started = 0;
    s_mode = OSDEFAULTAPPMODE;
    memset(s_state, 0, sizeof s_state);
    memset(s_act, 0, sizeof s_act);
    memset(s_readySeq, 0, sizeof s_readySeq);
    s_seq = 0u;
    s_runDepth = 0;
    s_isrDepth = 0;
    memset(s_prioWarned, 0, sizeof s_prioWarned);
    s_counter = 0u;
    memset(s_alarmOn, 0, sizeof s_alarmOn);
    s_errors = 0u;
    s_lastError = E_OK;
    s_heldCount = 0;
    s_disAll = s_susAll = s_susOs = 0u;
    Vmcu_SetIrqMask(0u);
    memset(s_taskSp, 0, sizeof s_taskSp);
    memset(s_taskPeak, 0, sizeof s_taskPeak);
    s_isrSp = s_isrPeak = 0u;
    memset(s_isrOwnPeak, 0, sizeof s_isrOwnPeak);
}

void Os_Lab_Reset(void)
{
    kernel_reset();
    Os_Trace_Reset();
    Os_Race_Reset();
}

static int config_ok(void)
{
    uint8 i;
    if (s_cfg == NULL_PTR) { Vmcu_Warn("Os: StartOS without a configuration (Os_Lab_UseConfig(&Os_Config) first)"); return 0; }
    if (s_cfg->TaskCount > OS_MAX_TASKS || s_cfg->AlarmCount > OS_MAX_ALARMS || s_cfg->IsrCount > OS_MAX_ISRS || s_cfg->Counter == NULL_PTR ||
        s_cfg->ResourceCount > OS_MAX_RESOURCES || (s_cfg->ResourceCount > 0u && s_cfg->Resources == NULL_PTR) ||
        s_cfg->Counter->HwChannel > 3u || s_cfg->Counter->StmPerTick == 0u || s_cfg->Counter->MaxAllowedValue == 0u) {
        Vmcu_Warn("Os: the configuration is out of the OS's limits");
        return 0;
    }
    for (i = 0u; i < s_cfg->TaskCount; i++) {
        if (s_cfg->Tasks[i].Entry == NULL_PTR || s_cfg->Tasks[i].MaxActivations < 1u || s_cfg->Tasks[i].MaxActivations > OS_MAX_ACTIVATIONS) {
            Vmcu_Warn("Os: task %u of the configuration has no entry or 0 or more than %u activations", (unsigned)i, (unsigned)OS_MAX_ACTIVATIONS);
            return 0;
        }
    }
    for (i = 0u; i < s_cfg->AlarmCount; i++) {
        if (s_cfg->Alarms[i].Task >= s_cfg->TaskCount) { Vmcu_Warn("Os: alarm %s activates no task of the configuration", s_cfg->Alarms[i].Name); return 0; }
    }
    return 1;
}

void Os_Lab_Start(AppModeType Mode)
{
    uint8 a;
    kernel_reset();   /* the declared runnables stay */
    if (!config_ok()) return;
    s_mode = Mode;
    Os_Trace_Start();
    Os_Race_Start();
    s_started = 1;
    Vmcu_SetIrqNesting(1);
    Vmcu_SetIsrGate(gate_enter, gate_leave);
    for (a = 0u; a < s_cfg->AlarmCount; a++) {
        if (s_cfg->Alarms[a].Autostart) {
            s_alarmOn[a] = 1u;
            s_alarmAt[a] = (TickType)(s_cfg->Alarms[a].AlarmTime % ((uint64)s_cfg->Counter->MaxAllowedValue + 1u));
            s_alarmCycle[a] = s_cfg->Alarms[a].CycleTime;
        }
    }
    counter_start();
    for (a = 0u; a < s_cfg->TaskCount; a++) if (s_cfg->Tasks[a].Autostart) (void)activate(a, "StartOS");   /* I4 */
    os_dispatch(0);
}

uint32     Os_Lab_ErrorCount(void) { return s_errors; }
StatusType Os_Lab_LastError(void) { return s_lastError; }

/* ---------------------------------------------------------------- services */
void StartOS(AppModeType Mode)
{
    Os_Lab_Start(Mode);
    if (!s_started) return;
    while (Vmcu_Running()) Vmcu_WaitForInterrupt();   /* the idle loop: tasks run from the ends of ISRs */
    Os_Trace_Final();
    s_started = 0;
}

void ShutdownOS(StatusType Error)
{
    if (!s_started) return;
    if (Error == E_OK)   /* I6: an orderly shutdown (EcuM_GoDownHaltPoll) is not an error */
        Vmcu_Emitf("{\"type\":\"osDown\",\"t\":%llu}", (unsigned long long)Vmcu_Now());
    else
        Vmcu_Emitf("{\"type\":\"oserr\",\"t\":%llu,\"service\":\"ShutdownOS\",\"error\":\"%s\",\"text\":\"the OS stops: no task runs any more\"}",
                   (unsigned long long)Vmcu_Now(), Os_Lab_StatusName(Error));
    counter_stop();
    Os_Trace_Final();
    s_started = 0;
}

void Os_Lab_Halt(void)
{
    if (s_started || s_runDepth == 0 || Vmcu_IsrDepth() > 0) return;
    longjmp(*s_runJmp[s_runDepth - 1], 3);   /* the job ends here, like TerminateTask, without its checks */
}

StatusType ActivateTask(TaskType TaskID)
{
    StatusType r;
    if (!s_started) return os_error("ActivateTask", E_OS_ACCESS, "the OS has not started");
    if (cat1_call("ActivateTask")) return E_OS_CALLEVEL;
    if (TaskID >= s_cfg->TaskCount) return os_error("ActivateTask", E_OS_ID, "no such task");
    if (int_locked()) return os_error("ActivateTask", E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    r = activate(TaskID, "ActivateTask");
    if (r == E_OK && Vmcu_IsrDepth() == 0) os_dispatch(0);   /* from a task or idle: a more urgent task runs now */
    return r;
}

StatusType TerminateTask(void)
{
    if (!task_level()) return os_error("TerminateTask", E_OS_CALLEVEL, "not called by a task");
    if (int_locked()) return os_error("TerminateTask", E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    if (holds_resource(s_runDepth - 1)) return os_error("TerminateTask", E_OS_RESOURCE, "the task still holds a resource");
    longjmp(*s_runJmp[s_runDepth - 1], 1);
}

StatusType ChainTask(TaskType TaskID)
{
    TaskType self;
    if (!task_level()) return os_error("ChainTask", E_OS_CALLEVEL, "not called by a task");
    if (TaskID >= s_cfg->TaskCount) return os_error("ChainTask", E_OS_ID, "no such task");
    if (int_locked()) return os_error("ChainTask", E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    if (holds_resource(s_runDepth - 1)) return os_error("ChainTask", E_OS_RESOURCE, "the task still holds a resource");
    self = s_run[s_runDepth - 1];
    if (TaskID != self && s_act[TaskID] >= task_cfg(TaskID)->MaxActivations) {
        Os_Trace_TaskLost(TaskID);
        return os_error("ChainTask", E_OS_LIMIT, task_cfg(TaskID)->Name);
    }
    s_chain[s_runDepth - 1] = TaskID;
    longjmp(*s_runJmp[s_runDepth - 1], 1);
}

StatusType Schedule(void)
{
    if (!task_level()) return os_error("Schedule", E_OS_CALLEVEL, "not called by a task");
    if (int_locked()) return os_error("Schedule", E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    if (holds_resource(s_runDepth - 1)) return os_error("Schedule", E_OS_RESOURCE, "the task still holds a resource");
    os_dispatch(1);
    return E_OK;
}

StatusType GetTaskID(TaskRefType TaskID)
{
    if (cat1_call("GetTaskID")) return E_OS_CALLEVEL;
    if (TaskID == NULL_PTR) return os_error("GetTaskID", E_OS_VALUE, "NULL pointer");
    *TaskID = s_runDepth > 0 ? s_run[s_runDepth - 1] : INVALID_TASK;
    return E_OK;
}

StatusType GetTaskState(TaskType TaskID, TaskStateRefType State)
{
    if (s_cfg == NULL_PTR || TaskID >= s_cfg->TaskCount) return os_error("GetTaskState", E_OS_ID, "no such task");
    if (cat1_call("GetTaskState")) return E_OS_CALLEVEL;
    if (State == NULL_PTR) return os_error("GetTaskState", E_OS_VALUE, "NULL pointer");
    *State = s_state[TaskID] == RUNNING && s_runDepth > 0 && s_run[s_runDepth - 1] != TaskID ? READY : s_state[TaskID];   /* preempted = ready */
    return E_OK;
}

AppModeType GetActiveApplicationMode(void) { return s_mode; }

ISRType GetISRID(void)
{
    if (s_cfg != NULL_PTR && cat1_call("GetISRID")) return INVALID_ISR;
    return (s_isrDepth > 0 && s_isrStack[s_isrDepth - 1] > 0) ? (ISRType)(s_isrStack[s_isrDepth - 1] - 1) : INVALID_ISR;
}

StatusType GetCounterValue(CounterType CounterID, TickRefType Value)
{
    if (s_started && cat1_call("GetCounterValue")) return E_OS_CALLEVEL;
    if (!s_started || CounterID != 0u) return os_error("GetCounterValue", E_OS_ID, "no such counter");
    if (Value == NULL_PTR) return os_error("GetCounterValue", E_OS_VALUE, "NULL pointer");
    *Value = s_counter;
    return E_OK;
}

StatusType GetElapsedValue(CounterType CounterID, TickRefType Value, TickRefType ElapsedValue)
{
    uint64 mod;
    if (s_started && cat1_call("GetElapsedValue")) return E_OS_CALLEVEL;
    if (!s_started || CounterID != 0u) return os_error("GetElapsedValue", E_OS_ID, "no such counter");
    if (Value == NULL_PTR || ElapsedValue == NULL_PTR || *Value > s_cfg->Counter->MaxAllowedValue)
        return os_error("GetElapsedValue", E_OS_VALUE, "NULL pointer or a value above OsCounterMaxAllowedValue");
    mod = (uint64)s_cfg->Counter->MaxAllowedValue + 1u;
    *ElapsedValue = (TickType)(((uint64)s_counter + mod - *Value) % mod);
    *Value = s_counter;
    return E_OK;
}

static StatusType alarm_id(AlarmType AlarmID, const char *service)
{
    if (!s_started) return os_error(service, E_OS_ACCESS, "the OS has not started");
    if (cat1_call(service)) return E_OS_CALLEVEL;
    if (AlarmID >= s_cfg->AlarmCount) return os_error(service, E_OS_ID, "no such alarm");
    if (int_locked()) return os_error(service, E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    return E_OK;
}

StatusType GetAlarmBase(AlarmType AlarmID, AlarmBaseRefType Info)
{
    StatusType r = alarm_id(AlarmID, "GetAlarmBase");
    if (r != E_OK) return r;
    if (Info == NULL_PTR) return os_error("GetAlarmBase", E_OS_VALUE, "NULL pointer");
    Info->maxallowedvalue = s_cfg->Counter->MaxAllowedValue;
    Info->ticksperbase = s_cfg->Counter->TicksPerBase;
    Info->mincycle = s_cfg->Counter->MinCycle;
    return E_OK;
}

StatusType GetAlarm(AlarmType AlarmID, TickRefType Tick)
{
    uint64 mod;
    StatusType r = alarm_id(AlarmID, "GetAlarm");
    if (r != E_OK) return r;
    if (Tick == NULL_PTR) return os_error("GetAlarm", E_OS_VALUE, "NULL pointer");
    if (!s_alarmOn[AlarmID]) return os_error("GetAlarm", E_OS_NOFUNC, s_cfg->Alarms[AlarmID].Name);
    mod = (uint64)s_cfg->Counter->MaxAllowedValue + 1u;
    *Tick = (TickType)(((uint64)s_alarmAt[AlarmID] + mod - s_counter) % mod);
    return E_OK;
}

static StatusType set_alarm(AlarmType AlarmID, TickType at, TickType cycle, const char *service)
{
    const Os_CounterConfigType *c = s_cfg->Counter;
    if (s_alarmOn[AlarmID]) return os_error(service, E_OS_STATE, s_cfg->Alarms[AlarmID].Name);
    if (cycle != 0u && (cycle < c->MinCycle || cycle > c->MaxAllowedValue))
        return os_error(service, E_OS_VALUE, "cycle outside OsCounterMinCycle..OsCounterMaxAllowedValue");
    s_alarmOn[AlarmID] = 1u;
    s_alarmAt[AlarmID] = at;
    s_alarmCycle[AlarmID] = cycle;
    return E_OK;
}

StatusType SetRelAlarm(AlarmType AlarmID, TickType increment, TickType cycle)
{
    StatusType r = alarm_id(AlarmID, "SetRelAlarm");
    if (r != E_OK) return r;
    if (increment == 0u || increment > s_cfg->Counter->MaxAllowedValue)
        return os_error("SetRelAlarm", E_OS_VALUE, "increment outside 1..OsCounterMaxAllowedValue");
    return set_alarm(AlarmID, (TickType)(((uint64)s_counter + increment) % ((uint64)s_cfg->Counter->MaxAllowedValue + 1u)), cycle, "SetRelAlarm");
}

StatusType SetAbsAlarm(AlarmType AlarmID, TickType start, TickType cycle)
{
    StatusType r = alarm_id(AlarmID, "SetAbsAlarm");
    if (r != E_OK) return r;
    if (start > s_cfg->Counter->MaxAllowedValue) return os_error("SetAbsAlarm", E_OS_VALUE, "start above OsCounterMaxAllowedValue");
    return set_alarm(AlarmID, start, cycle, "SetAbsAlarm");
}

StatusType CancelAlarm(AlarmType AlarmID)
{
    StatusType r = alarm_id(AlarmID, "CancelAlarm");
    if (r != E_OK) return r;
    if (!s_alarmOn[AlarmID]) return os_error("CancelAlarm", E_OS_NOFUNC, s_cfg->Alarms[AlarmID].Name);
    s_alarmOn[AlarmID] = 0u;
    return E_OK;
}

/* ---------------------------------------------------------------- I2: resources */
static StatusType res_lock(ResourceType ResID, const char *service, uint8 *lock)
{
    if (!s_started) return os_error(service, E_OS_ACCESS, "the OS has not started");
    if (cat1_call(service)) return E_OS_CALLEVEL;
    if (int_locked()) return os_error(service, E_OS_DISABLEDINT, "called with interrupts disabled or suspended");
    if (ResID == RES_SCHEDULER) {
        if (Vmcu_IsrDepth() > 0) return os_error(service, E_OS_CALLEVEL, "RES_SCHEDULER is for tasks");
        *lock = lock_sched();
    } else if (ResID >= s_cfg->ResourceCount) {
        return os_error(service, E_OS_ID, "no such resource");
    } else {
        *lock = ResID;
    }
    if (Vmcu_IsrDepth() == 0 && s_runDepth == 0) return os_error(service, E_OS_CALLEVEL, "not called by a task or an ISR");
    return E_OK;
}

StatusType GetResource(ResourceType ResID)
{
    char what[160];
    uint8 lock = 0u;
    int i;
    StatusType r = res_lock(ResID, "GetResource", &lock);
    if (r != E_OK) return r;
    for (i = 0; i < s_heldCount; i++) {
        if (s_held[i].lock == lock) {
            snprintf(what, sizeof what, "%s is held already (by %s)", Os_Int_LockName(lock), s_held[i].owner >= OWNER_ISR ? "an ISR" : task_cfg(s_run[s_held[i].owner])->Name);
            return os_error("GetResource", E_OS_ACCESS, what);
        }
    }
    if (lock != lock_sched()) {
        if (Vmcu_IsrDepth() > 0) {
            int m = s_isrStack[s_isrDepth - 1];
            if (m <= 0 || !(s_cfg->Isrs[m - 1].Resources & (1uL << lock))) {
                snprintf(what, sizeof what, "%s does not reference %s (OsIsrResourceRef): the resource's ceiling does not cover it",
                         m > 0 ? s_cfg->Isrs[m - 1].Name : "this ISR", Os_Int_LockName(lock));
                return os_error("GetResource", E_OS_ACCESS, what);
            }
        } else if (!(task_cfg(s_run[s_runDepth - 1])->Resources & (1uL << lock))) {
            snprintf(what, sizeof what, "%s does not reference %s (OsTaskResourceRef): the resource's ceiling does not cover it",
                     task_cfg(s_run[s_runDepth - 1])->Name, Os_Int_LockName(lock));
            return os_error("GetResource", E_OS_ACCESS, what);
        }
    }
    if (s_heldCount >= (int)(sizeof s_held / sizeof s_held[0])) return os_error("GetResource", E_OS_LIMIT, "too many resources held");
    s_held[s_heldCount].lock = lock;
    s_held[s_heldCount].owner = frame_owner();
    s_heldCount++;
    apply_mask();
    Os_Trace_Lock(lock, 1);
    return E_OK;
}

StatusType ReleaseResource(ResourceType ResID)
{
    char what[160];
    uint8 lock = 0u;
    int i, owner;
    StatusType r = res_lock(ResID, "ReleaseResource", &lock);
    if (r != E_OK) return r;
    owner = frame_owner();
    for (i = s_heldCount - 1; i >= 0 && s_held[i].owner == owner; i--) {
        if (s_held[i].lock != lock) continue;
        if (i != s_heldCount - 1) {
            snprintf(what, sizeof what, "%s is not the resource taken last (%s): release in the reverse order", Os_Int_LockName(lock),
                     Os_Int_LockName(s_held[s_heldCount - 1].lock));
            return os_error("ReleaseResource", E_OS_NOFUNC, what);
        }
        s_heldCount--;
        apply_mask();
        Os_Trace_Lock(lock, 0);
        if (Vmcu_IsrDepth() == 0) os_dispatch(0);   /* a more urgent task that waited behind the ceiling runs now */
        return E_OK;
    }
    snprintf(what, sizeof what, "%s is not held by the caller", Os_Int_LockName(lock));
    return os_error("ReleaseResource", E_OS_NOFUNC, what);
}

/* ---------------------------------------------------------------- I2: interrupt locks */
void DisableAllInterrupts(void)
{
    if (s_disAll) { (void)os_error("DisableAllInterrupts", E_OS_NOFUNC, "called twice: it does not nest (SuspendAllInterrupts does)"); return; }
    if (!(s_susAll)) Os_Trace_Lock(lock_all(), 1);
    s_disAll = 1u;
    apply_mask();
}

void EnableAllInterrupts(void)
{
    if (!s_disAll) { (void)os_error("EnableAllInterrupts", E_OS_NOFUNC, "no DisableAllInterrupts before it"); return; }
    s_disAll = 0u;
    if (!s_susAll) Os_Trace_Lock(lock_all(), 0);
    apply_mask();
}

void SuspendAllInterrupts(void)
{
    if (s_susAll == 0xFFu) { (void)os_error("SuspendAllInterrupts", E_OS_LIMIT, "nested too deep"); return; }
    if (!s_disAll && s_susAll == 0u) Os_Trace_Lock(lock_all(), 1);
    s_susAll++;
    apply_mask();
}

void ResumeAllInterrupts(void)
{
    if (s_susAll == 0u) { (void)os_error("ResumeAllInterrupts", E_OS_NOFUNC, "no SuspendAllInterrupts before it"); return; }
    s_susAll--;
    if (!s_disAll && s_susAll == 0u) Os_Trace_Lock(lock_all(), 0);
    apply_mask();
}

void SuspendOSInterrupts(void)
{
    if (s_cfg != NULL_PTR && cat1_call("SuspendOSInterrupts")) return;
    if (s_susOs == 0xFFu) { (void)os_error("SuspendOSInterrupts", E_OS_LIMIT, "nested too deep"); return; }
    if (s_susOs == 0u) Os_Trace_Lock(lock_os(), 1);
    s_susOs++;
    apply_mask();
}

void ResumeOSInterrupts(void)
{
    if (s_cfg != NULL_PTR && cat1_call("ResumeOSInterrupts")) return;
    if (s_susOs == 0u) { (void)os_error("ResumeOSInterrupts", E_OS_NOFUNC, "no SuspendOSInterrupts before it"); return; }
    s_susOs--;
    if (s_susOs == 0u) Os_Trace_Lock(lock_os(), 0);
    apply_mask();
}
