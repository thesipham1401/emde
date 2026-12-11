/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c.
 *
 * The engine moves one frame at a time: Spi_Hw_StartFrame puts it on the unit, Spi_Hw_FrameDone
 * reports when its reply is in. Spi_SyncTransmit waits for each frame; in asynchronous polling mode
 * Spi_MainFunction_Handling advances the transmission by one frame per call; in interrupt mode the
 * unit's RX interrupt does it (Spi_Lab_FrameIrq) and Spi_MainFunction_Handling only supervises.
 * DMA mode (interrupt mode with SpiLabDmaEnable): a whole job is staged and handed to two DMA channels; the one interrupt
 * at the job's end (Spi_Lab_JobDmaDone) stores the replies and ends the job. Spi_SyncTransmit stays CPU-driven.
 * Lab extension, both asynchronous modes: a frame that is not done within max(1 ms, 10 x its duration)
 * (in DMA mode: a job not done within max(1 ms, 10 x the sum of its frames' durations)) fails its job and sequence and
 * is reported with Det_ReportRuntimeError. */
#include "Mcal_Hw.h"
#include "Det.h"
#include "vmcu.h"   /* lab: only for Vmcu_Now, the time source of the hang timeout (a real driver reads a timer) */

/* the generator (tools/gen_config.py SPI_MAX_TABLE) refuses configurations above these */
#define SPI_LAB_MAX_CHANNELS  16u
#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u
#define SPI_LAB_SYNC_POLLS    100000u   /* a frame that is not done after this many polls failed (about 1 ms) */
#define NONE                  0xFFu
#define SPI_LAB_MIN_TIMEOUT_NS 1000000ull   /* the hang timeout is at least 1 ms */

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
static uint8                 s_seqNext[SPI_LAB_MAX_SEQUENCES];      /* next job position of a pending sequence */
static boolean               s_seqCancel[SPI_LAB_MAX_SEQUENCES];
static uint8                 s_queue[SPI_LAB_MAX_SEQUENCES];        /* pending sequences, in the order they were started */
static uint8                 s_queueCount;
static Spi_CurrentType       s_cur;
static boolean               s_advancing;                            /* the engine is running end notifications: Spi_AsyncTransmit must not start a job */
static boolean               s_dma;                                  /* interrupt mode runs jobs by DMA */
static boolean               s_sync;                                 /* Spi_SyncTransmit is running */
static uint64                s_frameStart;                           /* Vmcu_Now when the frame in flight was started */
static uint64                s_frameTimeout;                         /* ns after which that frame has hung */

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

/* DMA mode: stage every frame of the job at s_cur and start the channels */
static void start_job_dma(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    const Spi_ExternalDeviceConfigType *dev = &s_cfg->Devices[job->Device];
    uint16 total = 0u, n = 0u;
    uint64 ns = 0u;
    uint8 p;
    Spi_NumberOfDataType k;
    for (p = 0u; p < job->ChannelCount; p++) total = (uint16)(total + channel_length(job->Channels[p]));
    Spi_Hw_DmaBegin();
    for (p = 0u; p < job->ChannelCount; p++) {
        Spi_ChannelType ch = job->Channels[p];
        for (k = 0u; k < channel_length(ch); k++) {
            n++;
            Spi_Hw_DmaAddFrame(dev, &s_cfg->Channels[ch], tx_data(ch, k), n == total);
            ns += ((uint64)s_cfg->Channels[ch].DataWidth * 1000000000ull + dev->BaudrateHz - 1u) / dev->BaudrateHz;
        }
    }
    s_frameTimeout = 10ull * ns > SPI_LAB_MIN_TIMEOUT_NS ? 10ull * ns : SPI_LAB_MIN_TIMEOUT_NS;
    s_frameStart = Vmcu_Now();
    Spi_Hw_DmaStart();
}

static void start_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    Spi_ChannelType ch = job->Channels[s_cur.chPos];
    const Spi_ExternalDeviceConfigType *dev = &s_cfg->Devices[job->Device];
    uint64 frameNs = ((uint64)s_cfg->Channels[ch].DataWidth * 1000000000ull + dev->BaudrateHz - 1u) / dev->BaudrateHz;
    s_frameTimeout = 10ull * frameNs > SPI_LAB_MIN_TIMEOUT_NS ? 10ull * frameNs : SPI_LAB_MIN_TIMEOUT_NS;
    s_frameStart = Vmcu_Now();
    Spi_Hw_StartFrame(dev, &s_cfg->Channels[ch], tx_data(ch, s_cur.frame), last_frame());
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

/* ---------------------------------------------------------------- asynchronous queue */
static boolean seq_pending(uint8 seq)
{
    uint8 i;
    for (i = 0u; i < s_queueCount; i++) if (s_queue[i] == seq) return TRUE;
    return FALSE;
}

static void dequeue(uint8 seq)
{
    uint8 i, j = 0u;
    for (i = 0u; i < s_queueCount; i++) if (s_queue[i] != seq) s_queue[j++] = s_queue[i];
    s_queueCount = j;
}

/* the job that gets the unit next: a started non-interruptible sequence keeps it; otherwise the
 * highest job priority among the next jobs of the pending sequences, the earliest started on a tie */
static uint8 pick_sequence(uint8 last)
{
    uint8 i, best = NONE;
    if (last != NONE && seq_pending(last) && !s_cfg->Sequences[last].Interruptible) return last;
    for (i = 0u; i < s_queueCount; i++) {
        uint8 q = s_queue[i];
        const Spi_SequenceConfigType *sq = &s_cfg->Sequences[q];
        if (best == NONE || s_cfg->Jobs[sq->Jobs[s_seqNext[q]]].Priority >
                            s_cfg->Jobs[s_cfg->Sequences[best].Jobs[s_seqNext[best]]].Priority) {
            best = q;
        }
    }
    return best;
}

/* job end in asynchronous mode: results, notifications, next job of the sequence */
static void end_async_job(void)
{
    uint8 seq = s_cur.seq;
    const Spi_SequenceConfigType *sq = &s_cfg->Sequences[seq];
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    s_jobResult[s_cur.job] = SPI_JOB_OK;
    s_cur.seq = NONE;
    if (job->EndNotification != NULL_PTR) job->EndNotification();
    s_seqNext[seq]++;
    if (s_seqCancel[seq]) {
        uint8 j;
        for (j = s_seqNext[seq]; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;   /* never sent */
        s_seqResult[seq] = SPI_SEQ_CANCELED;
        dequeue(seq);
    } else if (s_seqNext[seq] >= sq->JobCount) {
        s_seqResult[seq] = SPI_SEQ_OK;
        dequeue(seq);
        if (sq->EndNotification != NULL_PTR) sq->EndNotification();
    }
}

/* starts the next queued job; returns once its first frame is on the unit (or the job was empty) */
static void start_next_job(uint8 last)
{
    boolean was = s_advancing;
    s_advancing = TRUE;   /* a notification that calls Spi_AsyncTransmit only queues; the loop below picks it up */
    while (s_queueCount > 0u) {
        uint8 seq = pick_sequence(last);
        begin_job(seq, s_cfg->Sequences[seq].Jobs[s_seqNext[seq]]);
        if (seek_frame()) { if (s_dma) start_job_dma(); else start_frame(); break; }
        end_async_job();   /* a job whose EB channels are all empty sends nothing */
        last = seq;
    }
    s_advancing = was;
}

/* the frame in flight never finished: its job and sequence fail, the notifications run, the next queued sequence starts.
 * Polling and interrupt mode: only one reply already in the RX FIFO is dropped (lab limit; a reply still on the wire answers the
 * next frame). DMA mode: the TX channel may already have sent every frame of the job, so the whole RX FIFO is drained. */
static void fail_async_job(void)
{
    Spi_CurrentType before = s_cur;
    uint8 seq;
    const Spi_SequenceConfigType *sq;
    const Spi_JobConfigType *job;
    Spi_DataBufferType late = 0u;
    uint8 j;
    if (s_dma) Spi_Hw_DmaAbort();   /* no more requests from the unit while the job is given up */
    if (s_dma) { while (Spi_Hw_FrameDone(&late)) { } }   /* every reply the sent frames left in the FIFO, not only one */
    else (void)Spi_Hw_FrameDone(&late);   /* drain first: a reply that came after all (a missed interrupt) must not answer the next frame */
    if (s_cur.seq != before.seq || s_cur.job != before.job || s_cur.chPos != before.chPos || s_cur.frame != before.frame) return;   /* the read let an interrupt move on */
    seq = s_cur.seq;
    sq = &s_cfg->Sequences[seq];
    job = &s_cfg->Jobs[s_cur.job];
    s_advancing = TRUE;
    s_jobResult[s_cur.job] = SPI_JOB_FAILED;
    for (j = s_seqNext[seq] + 1u; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_FAILED;   /* never sent */
    s_seqResult[seq] = SPI_SEQ_FAILED;
    s_cur.seq = NONE;
    dequeue(seq);
    (void)Det_ReportRuntimeError(SPI_MODULE_ID, SPI_INSTANCE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
    if (job->EndNotification != NULL_PTR) job->EndNotification();
    if (sq->EndNotification != NULL_PTR) sq->EndNotification();
    s_advancing = FALSE;
    start_next_job(NONE);
}

/* the job in transmission is complete: results, notifications, the next job */
static void finish_job(void)
{
    uint8 last = s_cur.seq;
    s_advancing = TRUE;
    end_async_job();
    s_advancing = FALSE;
    start_next_job(last);
}

/* the frame in flight is done: store its reply, then the next frame, or the job's end and the next job */
static void advance_async(Spi_DataBufferType rx)
{
    if (finish_frame(rx)) { start_frame(); return; }
    finish_job();
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
    s_mode = SPI_POLLING_MODE;
    s_dma = FALSE;
    s_advancing = FALSE;
}

/* the unit's RX interrupt: the reply of the frame in flight is in */
void Spi_Lab_FrameIrq(void)
{
    Spi_DataBufferType rx = 0u;
    if (s_cfg == NULL_PTR || s_mode != SPI_INTERRUPT_MODE || s_sync || s_cur.seq == NONE) return;
    if (Spi_Hw_FrameDone(&rx)) advance_async(rx);
}

/* DMA mode: the RX channel's transaction ended, every reply of the job is in the table */
void Spi_Lab_JobDmaDone(void)
{
    uint16 i = 0u;
    if (s_cfg == NULL_PTR || s_mode != SPI_INTERRUPT_MODE || !s_dma || s_sync || s_cur.seq == NONE) return;
    s_cur.chPos = 0u;
    s_cur.frame = 0u;
    while (seek_frame()) {
        rx_data(s_cfg->Jobs[s_cur.job].Channels[s_cur.chPos], s_cur.frame, Spi_Hw_DmaRx(i++));
        s_cur.frame++;
    }
    finish_job();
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
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) {
        s_seqResult[i] = SPI_SEQ_OK;
        s_seqCancel[i] = FALSE;
    }
    s_queueCount = 0u;
    s_cur.seq = NONE;
    s_sync = FALSE;
    s_advancing = FALSE;
    s_mode = SPI_POLLING_MODE;
    s_dma = FALSE;
    Spi_Hw_Init(ConfigPtr);
    s_cfg = ConfigPtr;
}

Std_ReturnType Spi_DeInit(void)
{
    if (!check_init(SPI_SID_DEINIT)) return E_NOT_OK;
    if (Spi_GetStatus() == SPI_BUSY) return E_NOT_OK;
    Spi_Hw_DeInit();
    s_cfg = NULL_PTR;
    s_mode = SPI_POLLING_MODE;
    s_dma = FALSE;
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
    if (s_sync || s_queueCount > 0u) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    s_sync = TRUE;
    s_seqResult[Sequence] = SPI_SEQ_PENDING;
    for (j = 0u; j < sq->JobCount; j++) {
        begin_job(Sequence, sq->Jobs[j]);
        while (seek_frame()) {
            Spi_DataBufferType rx = 0u;
            uint32 polls = 0u;
            boolean done = FALSE;
            start_frame();
            while (!done && polls < SPI_LAB_SYNC_POLLS) { done = Spi_Hw_FrameDone(&rx); polls++; }
            if (!done) {   /* the unit never finished the frame */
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
    const Spi_SequenceConfigType *sq;
    uint8 i, j, k;
    if (!check_init(SPI_SID_ASYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    if (seq_pending(Sequence)) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING); return E_NOT_OK; }
    for (i = 0u; i < s_queueCount; i++) {   /* a job may belong to only one pending sequence */
        const Spi_SequenceConfigType *other = &s_cfg->Sequences[s_queue[i]];
        for (j = 0u; j < sq->JobCount; j++) {
            for (k = 0u; k < other->JobCount; k++) {
                if (sq->Jobs[j] == other->Jobs[k]) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING); return E_NOT_OK; }
            }
        }
    }
    s_seqResult[Sequence] = SPI_SEQ_PENDING;
    s_seqNext[Sequence] = 0u;
    s_seqCancel[Sequence] = FALSE;
    for (j = 0u; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_QUEUED;
    s_queue[s_queueCount++] = Sequence;
    if (s_mode == SPI_INTERRUPT_MODE && s_cur.seq == NONE && !s_advancing) start_next_job(NONE);   /* the interrupts carry it from here */
    return E_OK;
}

Spi_StatusType Spi_GetStatus(void)
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return (s_sync || s_queueCount > 0u) ? SPI_BUSY : SPI_IDLE;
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
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_CANCEL, SPI_E_PARAM_SEQ); return; }
    if (!seq_pending(Sequence)) return;
    if (s_cur.seq == Sequence) {   /* the job on the unit finishes; the sequence stops after it */
        s_seqCancel[Sequence] = TRUE;
    } else {
        const Spi_SequenceConfigType *sq = &s_cfg->Sequences[Sequence];
        uint8 j;
        for (j = s_seqNext[Sequence]; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;
        s_seqResult[Sequence] = SPI_SEQ_CANCELED;
        dequeue(Sequence);
    }
}

Std_ReturnType Spi_SetAsyncMode(Spi_AsyncModeType Mode)
{
    if (!check_init(SPI_SID_SET_ASYNC_MODE)) return E_NOT_OK;
    if (s_queueCount > 0u || s_sync) return E_NOT_OK;   /* not while a transmission runs */
    if (Mode != SPI_POLLING_MODE && Mode != SPI_INTERRUPT_MODE) return E_NOT_OK;
    if (Mode != s_mode) {
        boolean on = (Mode == SPI_INTERRUPT_MODE);
        if (s_cfg->DmaEnable) { Spi_Hw_SetDmaMode(on); s_dma = on; }
        else Spi_Hw_SetInterruptMode(on);
        s_mode = Mode;
    }
    return E_OK;
}

void Spi_MainFunction_Handling(void)
{
    if (s_cfg == NULL_PTR || s_sync) return;
    if (s_cur.seq != NONE) {
        if (s_mode == SPI_POLLING_MODE) {
            Spi_DataBufferType rx = 0u;
            if (Spi_Hw_FrameDone(&rx)) { advance_async(rx); return; }
        }
        /* the frame is still on the wire: has it hung? */
        if (Vmcu_Now() - s_frameStart > s_frameTimeout) fail_async_job();
        return;
    }
    if (s_mode == SPI_POLLING_MODE) start_next_job(NONE);
}
