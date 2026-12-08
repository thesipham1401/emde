/* Spi.c - SPI handler/driver, generic part. YOUR CODE (exercise steps 9 to 12).
 * Level 2 on one hardware unit: synchronous (Spi_SyncTransmit) and asynchronous polling
 * (Spi_AsyncTransmit + Spi_MainFunction_Handling) transmission. Registers only in <flavour>/Spi_Hw.c:
 *   Spi_Hw_Init(cfg) / Spi_Hw_DeInit()
 *   Spi_Hw_StartFrame(dev, ch, data, last)   puts one frame on the unit; last = CS rises after it
 *   Spi_Hw_FrameDone(&rx)                    TRUE once the frame's reply is in rx
 * Report errors with Det_ReportError(SPI_MODULE_ID, SPI_INSTANCE_ID, <SPI_SID_...>, <SPI_E_...>).
 * Reference: SWS SPI Handler/Driver R4.4, chapters 7.2 (buffers), 7.3 (jobs, sequences), 8.3 (API).
 *
 * Suggested engine: move one frame at a time. A job is its channels in order; a channel has
 * Length frames (IB) or the length given to Spi_SetupEB (EB, may be 0: skip it). The frame that is
 * last in its job is started with last = TRUE, every other one keeps CS asserted. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_CHANNELS  16u
#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u
#define SPI_LAB_SYNC_POLLS    100000u   /* a frame that is not done after this many polls failed */

/* TODO step 9: state. The configuration pointer, the asynchronous mode, per job its result,
 *   per sequence its result.
 * TODO step 10: the IB pool, transmit and receive (SPI_LAB_IB_POOL elements each; a channel's
 *   buffers start at its IbOffset).
 * TODO step 11: per EB channel the source, destination and length from Spi_SetupEB.
 * TODO step 12: the pending sequences in the order they were started, each one's next job,
 *   a cancel request per sequence, and the transmission in progress (sequence, job, channel
 *   position, frame index, whether a frame is on the unit). */

void Spi_Lab_Reset(void)
{
    /* TODO step 9: forget the configuration */
}

void Spi_Init(const Spi_ConfigType *ConfigPtr)
{
    /* TODO step 9: already initialised -> SPI_E_ALREADY_INITIALIZED; NULL_PTR -> SPI_E_PARAM_POINTER;
     * every job result SPI_JOB_OK, every sequence result SPI_SEQ_OK, polling mode;
     * Spi_Hw_Init(ConfigPtr); store it.
     * TODO step 10: fill every IB transmit buffer with its channel's DefaultData (the IB pool).
     * TODO step 11: clear the EB setups */
    (void)ConfigPtr;
}

Std_ReturnType Spi_DeInit(void)
{
    /* TODO step 9: SPI_E_UNINIT -> E_NOT_OK; busy -> E_NOT_OK (no error);
     * otherwise Spi_Hw_DeInit, forget the configuration, E_OK */
    return E_NOT_OK;
}

Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return E_NOT_OK
     * TODO step 10: Channel out of range or not an IB channel -> SPI_E_PARAM_CHANNEL;
     * copy Length elements into the channel's transmit buffers. NULL_PTR -> its DefaultData (step 11) */
    (void)Channel;
    (void)DataBufferPtr;
    return E_NOT_OK;
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return E_NOT_OK
     * TODO step 10: SPI_E_PARAM_CHANNEL as in Spi_WriteIB; NULL_PTR -> SPI_E_PARAM_POINTER;
     * copy the channel's Length receive buffers out */
    (void)Channel;
    (void)DataBufferPointer;
    return E_NOT_OK;
}

Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return E_NOT_OK
     * TODO step 11: not an EB channel -> SPI_E_PARAM_CHANNEL;
     * Length 0 or above the channel's Length (SpiEbMaxLength) -> SPI_E_PARAM_LENGTH;
     * store the pointers and the length. Source NULL_PTR: send DefaultData; destination NULL_PTR: drop */
    (void)Channel;
    (void)SrcDataBufferPtr;
    (void)DesDataBufferPtr;
    (void)Length;
    return E_NOT_OK;
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return E_NOT_OK
     * TODO step 10: Sequence out of range -> SPI_E_PARAM_SEQ;
     * a transmission already running (sync or async) -> SPI_E_SEQ_IN_PROCESS (step 12).
     * Sequence result PENDING; for each job in order: job PENDING, each frame: Spi_Hw_StartFrame,
     * poll Spi_Hw_FrameDone at most SPI_LAB_SYNC_POLLS times (a frame that is done on the last
     * poll still counts; not done after the last poll: job and sequence FAILED, E_NOT_OK), store the reply; job OK. Sequence OK, E_OK. No notifications. */
    (void)Sequence;
    return E_NOT_OK;
}

Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return E_NOT_OK
     * TODO step 12: SPI_E_PARAM_SEQ; the sequence, or any of its jobs, already
     * pending -> SPI_E_SEQ_PENDING. Sequence PENDING, its jobs QUEUED, append it to the queue.
     * Nothing is sent here: Spi_MainFunction_Handling does that. */
    (void)Sequence;
    return E_NOT_OK;
}

Spi_StatusType Spi_GetStatus(void)
{
    /* TODO step 9: SPI_UNINIT before init (no error); SPI_BUSY while a sequence is pending or a
     * synchronous transmission runs; otherwise SPI_IDLE */
    return SPI_UNINIT;
}

Spi_JobResultType Spi_GetJobResult(Spi_JobType Job)
{
    /* TODO step 9: SPI_E_UNINIT / SPI_E_PARAM_JOB -> SPI_JOB_FAILED; the job's result */
    (void)Job;
    return SPI_JOB_FAILED;
}

Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence)
{
    /* TODO step 9: SPI_E_UNINIT / SPI_E_PARAM_SEQ -> SPI_SEQ_FAILED; the sequence's result */
    (void)Sequence;
    return SPI_SEQ_FAILED;
}

Spi_StatusType Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit)
{
    /* TODO step 9: SPI_E_UNINIT -> SPI_UNINIT; HWUnit != 0 -> SPI_E_PARAM_UNIT, SPI_UNINIT;
     * SPI_BUSY while a job is on the unit (queued is not on the unit), otherwise SPI_IDLE */
    (void)HWUnit;
    return SPI_UNINIT;
}

void Spi_Cancel(Spi_SequenceType Sequence)
{
    /* TODO step 9: not initialised -> SPI_E_UNINIT, return
     * TODO step 12: SPI_E_PARAM_SEQ; not pending -> nothing.
     * Its job on the unit finishes first: then the sequence is SPI_SEQ_CANCELED. Not on the unit:
     * SPI_SEQ_CANCELED now. Jobs never sent go back to SPI_JOB_OK; no sequence notification. */
    (void)Sequence;
}

Std_ReturnType Spi_SetAsyncMode(Spi_AsyncModeType Mode)
{
    /* TODO step 9: SPI_E_UNINIT -> E_NOT_OK; SPI_INTERRUPT_MODE -> E_NOT_OK (lab: milestone 3);
     * a sequence pending -> E_NOT_OK (step 12); otherwise store it, E_OK */
    (void)Mode;
    return E_NOT_OK;
}

void Spi_MainFunction_Handling(void)
{
    /* TODO step 12: only when initialised, in polling mode, and no synchronous transmission runs.
     * A frame on the unit: if Spi_Hw_FrameDone, store its reply and start the next frame of the job.
     * The job's last reply in: job OK, its notification; the sequence's last job: sequence OK, dequeue,
     * its notification (a cancel request instead: SPI_SEQ_CANCELED, no notification).
     * No job on the unit (or the last one just ended): pick the next one and start its first frame:
     *   a started non-interruptible sequence keeps the unit; otherwise the highest job priority
     *   among the next jobs of the pending sequences, the earliest started on a tie.
     * One frame per call at most. */
}
