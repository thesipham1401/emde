/* Spi.h - AUTOSAR R4.4 SPI handler/driver (lab subset, level 2). Module ID 83. */
#ifndef SPI_H
#define SPI_H

#include "Std_Types.h"

#define SPI_MODULE_ID   83u
#define SPI_INSTANCE_ID 0u

/* service IDs (SWS SPI Handler/Driver, R4.4) */
#define SPI_SID_INIT                   0x00u
#define SPI_SID_DEINIT                 0x01u
#define SPI_SID_WRITE_IB               0x02u
#define SPI_SID_ASYNC_TRANSMIT         0x03u
#define SPI_SID_READ_IB                0x04u
#define SPI_SID_SETUP_EB               0x05u
#define SPI_SID_GET_STATUS             0x06u
#define SPI_SID_GET_JOB_RESULT         0x07u
#define SPI_SID_GET_SEQUENCE_RESULT    0x08u
#define SPI_SID_SYNC_TRANSMIT          0x0Au
#define SPI_SID_GET_HW_UNIT_STATUS     0x0Bu
#define SPI_SID_CANCEL                 0x0Cu
#define SPI_SID_SET_ASYNC_MODE         0x0Du
#define SPI_SID_MAIN_FUNCTION_HANDLING 0x10u

/* development errors */
#define SPI_E_PARAM_CHANNEL       0x0Au
#define SPI_E_PARAM_JOB           0x0Bu
#define SPI_E_PARAM_SEQ           0x0Cu
#define SPI_E_PARAM_LENGTH        0x0Du
#define SPI_E_PARAM_UNIT          0x0Eu
#define SPI_E_PARAM_POINTER       0x10u
#define SPI_E_UNINIT              0x1Au
#define SPI_E_SEQ_PENDING         0x2Au
#define SPI_E_SEQ_IN_PROCESS      0x3Au
#define SPI_E_ALREADY_INITIALIZED 0x4Au
/* runtime error. Lab stand-in: AUTOSAR reports SPI_E_HARDWARE_ERROR to the Dem as an extended production error and has no Det
 * code for it; the lab has no Dem, so the reference uses Det_ReportRuntimeError and the invented value 0x5A. */
#define SPI_E_HARDWARE_ERROR      0x5Au   /* a frame was not done in time (lab extension, step 16) */

typedef uint8  Spi_ChannelType;
typedef uint16 Spi_JobType;
typedef uint8  Spi_SequenceType;
typedef uint8  Spi_HWUnitType;
typedef uint16 Spi_NumberOfDataType;
/* lab: one buffer element per frame, frames up to 32 bits. The SWS uses uint8 and leaves wider
 * frames to the implementation (real drivers pack them into 2 or 4 bytes). */
typedef uint32 Spi_DataBufferType;
typedef void (*Spi_NotificationType)(void);

typedef enum { SPI_UNINIT = 0, SPI_IDLE = 1, SPI_BUSY = 2 } Spi_StatusType;
typedef enum { SPI_JOB_OK = 0, SPI_JOB_PENDING = 1, SPI_JOB_FAILED = 2, SPI_JOB_QUEUED = 3 } Spi_JobResultType;
typedef enum { SPI_SEQ_OK = 0, SPI_SEQ_PENDING = 1, SPI_SEQ_FAILED = 2, SPI_SEQ_CANCELED = 3 } Spi_SeqResultType;
typedef enum { SPI_POLLING_MODE = 0, SPI_INTERRUPT_MODE = 1 } Spi_AsyncModeType;
typedef enum { SPI_IB = 0, SPI_EB = 1 } Spi_BufferType;

/* SpiExternalDevice: how the unit talks to one chip. The generator turns SpiBaudrate and the
 * CS times into the unit's prescaler fields (HwTiming, HwDelays); the driver adds the frame format. */
typedef struct {
    uint8   CsId;           /* SpiCsIdentifier: chip-select line 0..15 (BACON.CS is 4 bits, the unit's settings are ECON[CsId & 7]) */
    boolean CsEnabled;      /* SpiEnableCs: the unit drives the CS line */
    boolean CsActiveHigh;   /* SpiCsPolarity HIGH */
    uint8   Cpol;           /* SpiShiftClockIdleLevel: 1 = SCLK idles high */
    uint8   Cpha;           /* SpiDataShiftEdge: LEADING = shift on the leading edge, sample on the trailing (CPHA 1) */
    uint32  BaudrateHz;     /* the baud rate the prescalers give (not above SpiBaudrate) */
    uint32  HwTiming;       /* ECON baud fields (Q A B C) */
    uint32  HwDelays;       /* BACON LEAD TRAIL IDLE fields */
} Spi_ExternalDeviceConfigType;

typedef struct {
    Spi_BufferType       BufferType;    /* SpiChannelType IB or EB */
    uint8                DataWidth;     /* SpiDataWidth: bits per frame, 2..32 */
    boolean              LsbFirst;      /* SpiTransferStart LSB */
    Spi_DataBufferType   DefaultData;   /* SpiDefaultData: sent when there is no TX data */
    Spi_NumberOfDataType Length;        /* IB: SpiIbNBuffers; EB: SpiEbMaxLength */
    uint16               IbOffset;      /* IB: first element of the channel's buffers in the driver's IB pool */
} Spi_ChannelConfigType;

typedef struct {
    uint8                  Priority;       /* SpiJobPriority 0 (lowest) .. 3 */
    uint8                  Device;         /* index in the external device table */
    const Spi_ChannelType *Channels;       /* SpiChannelAssignment, in transmission order */
    uint8                  ChannelCount;
    Spi_NotificationType   EndNotification;   /* NULL_PTR if none */
} Spi_JobConfigType;

typedef struct {
    boolean              Interruptible;   /* SpiInterruptibleSequence */
    const Spi_JobType   *Jobs;            /* SpiJobAssignment, in order */
    uint8                JobCount;
    Spi_NotificationType EndNotification;   /* NULL_PTR if none */
} Spi_SequenceConfigType;

typedef struct {
    const Spi_ChannelConfigType        *Channels;
    Spi_ChannelType                     ChannelCount;
    const Spi_JobConfigType            *Jobs;
    Spi_JobType                         JobCount;
    const Spi_SequenceConfigType       *Sequences;
    Spi_SequenceType                    SequenceCount;
    const Spi_ExternalDeviceConfigType *Devices;
    uint8                               DeviceCount;
    uint8                               MisoSelect;   /* lab SpiLabMisoSelect: PISEL.MRIS */
    uint8                               TimeQuantum;  /* GLOBALCON.TQ (shared by all devices) */
    uint8                               Module;       /* lab SpiLabModule: n of QSPIn */
    uint8                               IrqPriority;  /* lab SpiLabIrqPriority: SRPN of the unit's RX request (1..255) */
    boolean                             DmaEnable;     /* lab SpiLabDmaEnable: interrupt mode runs jobs by DMA */
    uint8                               DmaTxChannel;  /* lab SpiLabDmaTxChannel: 0..15 */
    uint8                               DmaRxChannel;  /* lab SpiLabDmaRxChannel: 0..15, not DmaTxChannel */
} Spi_ConfigType;

#define SPI_LAB_IB_POOL 64u   /* IB buffer elements of all channels together */

#include "Spi_Cfg.h"   /* generated: SpiConf_<Container>_<Name> symbols and Spi_Config */

void           Spi_Init(const Spi_ConfigType *ConfigPtr);
Std_ReturnType Spi_DeInit(void);
Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr);
Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer);
Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length);
Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence);
Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence);
Spi_StatusType    Spi_GetStatus(void);
Spi_JobResultType Spi_GetJobResult(Spi_JobType Job);
Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence);
Spi_StatusType    Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit);
void              Spi_Cancel(Spi_SequenceType Sequence);
Std_ReturnType    Spi_SetAsyncMode(Spi_AsyncModeType Mode);
void              Spi_MainFunction_Handling(void);

void Spi_Lab_Reset(void);

#endif /* SPI_H */
