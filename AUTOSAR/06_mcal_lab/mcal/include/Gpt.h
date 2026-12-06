/* Gpt.h - AUTOSAR R4.4 GPT driver (lab subset). Module ID 100. */
#ifndef GPT_H
#define GPT_H

#include "Std_Types.h"

#define GPT_MODULE_ID 100u
#define GPT_INSTANCE_ID 0u

/* service IDs (SWS GPT, R4.4) */
#define GPT_SID_INIT                 0x01u
#define GPT_SID_GET_TIME_ELAPSED     0x03u
#define GPT_SID_GET_TIME_REMAINING   0x04u
#define GPT_SID_START_TIMER          0x05u
#define GPT_SID_STOP_TIMER           0x06u
#define GPT_SID_ENABLE_NOTIFICATION  0x07u
#define GPT_SID_DISABLE_NOTIFICATION 0x08u

/* development errors */
#define GPT_E_UNINIT              0x0Au
#define GPT_E_BUSY                0x0Bu
#define GPT_E_ALREADY_INITIALIZED 0x0Du
#define GPT_E_INIT_FAILED         0x0Eu
#define GPT_E_PARAM_CHANNEL       0x14u
#define GPT_E_PARAM_VALUE         0x15u
#define GPT_E_PARAM_POINTER       0x16u

typedef uint8  Gpt_ChannelType;
typedef uint32 Gpt_ValueType;
typedef void (*Gpt_NotificationType)(void);

typedef enum {
    GPT_CH_MODE_CONTINUOUS = 0,
    GPT_CH_MODE_ONESHOT = 1
} Gpt_ChannelModeType;

typedef struct {
    Gpt_ChannelType      Channel;        /* = index in the channel table */
    uint8                HwChannel;      /* AURIX: 0 STM0_CMP0, 1 STM0_CMP1, 2 STM1_CMP0, 3 STM1_CMP1; SPC58: PIT channel 0..3 */
    Gpt_ChannelModeType  Mode;
    uint32               TickFrequency;  /* Hz, equals the timer clock */
    Gpt_ValueType        TickValueMax;
    Gpt_NotificationType Notification;   /* NULL_PTR if none configured */
} Gpt_ChannelConfigType;

typedef struct {
    const Gpt_ChannelConfigType *Channels;
    uint8                        ChannelCount;
} Gpt_ConfigType;

#include "Gpt_Cfg.h"   /* generated: GptConf_GptChannelConfiguration_<Name> symbols */

void          Gpt_Init(const Gpt_ConfigType *ConfigPtr);
void          Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value);
void          Gpt_StopTimer(Gpt_ChannelType Channel);
Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel);
Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel);
void          Gpt_EnableNotification(Gpt_ChannelType Channel);
void          Gpt_DisableNotification(Gpt_ChannelType Channel);

void Gpt_Lab_Reset(void);

#endif /* GPT_H */
