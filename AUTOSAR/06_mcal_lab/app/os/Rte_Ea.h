/* Rte_Ea.h - the exclusive areas of the application on the OS (integration lab, I2): the lab's stand-in for the RTE's
 * Rte_Enter_<area>/Rte_Exit_<area>. Provided: the runnables call Rte_Enter(EA_x) and Rte_Exit(EA_x) around their shared data;
 * what that does is the integrator's choice, RteExclusiveAreaImplMechanism of the area's RteExclusiveAreaImplementation in the Rte
 * module of config/aurix/Mcal.arxml (the generator writes os/Rte_Ea_Cfg.h):
 *
 *   ALL_INTERRUPT_BLOCKING          SuspendAllInterrupts / ResumeAllInterrupts: nothing interrupts, not even the OS tick
 *   OS_INTERRUPT_BLOCKING           SuspendOSInterrupts / ResumeOSInterrupts: no category 2 ISR (in I2: every ISR)
 *   OS_RESOURCE                     GetResource / ReleaseResource of RteExclusiveAreaOsResourceRef: the caller runs at the
 *                                   resource's ceiling; every task and ISR that enters the area must reference the resource
 *                                   (OsTaskResourceRef, OsIsrResourceRef)
 *   COOPERATIVE_RUNNABLE_PLACEMENT  nothing: right only when no accessor can preempt another (the default of an area without an
 *                                   RteExclusiveAreaImplementation)
 *
 * The areas: EA_DiagData (RE_Diag_100ms writes the record, RE_Ctrl_5ms reads it) and EA_Sample (the Gpt 10 ms interrupt writes the
 * sample, RE_Ctrl_5ms reads it). */
#ifndef RTE_EA_H
#define RTE_EA_H

#include "Os.h"

#define RTE_EA_COOPERATIVE_RUNNABLE_PLACEMENT 0u
#define RTE_EA_ALL_INTERRUPT_BLOCKING         1u
#define RTE_EA_OS_INTERRUPT_BLOCKING          2u
#define RTE_EA_OS_RESOURCE                    3u

#include "Rte_Ea_Cfg.h"

void Rte_Ea_Enter(uint8 Mechanism, ResourceType Res);
void Rte_Ea_Exit(uint8 Mechanism, ResourceType Res);
#define Rte_Enter(ea) Rte_Ea_Enter(RTE_EA_MECH_##ea, RTE_EA_RES_##ea)
#define Rte_Exit(ea)  Rte_Ea_Exit(RTE_EA_MECH_##ea, RTE_EA_RES_##ea)

#endif /* RTE_EA_H */
