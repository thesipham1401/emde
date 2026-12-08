/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c.
 *
 * The engine moves one frame at a time: Spi_Hw_StartFrame puts it on the unit, Spi_Hw_FrameDone
 * reports when its reply is in. Spi_SyncTransmit waits for each frame. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_CHANNELS  16u
#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u
#define SPI_LAB_SYNC_POLLS    100000u   /* a frame that is not done after this many polls failed (about 1 ms) */
#define NONE                  0xFFu

typedef struct {
    const Spi_DataBufferType *src;   /* NULL_PTR: send the default data */
    Spi_DataBufferType       *dst;   /* NULL_PTR: drop the received data */
    Spi_NumberOfDataType      len;
} Spi_EbType;

/* the transmission in progress: one job of one sequence, one frame at a time */
typedef struct {
    uint8                seq;        /* NONE when no job is in transmission */
    Spi_JobType          job;
    uint8                chPos;      /* position in the job's channel list */
    Spi_NumberOfDataType frame;      /* frame index in that channel */
} Spi_CurrentType;

static const Spi_ConfigType *s_cfg;
static Spi_AsyncModeType     s_mode;
static Spi_DataBufferType    s_ibTx[SPI_LAB_IB_POOL];
static Spi_DataBufferType    s_ibRx[SPI_LAB_IB_POOL];
static Spi_EbType            s_eb[SPI_LAB_MAX_CHANNELS];
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];
static Spi_CurrentType       s_cur;
static boolean               s_sync;                                 /* Spi_SyncTransmit is running */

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

/* ---------------------------------------------------------------- frames of a channel */
static Spi_NumberOfDataType channel_length(Spi_ChannelType ch)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    return c->BufferType == SPI_IB ? c->Length : s_eb[ch].len;
}

static Spi_DataBufferType tx_data(Spi_ChannelType ch, Spi_NumberOfDataType i)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    if (c->BufferType == SPI_IB) return s_ibTx[c->IbOffset + i];
    return s_eb[ch].src != NULL_PTR ? s_eb[ch].src[i] : c->DefaultData;
}

static void rx_data(Spi_ChannelType ch, Spi_NumberOfDataType i, Spi_DataBufferType v)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    if (c->BufferType == SPI_IB) s_ibRx[c->IbOffset + i] = v;
    else if (s_eb[ch].dst != NULL_PTR) s_eb[ch].dst[i] = v;
}

/* moves s_cur to the next frame that exists (skips empty EB channels); FALSE at the end of the job */
static boolean seek_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    while (s_cur.chPos < job->ChannelCount) {
        if (s_cur.frame < channel_length(job->Channels[s_cur.chPos])) return TRUE;
        s_cur.chPos++;
        s_cur.frame = 0u;
    }
    return FALSE;
}

/* TRUE if the frame at s_cur is the last frame of its job: CS rises after it */
static boolean last_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    uint8 p;
    if (s_cur.frame + 1u < channel_length(job->Channels[s_cur.chPos])) return FALSE;
    for (p = (uint8)(s_cur.chPos + 1u); p < job->ChannelCount; p++) {
        if (channel_length(job->Channels[p]) > 0u) return FALSE;
    }
    return TRUE;
}

static void start_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    Spi_ChannelType ch = job->Channels[s_cur.chPos];
    Spi_Hw_StartFrame(&s_cfg->Devices[job->Device], &s_cfg->Channels[ch], tx_data(ch, s_cur.frame), last_frame());
}

/* stores the reply of the frame in flight and moves on; TRUE if the job has more frames */
static boolean finish_frame(Spi_DataBufferType rx)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    rx_data(job->Channels[s_cur.chPos], s_cur.frame, rx);
    s_cur.frame++;
    return seek_frame();
}

static void begin_job(uint8 seq, Spi_JobType job)
{
    s_cur.seq = seq;
    s_cur.job = job;
    s_cur.chPos = 0u;
    s_cur.frame = 0u;
    s_jobResult[job] = SPI_JOB_PENDING;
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
    for (i = 0u; i < ConfigPtr->ChannelCount && i < SPI_LAB_MAX_CHANNELS; i++) {
        const Spi_ChannelConfigType *c = &ConfigPtr->Channels[i];
        Spi_NumberOfDataType k;
        if (c->BufferType == SPI_IB) {
            for (k = 0u; k < c->Length; k++) {
                s_ibTx[c->IbOffset + k] = c->DefaultData;
                s_ibRx[c->IbOffset + k] = 0u;
            }
        }
        s_eb[i].src = NULL_PTR;
        s_eb[i].dst = NULL_PTR;
        s_eb[i].len = 0u;
    }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_cur.seq = NONE;
    s_sync = FALSE;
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
    const Spi_ChannelConfigType *c;
    Spi_NumberOfDataType k;
    if (!check_channel(SPI_SID_WRITE_IB, Channel, SPI_IB)) return E_NOT_OK;
    c = &s_cfg->Channels[Channel];
    for (k = 0u; k < c->Length; k++) {
        s_ibTx[c->IbOffset + k] = DataBufferPtr != NULL_PTR ? DataBufferPtr[k] : c->DefaultData;
    }
    return E_OK;
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    const Spi_ChannelConfigType *c;
    Spi_NumberOfDataType k;
    if (!check_channel(SPI_SID_READ_IB, Channel, SPI_IB)) return E_NOT_OK;
    if (DataBufferPointer == NULL_PTR) { report(SPI_SID_READ_IB, SPI_E_PARAM_POINTER); return E_NOT_OK; }
    c = &s_cfg->Channels[Channel];
    for (k = 0u; k < c->Length; k++) DataBufferPointer[k] = s_ibRx[c->IbOffset + k];
    return E_OK;
}

Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length)
{
    if (!check_channel(SPI_SID_SETUP_EB, Channel, SPI_EB)) return E_NOT_OK;
    if (Length == 0u || Length > s_cfg->Channels[Channel].Length) { report(SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH); return E_NOT_OK; }
    s_eb[Channel].src = SrcDataBufferPtr;
    s_eb[Channel].dst = DesDataBufferPtr;
    s_eb[Channel].len = Length;
    return E_OK;
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    const Spi_SequenceConfigType *sq;
    uint8 j;
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    if (s_sync) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    s_sync = TRUE;
    s_seqResult[Sequence] = SPI_SEQ_PENDING;
    for (j = 0u; j < sq->JobCount; j++) {
        begin_job(Sequence, sq->Jobs[j]);
        while (seek_frame()) {
            Spi_DataBufferType rx = 0u;
            uint32 polls = 0u;
            start_frame();
            while (!Spi_Hw_FrameDone(&rx) && polls < SPI_LAB_SYNC_POLLS) polls++;
            if (polls >= SPI_LAB_SYNC_POLLS) {   /* the unit never finished the frame */
                s_jobResult[sq->Jobs[j]] = SPI_JOB_FAILED;
                s_seqResult[Sequence] = SPI_SEQ_FAILED;
                s_cur.seq = NONE;
                s_sync = FALSE;
                return E_NOT_OK;
            }
            (void)finish_frame(rx);
        }
        s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;
    }
    s_seqResult[Sequence] = SPI_SEQ_OK;
    s_cur.seq = NONE;
    s_sync = FALSE;
    return E_OK;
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
    return s_sync ? SPI_BUSY : SPI_IDLE;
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
    return (s_sync || s_cur.seq != NONE) ? SPI_BUSY : SPI_IDLE;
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
