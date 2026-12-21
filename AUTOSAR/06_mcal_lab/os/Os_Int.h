/* Os_Int.h - between the kernel (Os.c) and its trace (Os_Trace.c); not for the application. */
#ifndef OS_INT_H
#define OS_INT_H

#include "Os.h"

/* the kernel, for the trace */
const Os_ConfigType *Os_Int_Config(void);
uint64 Os_Int_JobActivation(void);         /* activation time of the running task's job; Vmcu_Now() when no task runs */
void   Os_Int_SourceName(Irq_SourceType src, char *buf);   /* the lab name of an interrupt source (OsIsrLabSource); buf: 16 chars */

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

#endif /* OS_INT_H */
