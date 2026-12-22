/* Rte_Ea.c - the exclusive areas' mechanisms (integration lab, I2; see Rte_Ea.h). Provided. */
#include "Rte_Ea.h"

void Rte_Ea_Enter(uint8 Mechanism, ResourceType Res)
{
    if (Mechanism == RTE_EA_ALL_INTERRUPT_BLOCKING) SuspendAllInterrupts();
    else if (Mechanism == RTE_EA_OS_INTERRUPT_BLOCKING) SuspendOSInterrupts();
    else if (Mechanism == RTE_EA_OS_RESOURCE) (void)GetResource(Res);
}

void Rte_Ea_Exit(uint8 Mechanism, ResourceType Res)
{
    if (Mechanism == RTE_EA_ALL_INTERRUPT_BLOCKING) ResumeAllInterrupts();
    else if (Mechanism == RTE_EA_OS_INTERRUPT_BLOCKING) ResumeOSInterrupts();
    else if (Mechanism == RTE_EA_OS_RESOURCE) (void)ReleaseResource(Res);
}
