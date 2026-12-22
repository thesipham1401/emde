/* Os_Int.h - between the kernel (Os.c) and its trace (Os_Trace.c); not for the application. */
#ifndef OS_INT_H
#define OS_INT_H

#include "Os.h"

/* a context, as the trace and the race detector name it: a task ID, or OS_CTX_ISR + the ISR's meta ID (0 the counter's ISR,
 * 1 + i OsIsr i); -1 idle */
#define OS_CTX_ISR 1000

/* the kernel, for the trace */
const Os_ConfigType *Os_Int_Config(void);
uint64 Os_Int_JobActivation(void);         /* activation time of the running task's job; Vmcu_Now() when no task runs */
void   Os_Int_SourceName(Irq_SourceType src, char *buf);   /* the lab name of an interrupt source (OsIsrLabSource); buf: 16 chars */
int    Os_Int_Context(void);               /* the running context, -1 idle */
const char *Os_Int_ContextName(int ctx);
int    Os_Int_CouldPreempt(int ctx);       /* could context ctx preempt the running one now (priorities, locks, preemptability)? */
uint8  Os_Int_LockCount(void);             /* resources + RES_SCHEDULER + the two interrupt locks */
const char *Os_Int_LockName(uint8 lock);

/* the trace, for the kernel: every context switch goes through here (time accounting, events, statistics) */
void Os_Trace_Start(void);                 /* StartOS: statistics from zero, osMeta event */
void Os_Trace_Reset(void);                 /* Os_Lab_Reset: forget everything, the declared runnables included */
void Os_Trace_TaskActivated(TaskType t);
void Os_Trace_TaskLost(TaskType t);
void Os_Trace_TaskStart(TaskType t);       /* on top of the running task (which is then preempted), or from idle */
void Os_Trace_TaskEnd(TaskType t, uint64 activationNs);   /* the job ended; the task below, if any, resumes */
void Os_Trace_IsrEnter(int metaId);        /* metaId 0: the counter's ISR, 1 + i: OsIsr i */
void Os_Trace_IsrLeave(void);
void Os_Trace_Final(void);                 /* StartOS returns: close the open time, last osStats */
void Os_Trace_Lock(uint8 lock, int get);   /* a lock taken (get 1) or given back (get 0): hold times, lock events */
void Os_Race_Reset(void);                  /* Os_Lab_Reset: forget the declared data */
void Os_Race_Start(void);                  /* StartOS: counts from zero */
void Os_Race_Meta(void);                   /* the data part of osMeta (Os_Trace.c's builder) */
void Os_Race_Stats(void);                  /* the data part of osStats */
uint32 Os_Int_IsrStackPeak(int metaId);    /* I3: the most an ISR used of the interrupt stack itself (0: the counter's) */
void Os_Race_FrameEnd(int ctx);          /* I3: a frame ended; its open accesses close */
void Os_Trace_Put(const char *fmt, ...);   /* Os_Trace.c's builder of the long events, for Os_Race.c */

#endif /* OS_INT_H */
