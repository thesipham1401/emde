/* DetLog.h - DET log that survives a reset (portable: needs only Std_Types.h and DetLog_Cfg.h).
 *
 * It keeps the DET errors in RAM that the start-up code does not clear, so an error reported just before a reset can still be
 * read afterwards. The same error repeated within one boot takes one slot (first time, last time, count), so an error reported
 * in every cycle cannot push the others out. The first DETLOG_KEEP_FIRST errors stay until DetLog_Clear.
 *
 * Connect it by configuration, the DET itself is not changed (DefaultErrorTracer SWS: DetErrorHook, DetReportRuntimeErrorCallout):
 *     DetNotification/DetErrorHook                 = DetLog_ErrorHook
 *     DetNotification/DetReportRuntimeErrorCallout = DetLog_RuntimeErrorHook
 * Read it with tools/detlog.py from a memory dump of DetLog_Ram. How to use it in a project: docs/det-log-guide.md */
#ifndef DETLOG_H
#define DETLOG_H

#include "Std_Types.h"
#include "DetLog_Cfg.h"

#define DETLOG_KIND_DEVELOPMENT 1u
#define DETLOG_KIND_RUNTIME     2u
#define DETLOG_REASON_UNKNOWN   0xFFFFFFFFu   /* an error came before DetLog_Init, or DetLog_Init was never called */

typedef struct {
    uint32 Seq;          /* 1, 2, 3, ... in the order of the first reports; a gap means errors that were overwritten */
    uint32 Boot;         /* number of the boot it was reported in */
    uint16 ModuleId;
    uint8  InstanceId;
    uint8  ApiId;
    uint8  ErrorId;
    uint8  Kind;         /* DETLOG_KIND_* */
    uint32 FirstTime;    /* ticks of DETLOG_TIME() since the start of that boot */
    uint32 LastTime;
    uint32 Count;        /* stops at 0xFFFFFFFF */
} DetLog_EntryType;

typedef struct {
    uint32 Boot;
    uint32 Reason;       /* what the project passed to DetLog_Init, for example the raw reset status register */
    uint32 BuildId;
} DetLog_BootType;

/* Starts a new boot in the log. Call it as early as possible, with the reset reason. Errors reported before are kept too. */
void DetLog_Init(uint32 ResetReason);

/* the two DET hooks; they always return E_OK */
Std_ReturnType DetLog_ErrorHook(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);
Std_ReturnType DetLog_RuntimeErrorHook(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);

/* reading in the ECU, for example for a diagnostic service; Index 0 is the oldest entry */
uint32         DetLog_Count(void);
Std_ReturnType DetLog_Get(uint32 Index, DetLog_EntryType *Entry);
Std_ReturnType DetLog_GetBoot(uint32 BootsAgo, DetLog_BootType *Boot);   /* 0 = this boot */

/* removes the errors; the boot counter and the boot records stay */
void DetLog_Clear(void);

/* ---- memory layout, read by tools/detlog.py: 32-bit words only, so every compiler lays it out the same way ---- */
#define DETLOG_MAGIC   0x444C4F47u   /* "DLOG" */
#define DETLOG_VERSION 1u
#define DETLOG_LAYOUT  ((DETLOG_VERSION << 24) | (DETLOG_SLOTS << 16) | (DETLOG_KEEP_FIRST << 8) | DETLOG_BOOTS)

typedef struct {
    uint32 Seq, Boot;
    uint32 Who;          /* ModuleId << 16 | InstanceId << 8 | Kind */
    uint32 What;         /* ApiId << 8 | ErrorId */
    uint32 FirstTime;
    uint32 Check;        /* over the five words above and the layout; written last */
    uint32 LastTime, Count;   /* not in Check: a reset between these two writes must not cost the entry */
} DetLog_SlotType;

typedef struct { uint32 Boot, Reason, BuildId, Check; } DetLog_BootSlotType;

typedef struct {
    uint32 Magic, Layout, TickNs, Boot, BootInverse;
    DetLog_BootSlotType Boots[DETLOG_BOOTS];
    DetLog_SlotType     Slots[DETLOG_SLOTS];
} DetLog_RamType;

extern volatile DetLog_RamType DetLog_Ram;

#ifdef DETLOG_LAB
void DetLog_Lab_Reset(void);   /* what the C start-up code does to this module's .bss on every boot */
extern void (*DetLog_Lab_AfterWrite)(void);   /* tests: called after every write to DetLog_Ram */
#endif

#endif /* DETLOG_H */
