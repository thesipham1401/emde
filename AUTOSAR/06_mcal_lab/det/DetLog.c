/* DetLog.c - DET log that survives a reset (see DetLog.h) */
#include "DetLog.h"

/* the slot numbers must fit the layout word, and at least one slot must be free to be reused */
typedef char DetLog_CheckConfig[((DETLOG_SLOTS <= 255u) && (DETLOG_KEEP_FIRST < DETLOG_SLOTS) &&
                                 (DETLOG_BOOTS >= 1u) && (DETLOG_BOOTS <= 255u)) ? 1 : -1];

/* After power-on this memory holds random values, and a reset can stop a write half way. So nothing in it is trusted without
 * its check word. */
DETLOG_NOINIT volatile DetLog_RamType DetLog_Ram;

/* every write to DetLog_Ram; in the lab a test can stop the software after any of them, as a reset does */
#ifdef DETLOG_LAB
void (*DetLog_Lab_AfterWrite)(void) = NULL_PTR;
#define DETLOG_SET(word, value) do { (word) = (value); if (DetLog_Lab_AfterWrite != NULL_PTR) DetLog_Lab_AfterWrite(); } while (0)
#else
#define DETLOG_SET(word, value) ((word) = (value))
#endif

static uint32 DetLog_Boot;        /* 0: this boot is not in the log yet (.bss is cleared on every boot) */
static uint32 DetLog_NextSeq;
static uint32 DetLog_StartTime;

static uint32 DetLog_Mix(uint32 h, uint32 value)
{
    h = (h ^ value) * 16777619u;
    return h ^ (h >> 15);
}

static uint32 DetLog_SlotCheck(uint32 i)
{
    uint32 h = DetLog_Mix(DETLOG_MAGIC, DETLOG_LAYOUT);
    h = DetLog_Mix(h, DetLog_Ram.Slots[i].Seq);
    h = DetLog_Mix(h, DetLog_Ram.Slots[i].Boot);
    h = DetLog_Mix(h, DetLog_Ram.Slots[i].Who);
    h = DetLog_Mix(h, DetLog_Ram.Slots[i].What);
    return DetLog_Mix(h, DetLog_Ram.Slots[i].FirstTime);
}

static uint32 DetLog_BootCheck(uint32 i)
{
    uint32 h = DetLog_Mix(DETLOG_MAGIC, DETLOG_LAYOUT);
    h = DetLog_Mix(h, DetLog_Ram.Boots[i].Boot);
    h = DetLog_Mix(h, DetLog_Ram.Boots[i].Reason);
    return DetLog_Mix(h, DetLog_Ram.Boots[i].BuildId);
}

static boolean DetLog_SlotValid(uint32 i)
{
    return (DetLog_Ram.Slots[i].Check == DetLog_SlotCheck(i)) ? TRUE : FALSE;
}

static boolean DetLog_BootValid(uint32 i)
{
    return (DetLog_Ram.Boots[i].Check == DetLog_BootCheck(i)) ? TRUE : FALSE;
}

static void DetLog_WriteBoot(uint32 reason)
{
    uint32 i = DetLog_Boot % DETLOG_BOOTS;
    DETLOG_SET(DetLog_Ram.Boots[i].Check, ~DetLog_BootCheck(i));
    DETLOG_SET(DetLog_Ram.Boots[i].Boot, DetLog_Boot);
    DETLOG_SET(DetLog_Ram.Boots[i].Reason, reason);
    DETLOG_SET(DetLog_Ram.Boots[i].BuildId, DETLOG_BUILD_ID);
    DETLOG_SET(DetLog_Ram.Boots[i].Check, DetLog_BootCheck(i));
}

/* continues after the highest boot and sequence number that are still readable; the header alone is not enough, because a reset
 * can hit its update */
static void DetLog_StartBoot(uint32 reason)
{
    uint32 i, boot = 0u, seq = 0u;

    if (DetLog_Ram.BootInverse == ~DetLog_Ram.Boot) boot = DetLog_Ram.Boot;
    for (i = 0u; i < DETLOG_BOOTS; i++) {
        if ((DetLog_BootValid(i) == TRUE) && (DetLog_Ram.Boots[i].Boot > boot)) boot = DetLog_Ram.Boots[i].Boot;
    }
    for (i = 0u; i < DETLOG_SLOTS; i++) {
        if (DetLog_SlotValid(i) == TRUE) {
            if (DetLog_Ram.Slots[i].Boot > boot) boot = DetLog_Ram.Slots[i].Boot;
            if (DetLog_Ram.Slots[i].Seq > seq) seq = DetLog_Ram.Slots[i].Seq;
        }
    }
    DetLog_NextSeq = seq + 1u;
    DetLog_Boot = boot + 1u;
    DetLog_StartTime = DETLOG_TIME();
    DETLOG_SET(DetLog_Ram.Magic, DETLOG_MAGIC);
    DETLOG_SET(DetLog_Ram.Layout, DETLOG_LAYOUT);
    DETLOG_SET(DetLog_Ram.TickNs, DETLOG_TICK_NS);
    DETLOG_SET(DetLog_Ram.Boot, DetLog_Boot);
    DETLOG_SET(DetLog_Ram.BootInverse, ~DetLog_Boot);
    DetLog_WriteBoot(reason);
}

void DetLog_Init(uint32 ResetReason)
{
    DETLOG_ENTER();
    if (DetLog_Boot == 0u) DetLog_StartBoot(ResetReason);
    else DetLog_WriteBoot(ResetReason);   /* an earlier error already started this boot: only the reason was missing */
    DETLOG_EXIT();
}

static void DetLog_Store(uint32 who, uint32 what)
{
    uint32 i, now, slot = DETLOG_SLOTS, oldest = 0xFFFFFFFFu;

    if (DetLog_Boot == 0u) DetLog_StartBoot(DETLOG_REASON_UNKNOWN);
    now = DETLOG_TIME() - DetLog_StartTime;

    for (i = 0u; i < DETLOG_SLOTS; i++) {
        if (DetLog_SlotValid(i) == FALSE) {
            if (oldest != 0u) { slot = i; oldest = 0u; }   /* the first free slot wins over every used one */
        } else if ((DetLog_Ram.Slots[i].Boot == DetLog_Boot) && (DetLog_Ram.Slots[i].Who == who) &&
                   (DetLog_Ram.Slots[i].What == what)) {
            DETLOG_SET(DetLog_Ram.Slots[i].LastTime, now);
            if (DetLog_Ram.Slots[i].Count != 0xFFFFFFFFu) DETLOG_SET(DetLog_Ram.Slots[i].Count, DetLog_Ram.Slots[i].Count + 1u);
            return;
        } else if ((i >= DETLOG_KEEP_FIRST) && (DetLog_Ram.Slots[i].Seq < oldest)) {
            slot = i;
            oldest = DetLog_Ram.Slots[i].Seq;
        } else {
            /* one of the first errors: never reused */
        }
    }
    if (slot < DETLOG_SLOTS) {
        DETLOG_SET(DetLog_Ram.Slots[slot].Check, ~DetLog_SlotCheck(slot));   /* invalid until everything is written */
        DETLOG_SET(DetLog_Ram.Slots[slot].Seq, DetLog_NextSeq);
        DETLOG_SET(DetLog_Ram.Slots[slot].Boot, DetLog_Boot);
        DETLOG_SET(DetLog_Ram.Slots[slot].Who, who);
        DETLOG_SET(DetLog_Ram.Slots[slot].What, what);
        DETLOG_SET(DetLog_Ram.Slots[slot].FirstTime, now);
        DETLOG_SET(DetLog_Ram.Slots[slot].LastTime, now);
        DETLOG_SET(DetLog_Ram.Slots[slot].Count, 1u);
        DETLOG_SET(DetLog_Ram.Slots[slot].Check, DetLog_SlotCheck(slot));
        DetLog_NextSeq++;
    }
}

static Std_ReturnType DetLog_Report(uint8 kind, uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    uint32 who = ((uint32)ModuleId << 16) | ((uint32)InstanceId << 8) | kind;
    uint32 what = ((uint32)ApiId << 8) | ErrorId;
    DETLOG_ENTER();
    DetLog_Store(who, what);
    DETLOG_EXIT();
    return E_OK;
}

Std_ReturnType DetLog_ErrorHook(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    return DetLog_Report(DETLOG_KIND_DEVELOPMENT, ModuleId, InstanceId, ApiId, ErrorId);
}

Std_ReturnType DetLog_RuntimeErrorHook(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    return DetLog_Report(DETLOG_KIND_RUNTIME, ModuleId, InstanceId, ApiId, ErrorId);
}

uint32 DetLog_Count(void)
{
    uint32 i, n = 0u;
    for (i = 0u; i < DETLOG_SLOTS; i++) {
        if (DetLog_SlotValid(i) == TRUE) n++;
    }
    return n;
}

Std_ReturnType DetLog_Get(uint32 Index, DetLog_EntryType *Entry)
{
    Std_ReturnType ret = E_NOT_OK;
    uint32 i, k, slot, last = 0u;

    if (Entry != NULL_PTR) {
        DETLOG_ENTER();
        for (k = 0u; k <= Index; k++) {   /* the next higher sequence number, Index + 1 times */
            slot = DETLOG_SLOTS;
            for (i = 0u; i < DETLOG_SLOTS; i++) {
                if ((DetLog_SlotValid(i) == TRUE) && (DetLog_Ram.Slots[i].Seq > last) &&
                    ((slot == DETLOG_SLOTS) || (DetLog_Ram.Slots[i].Seq < DetLog_Ram.Slots[slot].Seq))) slot = i;
            }
            if (slot == DETLOG_SLOTS) break;
            last = DetLog_Ram.Slots[slot].Seq;
            if (k == Index) {
                Entry->Seq = last;
                Entry->Boot = DetLog_Ram.Slots[slot].Boot;
                Entry->ModuleId = (uint16)(DetLog_Ram.Slots[slot].Who >> 16);
                Entry->InstanceId = (uint8)((DetLog_Ram.Slots[slot].Who >> 8) & 0xFFu);
                Entry->Kind = (uint8)(DetLog_Ram.Slots[slot].Who & 0xFFu);
                Entry->ApiId = (uint8)((DetLog_Ram.Slots[slot].What >> 8) & 0xFFu);
                Entry->ErrorId = (uint8)(DetLog_Ram.Slots[slot].What & 0xFFu);
                Entry->FirstTime = DetLog_Ram.Slots[slot].FirstTime;
                Entry->LastTime = DetLog_Ram.Slots[slot].LastTime;
                Entry->Count = DetLog_Ram.Slots[slot].Count;
                ret = E_OK;
            }
        }
        DETLOG_EXIT();
    }
    return ret;
}

Std_ReturnType DetLog_GetBoot(uint32 BootsAgo, DetLog_BootType *Boot)
{
    Std_ReturnType ret = E_NOT_OK;
    uint32 boot, i;

    if ((Boot != NULL_PTR) && (BootsAgo < DETLOG_BOOTS) && (BootsAgo < DetLog_Boot)) {
        DETLOG_ENTER();
        boot = DetLog_Boot - BootsAgo;
        i = boot % DETLOG_BOOTS;
        if ((DetLog_BootValid(i) == TRUE) && (DetLog_Ram.Boots[i].Boot == boot)) {
            Boot->Boot = boot;
            Boot->Reason = DetLog_Ram.Boots[i].Reason;
            Boot->BuildId = DetLog_Ram.Boots[i].BuildId;
            ret = E_OK;
        }
        DETLOG_EXIT();
    }
    return ret;
}

void DetLog_Clear(void)
{
    uint32 i;
    DETLOG_ENTER();
    for (i = 0u; i < DETLOG_SLOTS; i++) DETLOG_SET(DetLog_Ram.Slots[i].Check, ~DetLog_SlotCheck(i));
    DETLOG_EXIT();
}

#ifdef DETLOG_LAB
void DetLog_Lab_Reset(void)
{
    DetLog_Boot = 0u;
    DetLog_NextSeq = 0u;
    DetLog_StartTime = 0u;
}
#endif
