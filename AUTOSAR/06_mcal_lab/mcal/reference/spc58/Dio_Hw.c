/* spc58/Dio_Hw.c - DIO driver, SPC58 part (reference).
 * SIUL2 has one GPDO/GPDI byte per pin, so single-pin writes are atomic by design.
 * GPDI reads the pad only when MSCR.IBE = 1; the generator sets IBE on every DIO pin. */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    return (Dio_LevelType)(VMCU_READ8(SIUL2->GPDI[ch]) & 1u);
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    VMCU_WRITE8(SIUL2->GPDO[ch], level == STD_HIGH ? 1u : 0u);
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    VMCU_WRITE8(SIUL2->GPDO[ch], (VMCU_READ8(SIUL2->GPDO[ch]) & 1u) ^ 1u);
    return (Dio_LevelType)(VMCU_READ8(SIUL2->GPDI[ch]) & 1u);
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    Dio_PortLevelType v = 0u;
    uint8 i;
    for (i = 0u; i < 16u; i++) {
        if (VMCU_READ8(SIUL2->GPDI[port * 16u + i]) & 1u) v |= (Dio_PortLevelType)(1u << i);
    }
    return v;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    uint8 i;
    for (i = 0u; i < 16u; i++) {
        if (mask & (1u << i)) VMCU_WRITE8(SIUL2->GPDO[port * 16u + i], (level >> i) & 1u);
    }
}
