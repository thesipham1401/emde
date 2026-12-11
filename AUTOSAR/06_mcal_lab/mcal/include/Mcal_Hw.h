/* Mcal_Hw.h - lab-internal interface between the generic part of each driver (Port.c, Dio.c, ...)
 * and its chip-specific part (aurix/Port_Hw.c or spc58/Port_Hw.c, ...; Spi has an AURIX part only).
 * The generic part does parameter checks, DET reports and state; the Hw part touches registers.
 * Only the Hw part may include vmcu.h. */
#ifndef MCAL_HW_H
#define MCAL_HW_H

#include "Port.h"
#include "Dio.h"
#include "Mcu.h"
#include "Gpt.h"
#ifdef VMCU_AURIX   /* SPC58 has no SPI driver (R3b-2) */
#include "Spi.h"
#endif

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

#ifdef VMCU_AURIX
/* ---- Spi ---- */
void    Spi_Hw_Init(const Spi_ConfigType *cfg);   /* unit on as master, MISO input select, CS outputs, per-device timing */
void    Spi_Hw_DeInit(void);                      /* unit off, registers as after reset */
/* puts one frame of channel ch on the unit for device dev; last = the last frame of the job (CS rises after it) */
void    Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                          Spi_DataBufferType data, boolean last);
boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx);   /* TRUE once the frame's reply is in *rx; FALSE while it runs */
void    Spi_Hw_SetInterruptMode(boolean on);   /* on: RX request enabled at the configured priority to CPU0 and the
                                                  ISR installed; off: the RX request disabled */
void    Spi_Lab_FrameIrq(void);                /* generic part, called by Spi_Hw's RX ISR when a frame's reply is in */
#define SPI_LAB_DMA_MAX_FRAMES 64u   /* frames one job may have in DMA mode (the staging tables' size) */
void    Spi_Hw_SetDmaMode(boolean on);   /* on: the module's TX and RX requests routed to the configured DMA channels,
                                            the RX channel's end interrupt to CPU0 at IrqPriority, ISR installed;
                                            off: all of it disabled */
void    Spi_Hw_DmaBegin(void);           /* start staging a job: no frames */
void    Spi_Hw_DmaAddFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                           Spi_DataBufferType data, boolean last);   /* append one {BACON, data} pair */
void    Spi_Hw_DmaStart(void);           /* program both channels for the staged frames, clear stale requests,
                                            enable them and kick the first pair */
Spi_DataBufferType Spi_Hw_DmaRx(uint16 i);   /* frame i's reply, valid after the job end */
void    Spi_Hw_DmaAbort(void);           /* both channels' hardware requests off (a failed job) */
void    Spi_Lab_JobDmaDone(void);        /* generic part, called by Spi_Hw's DMA ISR at the job end */
#endif

#endif /* MCAL_HW_H */
