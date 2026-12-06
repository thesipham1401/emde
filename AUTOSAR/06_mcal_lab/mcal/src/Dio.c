/* Dio.c - DIO driver, generic part. YOUR CODE (exercise step 2).
 * Checks the IDs against the generated lists in Dio_Lcfg.c (Dio_ConfiguredChannels,
 * Dio_ConfiguredPorts, Dio_ChannelGroups) and calls the Dio_Hw_* functions in <flavour>/Dio_Hw.c.
 * Report errors with Det_ReportError(DIO_MODULE_ID, DIO_INSTANCE_ID, <DIO_SID_...>, <DIO_E_...>).
 * Reference: SWS DIO Driver R4.4, chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"

Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID, return STD_LOW;
     * otherwise return Dio_Hw_ReadChannel(ChannelId) */
    (void)ChannelId;
    return STD_LOW;
}

void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID; otherwise Dio_Hw_WriteChannel */
    (void)ChannelId;
    (void)Level;
}

Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId)
{
    /* TODO step 2: unknown port -> DIO_E_PARAM_INVALID_PORT_ID, return 0; otherwise Dio_Hw_ReadPort */
    (void)PortId;
    return 0u;
}

void Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    /* TODO step 2: unknown port -> DIO_E_PARAM_INVALID_PORT_ID; otherwise write all 16 pins
     * (Dio_Hw_WritePortMasked with mask 0xFFFF) */
    (void)PortId;
    (void)Level;
}

Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr)
{
    /* TODO step 2: NULL_PTR or not one of &Dio_ChannelGroups[i] -> DIO_E_PARAM_INVALID_GROUP, return 0;
     * otherwise (port level & mask) >> offset */
    (void)ChannelGroupIdPtr;
    return 0u;
}

void Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level)
{
    /* TODO step 2: same check as Dio_ReadChannelGroup; then write (Level << offset) into the
     * pins of mask only (Dio_Hw_WritePortMasked) */
    (void)ChannelGroupIdPtr;
    (void)Level;
}

Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID, return STD_LOW;
     * otherwise return Dio_Hw_FlipChannel(ChannelId) (the level after the flip) */
    (void)ChannelId;
    return STD_LOW;
}
