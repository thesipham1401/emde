/* Dio.c - DIO driver, generic part (reference). Registers are touched only in <flavour>/Dio_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(DIO_MODULE_ID, DIO_INSTANCE_ID, sid, err);
}

static boolean channel_ok(Dio_ChannelType ch)
{
    uint16 i;
    for (i = 0u; i < Dio_ConfiguredChannelCount; i++) if (Dio_ConfiguredChannels[i] == ch) return TRUE;
    return FALSE;
}

static boolean port_ok(Dio_PortType port)
{
    uint8 i;
    for (i = 0u; i < Dio_ConfiguredPortCount; i++) if (Dio_ConfiguredPorts[i] == port) return TRUE;
    return FALSE;
}

static boolean group_ok(const Dio_ChannelGroupType *g)
{
    uint8 i;
    if (g == NULL_PTR) return FALSE;
    for (i = 0u; i < Dio_ChannelGroupCount; i++) if (&Dio_ChannelGroups[i] == g) return TRUE;
    return FALSE;
}

Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_READ_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return STD_LOW; }
    return Dio_Hw_ReadChannel(ChannelId);
}

void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_WRITE_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return; }
    Dio_Hw_WriteChannel(ChannelId, Level == STD_HIGH ? STD_HIGH : STD_LOW);
}

Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId)
{
    if (!port_ok(PortId)) { report(DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID); return 0u; }
    return Dio_Hw_ReadPort(PortId);
}

void Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    if (!port_ok(PortId)) { report(DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID); return; }
    Dio_Hw_WritePortMasked(PortId, Level, 0xFFFFu);
}

Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr)
{
    if (!group_ok(ChannelGroupIdPtr)) { report(DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP); return 0u; }
    return (Dio_PortLevelType)((Dio_Hw_ReadPort(ChannelGroupIdPtr->port) & ChannelGroupIdPtr->mask) >> ChannelGroupIdPtr->offset);
}

void Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level)
{
    if (!group_ok(ChannelGroupIdPtr)) { report(DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP); return; }
    Dio_Hw_WritePortMasked(ChannelGroupIdPtr->port, (Dio_PortLevelType)(Level << ChannelGroupIdPtr->offset),
                           ChannelGroupIdPtr->mask);
}

Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_FLIP_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return STD_LOW; }
    return Dio_Hw_FlipChannel(ChannelId);
}
