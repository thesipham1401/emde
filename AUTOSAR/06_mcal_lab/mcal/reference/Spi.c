/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u

static const Spi_ConfigType *s_cfg;
static Spi_AsyncModeType     s_mode;
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(SPI_MODULE_ID, SPI_INSTANCE_ID, sid, err);
}

static boolean check_init(uint8 sid)
{
    if (s_cfg == NULL_PTR) { report(sid, SPI_E_UNINIT); return FALSE; }
    return TRUE;
}

static boolean check_channel(uint8 sid, Spi_ChannelType ch, Spi_BufferType type)
{
    if (!check_init(sid)) return FALSE;
    if (ch >= s_cfg->ChannelCount || s_cfg->Channels[ch].BufferType != type) {
        report(sid, SPI_E_PARAM_CHANNEL);
        return FALSE;
    }
    return TRUE;
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Spi_Init(const Spi_ConfigType *ConfigPtr)
{
    uint16 i;
    if (s_cfg != NULL_PTR) { report(SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR) { report(SPI_SID_INIT, SPI_E_PARAM_POINTER); return; }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_mode = SPI_POLLING_MODE;
    Spi_Hw_Init(ConfigPtr);
    s_cfg = ConfigPtr;
}

Std_ReturnType Spi_DeInit(void)
{
    if (!check_init(SPI_SID_DEINIT)) return E_NOT_OK;
    if (Spi_GetStatus() == SPI_BUSY) return E_NOT_OK;
    Spi_Hw_DeInit();
    s_cfg = NULL_PTR;
    return E_OK;
}

Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    if (!check_channel(SPI_SID_WRITE_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPtr;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    if (!check_channel(SPI_SID_READ_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPointer;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length)
{
    if (!check_channel(SPI_SID_SETUP_EB, Channel, SPI_EB)) return E_NOT_OK;
    (void)SrcDataBufferPtr;
    (void)DesDataBufferPtr;
    (void)Length;
    return E_NOT_OK;   /* step 11 */
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_ASYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 12 */
}

Spi_StatusType Spi_GetStatus(void)
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return SPI_IDLE;
}

Spi_JobResultType Spi_GetJobResult(Spi_JobType Job)
{
    if (!check_init(SPI_SID_GET_JOB_RESULT)) return SPI_JOB_FAILED;
    if (Job >= s_cfg->JobCount) { report(SPI_SID_GET_JOB_RESULT, SPI_E_PARAM_JOB); return SPI_JOB_FAILED; }
    return s_jobResult[Job];
}

Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_GET_SEQUENCE_RESULT)) return SPI_SEQ_FAILED;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_GET_SEQUENCE_RESULT, SPI_E_PARAM_SEQ); return SPI_SEQ_FAILED; }
    return s_seqResult[Sequence];
}

Spi_StatusType Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit)
{
    if (!check_init(SPI_SID_GET_HW_UNIT_STATUS)) return SPI_UNINIT;
    if (HWUnit != 0u) { report(SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT); return SPI_UNINIT; }
    return SPI_IDLE;
}

void Spi_Cancel(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_CANCEL)) return;
    (void)Sequence;   /* step 12 */
}

Std_ReturnType Spi_SetAsyncMode(Spi_AsyncModeType Mode)
{
    if (!check_init(SPI_SID_SET_ASYNC_MODE)) return E_NOT_OK;
    if (Mode != SPI_POLLING_MODE) return E_NOT_OK;   /* lab: interrupt mode arrives with milestone 3 */
    s_mode = Mode;
    return E_OK;
}

void Spi_MainFunction_Handling(void)
{
    /* step 12 */
}
