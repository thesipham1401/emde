/* Os_Trace.c - what the OS saw (I1, I2: locks): every context switch is an event for the Timeline tab, and the time between switches goes to
 * the running task or ISR (execution time) and to the 10 ms load windows. Statistics go out as an osStats event every 100 ms
 * and when StartOS returns; tools/timing.py and the Timeline tab read them. Event formats: docs/2026-12-22-integration-lab-design.md §9.
 *
 * Execution time counts only the time the task or ISR itself ran (nested ISRs and preempting tasks do not count); response
 * time runs from the job's activation to its end. */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "Os_Int.h"

#define CTX_ISR OS_CTX_ISR   /* a context on the stack: a task ID, or CTX_ISR + the ISR's meta ID (0 the counter's ISR, 1 + i OsIsr i) */
#define CTX_MAX ((int)(OS_MAX_TASKS + OS_MAX_ISRS + 4u))

static const Os_LabRunnableType *s_runDecl;
static uint8  s_runCount;
static uint32 s_loadBudget;          /* 1/100 %; 0 = none declared */
static uint32 s_intLockUs, s_resUs;  /* lock budgets; 0 = none declared */
static uint32 s_stackTotal, s_stackMargin;   /* I3: stack RAM budget (bytes) and margin (%); 0 = none declared */

static int    s_on;
static Os_LabTaskStatsType     s_task[OS_MAX_TASKS];
static Os_LabIsrStatsType      s_isr[OS_MAX_ISRS + 1];
static Os_LabRunnableStatsType s_rs[OS_MAX_RUNNABLES];
static uint64 s_runAct[OS_MAX_RUNNABLES];

static int    s_ctx[CTX_MAX];        /* the running contexts, bottom first; empty = idle */
static uint64 s_ctxExec[CTX_MAX];    /* execution time of each so far */
static int    s_depth;
static uint64 s_last;                /* time accounted up to here */

static uint64 s_winEnd, s_winBusy, s_loadSum;
static Os_LabLoadType s_load;
static uint64 s_nextStats;

#define LOCK_MAX (OS_MAX_RESOURCES + 3u)
static Os_LabLockStatsType s_lock[LOCK_MAX];
static uint64 s_lockSince[LOCK_MAX];

/* ---------------------------------------------------------------- a small string builder for the long events */
static char   s_buf[8192];
static size_t s_len;
static void put(const char *fmt, ...)
{
    va_list ap;
    int n;
    if (s_len >= sizeof s_buf) return;
    va_start(ap, fmt);
    n = vsnprintf(s_buf + s_len, sizeof s_buf - s_len, fmt, ap);
    va_end(ap);
    if (n > 0) s_len += (size_t)n;
    if (s_len >= sizeof s_buf) s_len = sizeof s_buf - 1u;
}

void Os_Trace_Put(const char *fmt, ...)
{
    va_list ap;
    int n;
    if (s_len >= sizeof s_buf) return;
    va_start(ap, fmt);
    n = vsnprintf(s_buf + s_len, sizeof s_buf - s_len, fmt, ap);
    va_end(ap);
    if (n > 0) s_len += (size_t)n;
    if (s_len >= sizeof s_buf) s_len = sizeof s_buf - 1u;
}

/* ---------------------------------------------------------------- time accounting */
static void close_window(void)
{
    uint32 pct = (uint32)(s_winBusy * 10000u / OS_LOAD_WINDOW_NS);
    s_load.windows++;
    if (pct > s_load.maxPctX100) s_load.maxPctX100 = pct;
    s_loadSum += pct;
    s_load.avgPctX100 = (uint32)(s_loadSum / s_load.windows);
    s_winBusy = 0u;
    s_winEnd += OS_LOAD_WINDOW_NS;
}

static void account(uint64 now)
{
    while (s_last < now) {
        uint64 end = now < s_winEnd ? now : s_winEnd;
        if (s_depth > 0) {
            s_ctxExec[s_depth - 1] += end - s_last;
            s_winBusy += end - s_last;
        }
        s_last = end;
        if (s_last == s_winEnd) close_window();
    }
}

static void emit_stats(int final)
{
    uint8 i;
    const Os_ConfigType *cfg = Os_Int_Config();
    s_len = 0u;
    put("{\"type\":\"osStats\",\"t\":%llu,\"final\":%d,\"tasks\":[", (unsigned long long)s_last, final);
    for (i = 0u; i < cfg->TaskCount; i++) {
        const Os_LabTaskStatsType *s = &s_task[i];
        put("%s{\"act\":%lu,\"lost\":%lu,\"pre\":%lu,\"jobs\":%lu,\"execMax\":%llu,\"respMax\":%llu,\"exec\":%llu}", i ? "," : "",
            (unsigned long)s->activations, (unsigned long)s->lost, (unsigned long)s->preemptions, (unsigned long)s->jobs,
            (unsigned long long)s->execMaxNs, (unsigned long long)s->respMaxNs, (unsigned long long)s->execTotalNs);
    }
    put("],\"isrs\":[");
    for (i = 0u; i <= cfg->IsrCount; i++) {
        put("%s{\"n\":%lu,\"execMax\":%llu,\"exec\":%llu,\"stack\":%lu}", i ? "," : "", (unsigned long)s_isr[i].count,
            (unsigned long long)s_isr[i].execMaxNs, (unsigned long long)s_isr[i].execTotalNs, (unsigned long)Os_Int_IsrStackPeak((int)i));
    }
    put("],\"runs\":[");
    for (i = 0u; i < s_runCount; i++) {
        put("%s{\"runs\":%lu,\"miss\":%lu,\"respMax\":%llu}", i ? "," : "", (unsigned long)s_rs[i].runs, (unsigned long)s_rs[i].misses,
            (unsigned long long)s_rs[i].respMaxNs);
    }
    put("],\"locks\":[");
    for (i = 0u; i < Os_Int_LockCount(); i++) {
        put("%s{\"n\":%lu,\"holdMax\":%llu}", i ? "," : "", (unsigned long)s_lock[i].count, (unsigned long long)s_lock[i].holdMaxNs);
    }
    put("],\"stacks\":[");
    {
        Os_LabStackStatsType st;
        for (i = 0u; i < cfg->TaskCount; i++) { Os_Lab_GetTaskStackStats(i, &st); put("%s{\"peak\":%u}", i ? "," : "", (unsigned)st.peak); }
        Os_Lab_GetIsrStackStats(&st);
        put("%s{\"peak\":%u}", cfg->TaskCount ? "," : "", (unsigned)st.peak);
    }
    put("]");
    Os_Race_Stats();
    put(",\"load\":{\"windows\":%lu,\"max\":%lu,\"avg\":%lu},\"errors\":%lu}", (unsigned long)s_load.windows,
        (unsigned long)s_load.maxPctX100, (unsigned long)s_load.avgPctX100, (unsigned long)Os_Lab_ErrorCount());
    Vmcu_Emitf("%s", s_buf);
}

/* every trace call starts here: the time since the last switch goes to whoever ran, and the periodic statistics go out */
static uint64 touch(void)
{
    uint64 now = Vmcu_Now();
    account(now);
    while (now >= s_nextStats) {
        emit_stats(0);
        s_nextStats += OS_STATS_EVERY_NS;
    }
    return now;
}

static void push(int ctx)
{
    if (s_depth < CTX_MAX) {
        s_ctx[s_depth] = ctx;
        s_ctxExec[s_depth] = 0u;
        s_depth++;
    }
}

static int top_is_task(void) { return s_depth > 0 && s_ctx[s_depth - 1] < CTX_ISR; }

/* ---------------------------------------------------------------- the kernel's calls */
void Os_Trace_Reset(void)
{
    s_runDecl = NULL_PTR;
    s_runCount = 0u;
    s_loadBudget = 0u;
    s_intLockUs = s_resUs = 0u;
    s_stackTotal = s_stackMargin = 0u;
    s_on = 0;
}

void Os_Trace_Start(void)
{
    const Os_ConfigType *cfg = Os_Int_Config();
    const Os_CounterConfigType *c = cfg->Counter;
    uint8 i;
    char name[16];
    memset(s_task, 0, sizeof s_task);
    memset(s_isr, 0, sizeof s_isr);
    memset(s_rs, 0, sizeof s_rs);
    memset(s_lock, 0, sizeof s_lock);
    s_depth = 0;
    s_last = Vmcu_Now();
    s_winEnd = s_last + OS_LOAD_WINDOW_NS;
    s_winBusy = s_loadSum = 0u;
    memset(&s_load, 0, sizeof s_load);
    s_nextStats = s_last + OS_STATS_EVERY_NS;
    s_on = 1;
    s_len = 0u;
    put("{\"type\":\"osMeta\",\"t\":%llu,\"tickNs\":%lu,\"windowNs\":%llu,\"tasks\":[", (unsigned long long)s_last, (unsigned long)c->TickNs,
        (unsigned long long)OS_LOAD_WINDOW_NS);
    for (i = 0u; i < cfg->TaskCount; i++) {
        put("%s{\"name\":\"%s\",\"prio\":%u,\"sched\":\"%s\",\"act\":%u}", i ? "," : "", cfg->Tasks[i].Name, (unsigned)cfg->Tasks[i].Priority,
            cfg->Tasks[i].Preemptive ? "FULL" : "NON", (unsigned)cfg->Tasks[i].MaxActivations);
    }
    Os_Int_SourceName((Irq_SourceType)(IRQ_STM0_SR0 + c->HwChannel), name);
    put("],\"isrs\":[{\"name\":\"Os_SystemTimer\",\"source\":\"%s\",\"prio\":%u,\"cat\":2,\"hw\":%u}", name, (unsigned)c->IsrPriority,
        (unsigned)c->IsrPriority);
    for (i = 0u; i < cfg->IsrCount; i++) {
        Os_Int_SourceName(cfg->Isrs[i].Source, name);
        /* hw: the SRPN the driver set before StartOS (I3: the latency follows the real priority, not the configured one) */
        put(",{\"name\":\"%s\",\"source\":\"%s\",\"prio\":%u,\"cat\":%u,\"hw\":%u}", cfg->Isrs[i].Name, name, (unsigned)cfg->Isrs[i].Priority,
            (unsigned)cfg->Isrs[i].Category, (unsigned)Vmcu_IrqSourcePriority(cfg->Isrs[i].Source));
    }
    put("],\"runnables\":[");
    for (i = 0u; i < s_runCount; i++) {
        put("%s{\"name\":\"%s\",\"periodUs\":%lu,\"deadlineUs\":%lu}", i ? "," : "", s_runDecl[i].Name, (unsigned long)s_runDecl[i].PeriodUs,
            (unsigned long)s_runDecl[i].DeadlineUs);
    }
    put("],\"locks\":[");
    for (i = 0u; i < Os_Int_LockCount(); i++) {
        put("%s{\"name\":\"%s\",\"kind\":\"%s\",\"mask\":%u}", i ? "," : "", Os_Int_LockName(i), i + 2u >= Os_Int_LockCount() ? "int" : "res",
            (unsigned)(i < cfg->ResourceCount ? cfg->Resources[i].IsrMask : 0u));   /* I3: the ISRs below mask wait while it is held */
    }
    put("]");
    Os_Race_Meta();
    if (s_loadBudget != 0u) put(",\"loadBudget\":%lu", (unsigned long)s_loadBudget);
    put(",\"stacks\":[");
    {
        Os_LabStackStatsType st;
        for (i = 0u; i < cfg->TaskCount; i++) { Os_Lab_GetTaskStackStats(i, &st); put("%s{\"name\":\"%s\",\"size\":%u}", i ? "," : "", cfg->Tasks[i].Name, (unsigned)st.size); }
        Os_Lab_GetIsrStackStats(&st);
        put("%s{\"name\":\"Interrupt stack\",\"size\":%u}", cfg->TaskCount ? "," : "", (unsigned)st.size);
    }
    put("]");
    if (s_stackTotal != 0u) put(",\"stackBudget\":{\"total\":%lu,\"marginPct\":%lu}", (unsigned long)s_stackTotal, (unsigned long)s_stackMargin);
    if (s_intLockUs != 0u) put(",\"lockBudgetUs\":{\"int\":%lu,\"res\":%lu}", (unsigned long)s_intLockUs, (unsigned long)s_resUs);
    put("}");
    Vmcu_Emitf("%s", s_buf);
}

void Os_Trace_TaskActivated(TaskType t)
{
    uint64 now;
    if (!s_on) return;
    now = touch();
    s_task[t].activations++;
    Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%u,\"ev\":\"act\"}", (unsigned long long)now, (unsigned)t);
}

void Os_Trace_TaskLost(TaskType t)
{
    uint64 now;
    if (!s_on) return;
    now = touch();
    s_task[t].lost++;
    Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%u,\"ev\":\"lost\"}", (unsigned long long)now, (unsigned)t);
}

void Os_Trace_TaskStart(TaskType t)
{
    uint64 now;
    if (!s_on) return;
    now = touch();
    if (top_is_task()) {
        int below = s_ctx[s_depth - 1];
        s_task[below].preemptions++;
        Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%d,\"ev\":\"pre\"}", (unsigned long long)now, below);
    }
    push((int)t);
    Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%u,\"ev\":\"start\"}", (unsigned long long)now, (unsigned)t);
}

void Os_Trace_TaskEnd(TaskType t, uint64 activationNs)
{
    uint64 now, exec, resp;
    Os_LabTaskStatsType *s = &s_task[t];
    if (!s_on) return;
    now = touch();
    exec = s_depth > 0 ? s_ctxExec[s_depth - 1] : 0u;
    if (s_depth > 0) s_depth--;
    resp = now - activationNs;
    s->jobs++;
    s->execTotalNs += exec;
    if (exec > s->execMaxNs) s->execMaxNs = exec;
    if (resp > s->respMaxNs) s->respMaxNs = resp;
    Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%u,\"ev\":\"end\",\"exec\":%llu,\"resp\":%llu}", (unsigned long long)now, (unsigned)t,
               (unsigned long long)exec, (unsigned long long)resp);
    if (top_is_task()) Vmcu_Emitf("{\"type\":\"task\",\"t\":%llu,\"id\":%d,\"ev\":\"res\"}", (unsigned long long)now, s_ctx[s_depth - 1]);
}

void Os_Trace_IsrEnter(int metaId)
{
    uint64 now;
    if (!s_on) return;
    now = touch();
    push(CTX_ISR + metaId);
    s_isr[metaId].count++;
    Vmcu_Emitf("{\"type\":\"isr\",\"t\":%llu,\"id\":%d,\"ev\":\"enter\"}", (unsigned long long)now, metaId);
}

void Os_Trace_IsrLeave(void)
{
    uint64 now, exec;
    int id;
    if (!s_on || s_depth == 0 || s_ctx[s_depth - 1] < CTX_ISR) return;
    now = touch();
    id = s_ctx[s_depth - 1] - CTX_ISR;
    exec = s_ctxExec[s_depth - 1];
    s_depth--;
    s_isr[id].execTotalNs += exec;
    if (exec > s_isr[id].execMaxNs) s_isr[id].execMaxNs = exec;
    Vmcu_Emitf("{\"type\":\"isr\",\"t\":%llu,\"id\":%d,\"ev\":\"leave\",\"exec\":%llu}", (unsigned long long)now, id, (unsigned long long)exec);
}

void Os_Trace_Lock(uint8 lock, int get)
{
    uint64 now, hold = 0u;
    if (!s_on || lock >= LOCK_MAX) return;
    now = touch();
    if (get) {
        s_lockSince[lock] = now;
        s_lock[lock].count++;
    } else {
        hold = now - s_lockSince[lock];
        if (hold > s_lock[lock].holdMaxNs) s_lock[lock].holdMaxNs = hold;
    }
    Vmcu_Emitf("{\"type\":\"lock\",\"t\":%llu,\"id\":%u,\"ev\":\"%s\",\"hold\":%llu}", (unsigned long long)now, (unsigned)lock,
               get ? "get" : "rel", (unsigned long long)hold);
}

void Os_Trace_Final(void)
{
    if (!s_on) return;
    account(Vmcu_Now());
    emit_stats(1);
    s_on = 0;
}

/* ---------------------------------------------------------------- runnables and statistics (Os.h lab interface) */
void Os_Lab_DeclareRunnables(const Os_LabRunnableType *Runnables, uint8 Count)
{
    s_runDecl = Runnables;
    s_runCount = Count > OS_MAX_RUNNABLES ? (uint8)OS_MAX_RUNNABLES : Count;
}

void Os_Lab_DeclareLoadBudget(uint32 PctX100) { s_loadBudget = PctX100; }
void Os_Lab_DeclareLockBudgets(uint32 IntLockUs, uint32 ResourceUs) { s_intLockUs = IntLockUs; s_resUs = ResourceUs; }
void Os_Lab_DeclareStackBudget(uint32 TotalBytes, uint32 MarginPct) { s_stackTotal = TotalBytes; s_stackMargin = MarginPct; }

void Os_Lab_RunnableBegin(uint8 Id)
{
    uint64 now;
    if (!s_on || Id >= s_runCount) return;
    now = touch();
    s_runAct[Id] = Os_Int_JobActivation();
    Vmcu_Emitf("{\"type\":\"run\",\"t\":%llu,\"id\":%u,\"ev\":\"begin\",\"act\":%llu}", (unsigned long long)now, (unsigned)Id,
               (unsigned long long)s_runAct[Id]);
}

void Os_Lab_RunnableEnd(uint8 Id)
{
    uint64 now, resp;
    int miss;
    if (!s_on || Id >= s_runCount) return;
    now = touch();
    resp = now - s_runAct[Id];
    miss = resp > (uint64)s_runDecl[Id].DeadlineUs * 1000u;
    s_rs[Id].runs++;
    if (miss) s_rs[Id].misses++;
    if (resp > s_rs[Id].respMaxNs) s_rs[Id].respMaxNs = resp;
    Vmcu_Emitf("{\"type\":\"run\",\"t\":%llu,\"id\":%u,\"ev\":\"end\",\"resp\":%llu,\"miss\":%d}", (unsigned long long)now, (unsigned)Id,
               (unsigned long long)resp, miss);
}

void Os_Lab_GetTaskStats(TaskType TaskID, Os_LabTaskStatsType *Stats)
{
    if (TaskID < OS_MAX_TASKS) *Stats = s_task[TaskID]; else memset(Stats, 0, sizeof *Stats);
}

void Os_Lab_GetIsrStats(ISRType IsrID, Os_LabIsrStatsType *Stats)
{
    int m = IsrID == OS_LAB_SYSTEM_TIMER ? 0 : (int)IsrID + 1;
    if (m <= (int)OS_MAX_ISRS) *Stats = s_isr[m]; else memset(Stats, 0, sizeof *Stats);
}

void Os_Lab_GetRunnableStats(uint8 Id, Os_LabRunnableStatsType *Stats)
{
    if (Id < OS_MAX_RUNNABLES) *Stats = s_rs[Id]; else memset(Stats, 0, sizeof *Stats);
}

void Os_Lab_GetLockStats(uint8 LockId, Os_LabLockStatsType *Stats)
{
    if (LockId < LOCK_MAX) *Stats = s_lock[LockId]; else memset(Stats, 0, sizeof *Stats);
}

void Os_Lab_GetLoad(Os_LabLoadType *Load)
{
    if (s_on) account(Vmcu_Now());
    *Load = s_load;
}
