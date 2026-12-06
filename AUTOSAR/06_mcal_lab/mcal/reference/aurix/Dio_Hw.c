/* aurix/Dio_Hw.c - DIO driver, AURIX part (reference).
 * Writes use Pn_OMR: one atomic write per change, no read-modify-write of Pn_OUT
 * (an interrupt between the read and the write would lose another pin's change). */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    return (Dio_LevelType)((VMCU_READ32(port->IN) >> VMCU_PIN_INDEX(ch)) & 1u);
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    uint8 idx = VMCU_PIN_INDEX(ch);
    VMCU_WRITE32(port->OMR, level == STD_HIGH ? PORT_OMR_PS(idx) : PORT_OMR_PCL(idx));
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    uint8 idx = VMCU_PIN_INDEX(ch);
    VMCU_WRITE32(port->OMR, PORT_OMR_PS(idx) | PORT_OMR_PCL(idx));   /* both bits set: toggle */
    return (Dio_LevelType)((VMCU_READ32(port->IN) >> idx) & 1u);
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType portId)
{
    return (Dio_PortLevelType)(VMCU_READ32(Vmcu_AurixPort(portId)->IN) & 0xFFFFu);
}

void Dio_Hw_WritePortMasked(Dio_PortType portId, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    uint32 set = (uint32)(level & mask), clr = (uint32)(~level & mask);
    VMCU_WRITE32(Vmcu_AurixPort(portId)->OMR, set | (clr << 16));
}
