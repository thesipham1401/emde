/* Mcal_Hw.h - lab-internal interface between the generic part of each driver (Port.c, Dio.c, ...)
 * and its chip-specific part (aurix/Port_Hw.c or spc58/Port_Hw.c, ...).
 * The generic part does parameter checks, DET reports and state; the Hw part touches registers.
 * Only the Hw part may include vmcu.h. */
#ifndef MCAL_HW_H
#define MCAL_HW_H

#include "Port.h"
#include "Dio.h"
#include "Mcu.h"
#include "Gpt.h"

/* ---- Port ---- */
void Port_Hw_InitPin(const Port_PinConfigType *pin);   /* output level first, then InitReg */
void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode);

/* ---- Dio ---- */
Dio_LevelType     Dio_Hw_ReadChannel(Dio_ChannelType ch);
void              Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level);
Dio_LevelType     Dio_Hw_FlipChannel(Dio_ChannelType ch);   /* returns the level read back after the flip */
Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port);
void              Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask);

/* ---- Mcu ---- */
void    Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs);
boolean Mcu_Hw_PllLocked(void);
void    Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs);   /* returns when the switch is complete */

/* ---- Gpt ---- */
void          Gpt_Hw_Init(const Gpt_ConfigType *cfg);   /* module on, interrupt routing, Irq_Install */
void          Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value);
void          Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch);
Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch);              /* ticks since the period started */
void          Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value);   /* ISR: ack, re-arm or stop */
void          Gpt_Lab_Isr(uint8 hwChannel);   /* generic part, called by the Hw part's ISRs */

#endif /* MCAL_HW_H */
