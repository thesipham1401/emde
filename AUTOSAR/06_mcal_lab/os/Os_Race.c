/* Os_Race.c - the lab's race detector (I2). The application declares its shared data (Os_Lab_DeclareData) and frames every access
 * (Os_Lab_DataBegin, Os_Lab_DataEnd). The detector learns which contexts (tasks, ISRs) read and write each item. At each access it
 * asks the kernel, for every other context that accesses the item (one of the two writing): could it preempt the running one now,
 * given the priorities, the preemptability, the resources held and the interrupt locks (Os_Int_CouldPreempt)? If so the access is
 * unprotected: it counts as a race and the first one of each pair of contexts is a "race" event. This finds the fault whether or
 * not the preemption happens in this run, as a static analysis would. An access that really was interleaved with another context's
 * unfinished one counts as torn (the corrupted copy you would see on the bench).
 *
 * The first access of a context is checked against the contexts seen so far only; in a run of a second every context has been seen
 * long before the end. */
#include <stdio.h>
#include <string.h>
#include "Os_Int.h"

#define OPEN_MAX 8
#define PAIRS_MAX 64

static const char *const *s_names;
static uint8 s_count;
static int   s_on;

static uint32 s_taskR[OS_MAX_DATA], s_taskW[OS_MAX_DATA];      /* bit t: task t reads / writes the item */
static uint64 s_isrR[OS_MAX_DATA], s_isrW[OS_MAX_DATA];        /* bit m: ISR meta ID m */
static struct { int ctx; boolean write; } s_open[OS_MAX_DATA][OPEN_MAX];   /* accesses begun and not ended, oldest first */
static uint8  s_openN[OS_MAX_DATA];
static Os_LabDataStatsType s_ds[OS_MAX_DATA];
static struct { uint8 data; int a, b; } s_said[PAIRS_MAX];      /* the pairs already reported */
static uint8  s_saidN;

void Os_Race_Reset(void) { s_names = NULL_PTR; s_count = 0u; s_on = 0; }

void Os_Race_Start(void)
{
    memset(s_taskR, 0, sizeof s_taskR);
    memset(s_taskW, 0, sizeof s_taskW);
    memset(s_isrR, 0, sizeof s_isrR);
    memset(s_isrW, 0, sizeof s_isrW);
    memset(s_openN, 0, sizeof s_openN);
    memset(s_ds, 0, sizeof s_ds);
    s_saidN = 0u;
    s_on = 1;
}

void Os_Race_Meta(void)
{
    uint8 i;
    Os_Trace_Put(",\"data\":[");
    for (i = 0u; i < s_count; i++) Os_Trace_Put("%s\"%s\"", i ? "," : "", s_names[i]);
    Os_Trace_Put("]");
}

void Os_Race_Stats(void)
{
    uint8 i;
    Os_Trace_Put(",\"data\":[");
    for (i = 0u; i < s_count; i++) {
        Os_Trace_Put("%s{\"acc\":%lu,\"races\":%lu,\"torn\":%lu}", i ? "," : "", (unsigned long)s_ds[i].accesses,
                     (unsigned long)s_ds[i].races, (unsigned long)s_ds[i].torn);
    }
    Os_Trace_Put("]");
}

void Os_Lab_DeclareData(const char *const *Names, uint8 Count)
{
    s_names = Names;
    s_count = Count > OS_MAX_DATA ? (uint8)OS_MAX_DATA : Count;
}

static int accessor(uint8 id, int ctx, boolean *writes)
{
    if (ctx >= OS_CTX_ISR) {
        uint64 bit = 1uLL << (ctx - OS_CTX_ISR);
        *writes = (s_isrW[id] & bit) != 0u;
        return ((s_isrR[id] | s_isrW[id]) & bit) != 0u;
    }
    *writes = (s_taskW[id] & (1uL << ctx)) != 0u;
    return ((s_taskR[id] | s_taskW[id]) & (1uL << ctx)) != 0u;
}

static void note(uint8 id, int ctx, boolean write)
{
    if (ctx >= OS_CTX_ISR) { uint64 bit = 1uLL << (ctx - OS_CTX_ISR); if (write) s_isrW[id] |= bit; else s_isrR[id] |= bit; }
    else if (write) s_taskW[id] |= 1uL << ctx; else s_taskR[id] |= 1uL << ctx;
}

static int said(uint8 id, int a, int b)
{
    uint8 i;
    for (i = 0u; i < s_saidN; i++) if (s_said[i].data == id && s_said[i].a == a && s_said[i].b == b) return 1;
    if (s_saidN < PAIRS_MAX) { s_said[s_saidN].data = id; s_said[s_saidN].a = a; s_said[s_saidN].b = b; s_saidN++; }
    return 0;
}

static void report(uint8 id, int ctx, int other, boolean write, boolean otherWrites, const char *kind)
{
    char text[256];
    if (kind[0] == 'p' && said(id, ctx, other)) return;   /* a possible race once per pair; every torn access */
    if (kind[0] == 'p') {
        snprintf(text, sizeof text, "%s %s %s while %s, which %s it, could preempt it: the access is not protected", Os_Int_ContextName(ctx),
                 write ? "writes" : "reads", s_names[id], Os_Int_ContextName(other), otherWrites ? "writes" : "reads");
    } else {
        snprintf(text, sizeof text, "%s %s %s in the middle of an access of %s, which it preempted: the data is torn", Os_Int_ContextName(ctx),
                 write ? "writes" : "reads", s_names[id], Os_Int_ContextName(other));
    }
    Vmcu_Emitf("{\"type\":\"race\",\"t\":%llu,\"data\":%u,\"kind\":\"%s\",\"ctx\":\"%s\",\"other\":\"%s\",\"text\":\"%s\"}",
               (unsigned long long)Vmcu_Now(), (unsigned)id, kind, Os_Int_ContextName(ctx), Os_Int_ContextName(other), text);
}

void Os_Lab_DataBegin(uint8 Id, boolean Write)
{
    const Os_ConfigType *cfg;
    int ctx, k, unsafe = 0;
    uint8 i;
    if (!s_on || Id >= s_count) return;
    cfg = Os_Int_Config();
    ctx = Os_Int_Context();
    if (ctx < 0) return;   /* before the first task: the start-up has no concurrency */
    note(Id, ctx, Write);
    s_ds[Id].accesses++;
    /* torn: another context's access is open (it was preempted in the middle of it) */
    for (k = 0; k < s_openN[Id]; k++) {
        if (s_open[Id][k].ctx != ctx && (Write || s_open[Id][k].write)) {
            s_ds[Id].torn++;
            report(Id, ctx, s_open[Id][k].ctx, Write, s_open[Id][k].write, "torn");
        }
    }
    /* possible: an accessor could preempt this access */
    for (i = 0u; i < cfg->TaskCount; i++) {
        boolean w;
        if ((int)i == ctx || !accessor(Id, (int)i, &w) || !(Write || w)) continue;
        if (Os_Int_CouldPreempt((int)i)) { unsafe = 1; report(Id, ctx, (int)i, Write, w, "possible"); }
    }
    for (i = 0u; i <= cfg->IsrCount; i++) {
        boolean w;
        int other = OS_CTX_ISR + (int)i;
        if (other == ctx || !accessor(Id, other, &w) || !(Write || w)) continue;
        if (Os_Int_CouldPreempt(other)) { unsafe = 1; report(Id, ctx, other, Write, w, "possible"); }
    }
    if (unsafe) s_ds[Id].races++;
    if (s_openN[Id] < OPEN_MAX) { s_open[Id][s_openN[Id]].ctx = ctx; s_open[Id][s_openN[Id]].write = Write; s_openN[Id]++; }
}

void Os_Lab_DataEnd(uint8 Id)
{
    int ctx, k;
    if (!s_on || Id >= s_count) return;
    ctx = Os_Int_Context();
    for (k = s_openN[Id] - 1; k >= 0; k--) {
        if (s_open[Id][k].ctx != ctx) continue;
        for (; k + 1 < s_openN[Id]; k++) s_open[Id][k] = s_open[Id][k + 1];
        s_openN[Id]--;
        return;
    }
}

/* a task or ISR frame ended (I3: a stack fault can end it in the middle of an access): its open accesses close */
void Os_Race_FrameEnd(int ctx)
{
    uint8 id;
    int k, n;
    for (id = 0u; id < s_count; id++) {
        for (k = 0, n = 0; k < s_openN[id]; k++) if (s_open[id][k].ctx != ctx) s_open[id][n++] = s_open[id][k];
        s_openN[id] = (uint8)n;
    }
}

void Os_Lab_GetDataStats(uint8 Id, Os_LabDataStatsType *Stats)
{
    if (Id < OS_MAX_DATA) *Stats = s_ds[Id]; else memset(Stats, 0, sizeof *Stats);
}
