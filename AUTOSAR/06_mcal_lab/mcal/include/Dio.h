/* Dio.h - AUTOSAR R4.4 DIO driver (lab subset). Module ID 120. */
#ifndef DIO_H
#define DIO_H

#include "Std_Types.h"

#define DIO_MODULE_ID 120u
#define DIO_INSTANCE_ID 0u

/* service IDs (SWS DIO, R4.4) */
#define DIO_SID_READ_CHANNEL        0x00u
#define DIO_SID_WRITE_CHANNEL       0x01u
#define DIO_SID_READ_PORT           0x02u
#define DIO_SID_WRITE_PORT          0x03u
#define DIO_SID_READ_CHANNEL_GROUP  0x04u
#define DIO_SID_WRITE_CHANNEL_GROUP 0x05u
#define DIO_SID_FLIP_CHANNEL        0x11u

/* development errors */
#define DIO_E_PARAM_INVALID_CHANNEL_ID 0x0Au
#define DIO_E_PARAM_INVALID_PORT_ID    0x14u
#define DIO_E_PARAM_INVALID_GROUP      0x1Fu
#define DIO_E_PARAM_POINTER            0x20u

typedef uint16 Dio_ChannelType;     /* lab: hardware pin ID, port * 16 + pin */
typedef uint8  Dio_PortType;        /* AURIX: port number (0, 2, 10 ... 33); SPC58: 0 = PA ... 7 = PH */
typedef uint8  Dio_LevelType;       /* STD_LOW / STD_HIGH */
typedef uint16 Dio_PortLevelType;   /* 16 pins per port */

typedef struct {
    Dio_PortLevelType mask;
    uint8             offset;
    Dio_PortType      port;
} Dio_ChannelGroupType;

#include "Dio_Cfg.h"   /* generated: DioConf_* symbols */

/* generated in Dio_Lcfg.c: the configured channels, ports and groups (used for DET checks) */
extern const Dio_ChannelType      Dio_ConfiguredChannels[];
extern const uint16               Dio_ConfiguredChannelCount;
extern const Dio_PortType         Dio_ConfiguredPorts[];
extern const uint8                Dio_ConfiguredPortCount;
extern const Dio_ChannelGroupType Dio_ChannelGroups[];
extern const uint8                Dio_ChannelGroupCount;

Dio_LevelType     Dio_ReadChannel(Dio_ChannelType ChannelId);
void              Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level);
Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId);
void              Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level);
Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr);
void              Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level);
Dio_LevelType     Dio_FlipChannel(Dio_ChannelType ChannelId);

#endif /* DIO_H */
