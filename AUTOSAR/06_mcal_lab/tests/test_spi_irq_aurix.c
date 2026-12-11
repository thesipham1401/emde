/* test_spi_irq_aurix.c - step 16: the Spi driver in interrupt mode on the real board (the TCAN2451 and the L9966 pair of
 * test_spi_aurix.c). Spi_SetAsyncMode(SPI_INTERRUPT_MODE) turns on the module's RX request (GLOBALCON1.RXEN, the node
 * SRC_QSPInRX with SRPN = IrqPriority, SRE, TOS = CPU0, the vector); each received frame then runs Spi_Lab_FrameIrq and the
 * sequence advances with no Spi_MainFunction_Handling call. Lab extension, both asynchronous modes: a frame not done within
 * max(1 ms, 10 x its duration) fails its job and sequence and reports SPI_E_HARDWARE_ERROR as a runtime error.
 * The interrupt rules (highest SRPN first, equal SRPN in source order, no nesting) are the vmcu's; here they decide
 * whether the Spi interrupt waits behind other requests. */
#include "lab_test.h"
#include "spi_test.h"
#include "dev_l9966.h"
#include "dev_tcan2451.h"
#include "Spi.h"
#include "Bench_Cfg.h"
#include <stdlib.h>
#include <string.h>

#define US 1000ull

/* the counters of the notifications named in the fixture configuration (test_spi_aurix.c) */
extern uint32_t s_tcanJobEnd, s_tcanSeqEnd, s_boardSeqEnd;
extern void (*Test_SpiNotifyHook)(int which);

#define TCAN_RD(a)    ((Spi_DataBufferType)(a) << 9)
#define TCAN_DEVICE_ID_0 0x43u
#define TCAN_DEV_IDX SpiConf_SpiExternalDevice_Tcan

static int odd(uint32_t w)
{
    unsigned n = 0u;
    w &= 0xFFFFu;
    while (w) { n += w & 1u; w >>= 1; }
    return (int)(n & 1u);
}
static uint16_t lp(uint16_t ins) { return odd(ins) ? ins : (uint16_t)(ins | 1u); }
static uint16_t ld(uint16_t v) { v &= 0x7FFFu; return odd(v) ? v : (uint16_t)(v | 0x8000u); }
#define L_WR(a, reg, v) (((Spi_DataBufferType)lp(L9966_INSTR(a, 1u, 1u, reg)) << 16) | ld(v))
#define L_DEV_ID 0x5Au

#define MOD     (Bench_Config.mcu.module)
#define RX_SRC  ((Irq_SourceType)(IRQ_QSPI0_TX + 4u * MOD + QSPI_SR_RX))
#define RX_NODE (SRC->QSPISR[MOD][QSPI_SR_RX])

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetSpiBench(&Bench_Config);
    Vmcu_Reset();
    Vmcu_SetEventHook(NULL);
    Test_SpiNotifyHook = NULL;
    s_tcanJobEnd = s_tcanSeqEnd = s_boardSeqEnd = 0u;
}

/* ---- the board, as in test_spi_aurix.c ---- */
static uint8_t addr_of(int idx) { return Bench_Config.chips->ctrlCfgHigh[idx] ? 1u : 0u; }

/* the generated configuration with DmaEnable FALSE: the shipped one runs interrupt mode by DMA (step 17), these tests are
 * about the per-frame interrupt */
static Spi_ConfigType s_cfgNoDma;

static void init_wired(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    int r;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    for (r = 0; r <= 2; r++) SpiTest_PinFunction(m->cs[cb->cs[r]], m->csAlt[cb->cs[r]]);
    SpiTest_PinInput(m->miso);
    for (n = 0u; n < cb->netCount; n++)
        if (cb->nets[n].kind == VMCU_NET_L9966_RST) SpiTest_PinGpioOut(cb->nets[n].pin, 1);
    Vmcu_RunFor(200u * US);   /* the L9966 blanking time PB */
    s_cfgNoDma = Spi_Config;
    s_cfgNoDma.DmaEnable = FALSE;
    Spi_Init(&s_cfgNoDma);
}

static void init_irq(void)
{
    init_wired();
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
}

/* ---- observing the interrupts: the vmcu's irq events, in the order the ISRs start ---- */
static int s_src[32], s_srcN;
static int s_frames, s_detRuntime, s_detDevelopment;   /* spi events (frames on the wire) and det events by kind */
static void irq_hook(const char *line)
{
    const char *p;
    if (strstr(line, "\"type\":\"spi\"") != NULL) s_frames++;
    if (strstr(line, "\"type\":\"det\"") != NULL) {
        if (strstr(line, "\"kind\":\"runtime\"") != NULL) s_detRuntime++;
        else s_detDevelopment++;
    }
    p = strstr(line, "\"type\":\"irq\"");
    if (p == NULL) return;
    p = strstr(line, "\"source\":");
    if (p != NULL && s_srcN < 32) s_src[s_srcN++] = atoi(p + 9);
}
static void watch_irqs(void) { s_srcN = 0; s_frames = s_detRuntime = s_detDevelopment = 0; Vmcu_SetEventHook(irq_hook); }
static void unwatch_irqs(void) { Vmcu_SetEventHook(NULL); }
static int count_src(int src)
{
    int i, n = 0;
    for (i = 0; i < s_srcN; i++) if (s_src[i] == src) n++;
    return n;
}

/* time passes with no call into the driver, until it is idle (at most 2 ms) */
static void wait_idle(void)
{
    uint32_t i;
    for (i = 0u; i < 400u && Spi_GetStatus() == SPI_BUSY; i++) Vmcu_RunFor(5u * US);
}

/* asynchronous polling: calls Spi_MainFunction_Handling every 2 us until the driver is idle */
static void run_polling(void)
{
    uint32_t calls = 0u;
    while (Spi_GetStatus() == SPI_BUSY && calls < 10000u) {
        Spi_MainFunction_Handling();
        Vmcu_RunFor(2000u);
        calls++;
    }
}

static Spi_DataBufferType s_burstTx[8], s_burstRx[8];
/* BoardSeq: a write to chip A, then a burst read of DEV_ID with n words */
static void board_seq_setup(Spi_NumberOfDataType n)
{
    Spi_DataBufferType wr = L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(1), 0x0123u);
    Spi_NumberOfDataType i;
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &wr), E_OK);
    s_burstTx[0] = lp(L9966_INSTR(addr_of(0), 0u, 0u, L9966_REG_DEV_ID));
    for (i = 1u; i < n; i++) s_burstTx[i] = ld(0u);
    memset(s_burstRx, 0, sizeof s_burstRx);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_L9966Burst, s_burstTx, s_burstRx, n), E_OK);
}

static void tcan_read_setup(void)
{
    Spi_DataBufferType frame = TCAN_RD(TCAN_REG_DEVICE_ID);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &frame), E_OK);
}

static Spi_DataBufferType tcan_rx(void)
{
    Spi_DataBufferType rx = 0xFFFFFFFFu;
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, &rx), E_OK);
    return rx;
}

/* ---------------------------------------------------------------- the sequence runs from interrupts */
static void async_sequence_completes_with_no_main_function_call(void)
{
    init_irq();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_BUSY);                              /* the first frame is on the unit already */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_PENDING);
    EXPECT_EQ(s_tcanJobEnd, 0u);
    wait_idle();
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_NO_DET();
}

static void sequences_notify_each_job_and_each_sequence_once(void)
{
    init_irq();
    board_seq_setup(2u);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);   /* two jobs, one sequence notification */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);    /* one job with a job notification */
    wait_idle();
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_OK);
    EXPECT_EQ(s_boardSeqEnd, 1u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0123u);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_NO_DET();
}

static void received_data_equals_the_polling_data(void)
{
    Spi_DataBufferType pollIb = 0u, irqIb = 0u, pollBurst[2], irqBurst[2];
    init_wired();
    board_seq_setup(2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    run_polling();
    board_seq_setup(2u);   /* again: the write's reply is the register's old value, so the second run is the one to compare */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_L9966Frame, &pollIb), E_OK);
    pollBurst[0] = s_burstRx[0];
    pollBurst[1] = s_burstRx[1];
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    board_seq_setup(2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_L9966Frame, &irqIb), E_OK);
    irqBurst[0] = s_burstRx[0];
    irqBurst[1] = s_burstRx[1];
    EXPECT_EQ(irqIb & 0x3FFFFFFFu, pollIb & 0x3FFFFFFFu);   /* bits 31:30 are undriven (the MISO pull decides) */
    EXPECT_EQ(irqBurst[0], pollBurst[0]);
    EXPECT_EQ(irqBurst[1], pollBurst[1]);
    EXPECT_EQ(irqBurst[1], (Spi_DataBufferType)ld(L_DEV_ID));
}

static void one_rx_interrupt_per_frame(void)
{
    init_irq();
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(count_src((int)RX_SRC), 1);                 /* one frame */
    EXPECT_EQ(s_srcN, 1);
    s_srcN = 0;
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(count_src((int)RX_SRC), 4);                 /* the write frame and the three burst words */
    EXPECT_EQ(s_srcN, 4);
    unwatch_irqs();
}

static void a_second_sequence_queued_while_busy_follows_from_the_interrupts(void)
{
    init_irq();
    tcan_read_setup();
    board_seq_setup(2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);   /* queued behind the frame in flight */
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_boardSeqEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
}

static void the_main_function_only_supervises_in_interrupt_mode(void)
{
    init_irq();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Spi_MainFunction_Handling();   /* nothing to do: the interrupt moves the frames */
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    Spi_MainFunction_Handling();
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_NO_DET();
}

/* ---------------------------------------------------------------- what Spi_SetAsyncMode sets */
static void interrupt_mode_enables_the_request_and_polling_mode_removes_it(void)
{
    Vmcu_QspiRegs *q = QSPI(MOD);
    init_wired();
    EXPECT_EQ(q->GLOBALCON1 & QSPI_GLOBALCON1_RXEN, 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    EXPECT_EQ(q->GLOBALCON1 & QSPI_GLOBALCON1_RXEN, QSPI_GLOBALCON1_RXEN);
    EXPECT_EQ(RX_NODE & SRC_SRPN_MASK, Spi_Config.IrqPriority);
    EXPECT_TRUE(Spi_Config.IrqPriority != 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, SRC_SRE);
    EXPECT_EQ((RX_NODE >> SRC_TOS_SHIFT) & SRC_TOS_MASK, 0u);
    EXPECT_EQ(RX_NODE & SRC_SRR, 0u);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(q->GLOBALCON1 & QSPI_GLOBALCON1_RXEN, 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, 0u);
    EXPECT_NO_DET();
}

static void deinit_turns_interrupt_mode_off(void)
{
    Vmcu_QspiRegs *q = QSPI(MOD);
    init_irq();
    EXPECT_EQ(Spi_DeInit(), E_OK);
    EXPECT_EQ(q->GLOBALCON1 & QSPI_GLOBALCON1_RXEN, 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(q->GLOBALCON, 0u);
}

static void a_request_left_over_from_before_does_not_fire_when_interrupt_mode_starts(void)
{
    init_wired();
    VMCU_WRITE32(RX_NODE, 0u);               /* SRE off: a frame's request waits in SRR */
    VMCU_WRITE32(QSPI(MOD)->GLOBALCON1, QSPI_GLOBALCON1_RXEN);
    tcan_read_setup();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(RX_NODE & SRC_SRR, SRC_SRR);
    watch_irqs();
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);   /* CLRR before SRE */
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(s_srcN, 0);
    EXPECT_EQ(RX_NODE & SRC_SRR, 0u);
    unwatch_irqs();
    EXPECT_NO_DET();
}

static void set_async_mode_while_pending_returns_e_not_ok(void)
{
    init_irq();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_NOT_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_NOT_OK);
    EXPECT_EQ(RX_NODE & SRC_SRE, SRC_SRE);                    /* still in interrupt mode */
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
}

static void switching_back_to_polling_works(void)
{
    init_irq();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_QUEUED);   /* polling: nothing moves without the main function */
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanSeqEnd, 2u);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(s_srcN, 0);                                                  /* the RX request is off */
    unwatch_irqs();
    EXPECT_NO_DET();
}

/* ---------------------------------------------------------------- the three enables, and the hang timeout */
/* a transmission that never advances: after 1 ms the main function fails the job and sequence and reports the runtime error */
static void expect_hang_timeout(void)
{
    watch_irqs();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(500u * US);
    Spi_MainFunction_Handling();               /* in interrupt mode this only supervises; polling mode would have moved on */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);   /* not yet 1 ms */
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_NO_DET();
    Vmcu_RunFor(600u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DetSpy_Count(), 1u);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
    EXPECT_EQ(DetSpy_Last().InstanceId, 0u);
    EXPECT_EQ(s_tcanJobEnd, 1u);               /* the end notifications still run */
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(s_detRuntime, 1);                /* a runtime error, not a development error */
    EXPECT_EQ(s_detDevelopment, 0);
    unwatch_irqs();
}

/* back to polling mode: the unit and the driver work again */
static void expect_recovery_in_polling_mode(void)
{
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(DetSpy_Count(), 1u);             /* no second report */
}

static void without_rxen_the_sequence_hangs(void)
{
    init_irq();
    VMCU_MODIFY32(QSPI(MOD)->GLOBALCON1, QSPI_GLOBALCON1_RXEN, 0u);
    tcan_read_setup();
    expect_hang_timeout();
    expect_recovery_in_polling_mode();
}

static void without_sre_the_sequence_hangs(void)
{
    init_irq();
    VMCU_WRITE32(RX_NODE, Spi_Config.IrqPriority);   /* SRE off: the request waits in SRR */
    tcan_read_setup();
    expect_hang_timeout();
    EXPECT_EQ(RX_NODE & SRC_SRR, SRC_SRR);
    expect_recovery_in_polling_mode();
    EXPECT_EQ(RX_NODE & SRC_SRR, 0u);                /* switching the mode cleared the old request */
}

static void with_tos_not_cpu0_the_sequence_hangs(void)
{
    init_irq();
    VMCU_WRITE32(RX_NODE, SRC_SRE | (1u << SRC_TOS_SHIFT) | Spi_Config.IrqPriority);   /* TOS 1 is the DMA's (M3b) */
    tcan_read_setup();
    expect_hang_timeout();
    expect_recovery_in_polling_mode();
}

static void without_an_installed_vector_the_sequence_hangs(void)
{
    init_irq();
    Irq_Install(RX_SRC, NULL);
    tcan_read_setup();
    expect_hang_timeout();
    expect_recovery_in_polling_mode();
}

static void polling_mode_gives_up_on_a_stopped_unit_too(void)
{
    init_wired();
    VMCU_WRITE32(QSPI(MOD)->GLOBALCON, 0u);          /* no frame ever finishes */
    tcan_read_setup();
    watch_irqs();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Spi_MainFunction_Handling();                     /* the frame goes on the unit */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    Vmcu_RunFor(500u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    EXPECT_NO_DET();
    Vmcu_RunFor(600u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(s_detRuntime, 1);
    unwatch_irqs();
}

/* ---- a failed sequence, the late reply, the 10 x duration branch, Spi_SyncTransmit and Spi_Cancel in interrupt mode ---- */
static void a_failed_sequence_fails_its_unsent_jobs_too(void)
{
    init_irq();
    VMCU_MODIFY32(QSPI(MOD)->GLOBALCON1, QSPI_GLOBALCON1_RXEN, 0u);
    board_seq_setup(2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);   /* PairJob hangs, PairBurstJob is never sent */
    Vmcu_RunFor(1100u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(s_boardSeqEnd, 1u);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DetSpy_Count(), 1u);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
}

/* the reply of the hung frame did arrive (the request was blocked): it must not answer the next sequence's frame */
static void a_late_reply_does_not_answer_the_next_frame(void)
{
    Spi_DataBufferType second = TCAN_RD(TCAN_REG_DEVICE_ID + 1u);   /* '2' (0x32), not 'C' (0x43) */
    init_irq();
    VMCU_WRITE32(RX_NODE, Spi_Config.IrqPriority);   /* SRE off */
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(1100u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &second), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, 0x32u);
}

/* a device configured at 10 kHz: its 16-bit frame lasts 1.6 ms, so the timeout is 16 ms, not 1 ms */
static void the_timeout_is_ten_frame_durations_when_that_is_longer(void)
{
    static Spi_ExternalDeviceConfigType devs[8];
    Spi_ConfigType cfg = Spi_Config;
    uint8_t i;
    cfg.DmaEnable = FALSE;   /* per-frame interrupt, see s_cfgNoDma */
    for (i = 0u; i < Spi_Config.DeviceCount && i < 8u; i++) devs[i] = Spi_Config.Devices[i];
    devs[TCAN_DEV_IDX].BaudrateHz = 10000u;   /* only the driver's idea of the speed; the unit keeps its prescalers */
    cfg.Devices = devs;
    {
        const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
        const Vmcu_ChipBoard *cb = Bench_Config.chips;
        int r;
        SpiTest_PinFunction(m->sclk, m->sclkAlt);
        SpiTest_PinFunction(m->mosi, m->mosiAlt);
        for (r = 0; r <= 2; r++) SpiTest_PinFunction(m->cs[cb->cs[r]], m->csAlt[cb->cs[r]]);
        SpiTest_PinInput(m->miso);
    }
    Spi_Init(&cfg);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    VMCU_MODIFY32(QSPI(MOD)->GLOBALCON1, QSPI_GLOBALCON1_RXEN, 0u);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(5000u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);   /* past 1 ms */
    Vmcu_RunFor(10000u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);   /* 15 ms */
    EXPECT_NO_DET();
    Vmcu_RunFor(2000u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);    /* 17 ms */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
}

static void sync_transmit_works_in_interrupt_mode(void)
{
    init_irq();
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(s_tcanSeqEnd, 0u);                       /* sync calls no notification; the interrupt did not advance anything */
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(RX_NODE & SRC_SRR, 0u);
    unwatch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);   /* and async still works */
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_NO_DET();
}

static void cancel_works_in_interrupt_mode(void)
{
    init_irq();
    board_seq_setup(2u);
    tcan_read_setup();
    watch_irqs();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);   /* queued */
    Spi_Cancel(SpiConf_SpiSequence_TcanSeq);                           /* never sent */
    Spi_Cancel(SpiConf_SpiSequence_BoardSeq);                          /* the job on the unit finishes */
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(s_frames, 1);                                            /* only the running frame went out */
    EXPECT_EQ(s_tcanSeqEnd, 0u);
    EXPECT_EQ(s_boardSeqEnd, 0u);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    unwatch_irqs();
}

/* ---- Spi_AsyncTransmit from an end notification ---- */
static int s_chainedJob, s_chainedSeq, s_chainErr;
static void chain_hook(int which)
{
    if (which == 0 && !s_chainedJob) { s_chainedJob = 1; if (Spi_AsyncTransmit(SpiConf_SpiSequence_CSeq) != E_OK) s_chainErr++; }
    if (which == 1 && !s_chainedSeq) { s_chainedSeq = 1; if (Spi_AsyncTransmit(SpiConf_SpiSequence_PairSeq) != E_OK) s_chainErr++; }
}

/* the Tcan job's end notification starts CSeq and the Tcan sequence's end notification starts PairSeq: three frames, each once */
static void chain_sequences_from_the_end_notifications(void)
{
    s_chainedJob = s_chainedSeq = s_chainErr = 0;
    Test_SpiNotifyHook = chain_hook;
    tcan_read_setup();
    watch_irqs();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(s_chainErr, 0);
    EXPECT_EQ(s_frames, 3);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_CSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_CJob), SPI_JOB_OK);
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_NO_DET();
    unwatch_irqs();
}

static void chained_sequences_in_interrupt_mode(void)
{
    init_irq();
    chain_sequences_from_the_end_notifications();
}

static void chained_sequences_in_polling_mode(void)
{
    init_wired();
    s_chainedJob = s_chainedSeq = s_chainErr = 0;
    Test_SpiNotifyHook = chain_hook;
    tcan_read_setup();
    watch_irqs();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_polling();
    EXPECT_EQ(s_chainErr, 0);
    EXPECT_EQ(s_frames, 3);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_CSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_NO_DET();
    unwatch_irqs();
}

/* ---------------------------------------------------------------- priority, order and no nesting */
static int s_inBlocker, s_jobInBlocker, s_statusInBlocker;
static void isr_hi(void) { }
static void isr_lo(void) { }
/* a lower-priority request's ISR is running when the frame ends; it raises two more requests and runs on for 60 us */
static void isr_blocker(void)
{
    s_inBlocker = 1;
    Vmcu_RequestIrq(IRQ_STM1_SR0);
    Vmcu_RequestIrq(IRQ_STM1_SR1);
    Vmcu_RunFor(60u * US);   /* the frame ends in here: its request waits, there is no nesting */
    s_jobInBlocker = (int)Spi_GetJobResult(SpiConf_SpiJob_TcanJob);
    s_statusInBlocker = (int)Spi_GetStatus();
    s_inBlocker = 0;
}

/* STM0 SR0 (SRPN 1) runs first; while it runs the TCAN frame ends. STM1 SR0 has SRPN hi, STM1 SR1 has SRPN lo. */
static void run_blocked(uint32_t hi, uint32_t lo)
{
    init_irq();
    tcan_read_setup();
    Irq_Install(IRQ_STM0_SR0, isr_blocker);
    Irq_Install(IRQ_STM1_SR0, isr_hi);
    Irq_Install(IRQ_STM1_SR1, isr_lo);
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE | 1u);
    VMCU_WRITE32(SRC->STMSR[1][0], SRC_SRE | hi);
    VMCU_WRITE32(SRC->STMSR[1][1], SRC_SRE | lo);
    watch_irqs();
    s_inBlocker = 0;
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RequestIrq(IRQ_STM0_SR0);
    Vmcu_RunFor(200u * US);
    unwatch_irqs();
}

static void a_higher_srpn_runs_before_the_spi_interrupt_and_a_lower_one_after(void)
{
    run_blocked(250u, 1u);
    EXPECT_TRUE(Spi_Config.IrqPriority > 1u && Spi_Config.IrqPriority < 250u);
    EXPECT_EQ(s_srcN, 4);
    EXPECT_EQ(s_src[0], (int)IRQ_STM0_SR0);
    EXPECT_EQ(s_src[1], (int)IRQ_STM1_SR0);   /* 250 > the Spi's SRPN */
    EXPECT_EQ(s_src[2], (int)RX_SRC);
    EXPECT_EQ(s_src[3], (int)IRQ_STM1_SR1);   /* 1 < the Spi's SRPN */
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
}

static void equal_srpn_keeps_source_order(void)
{
    uint32_t p = Spi_Config.IrqPriority;
    run_blocked(p, p);   /* all three pending requests have the Spi's SRPN */
    EXPECT_EQ(s_srcN, 4);
    EXPECT_EQ(s_src[0], (int)IRQ_STM0_SR0);
    EXPECT_EQ(s_src[1], (int)IRQ_STM1_SR0);
    EXPECT_EQ(s_src[2], (int)IRQ_STM1_SR1);
    EXPECT_EQ(s_src[3], (int)RX_SRC);          /* the QSPI sources come after the STM sources */
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
}

static void a_running_isr_is_not_interrupted_by_the_spi_interrupt(void)
{
    run_blocked(250u, 1u);
    EXPECT_EQ(s_inBlocker, 0);
    EXPECT_EQ(s_jobInBlocker, (int)SPI_JOB_PENDING);   /* the frame had ended, but its interrupt waited for the ISR to return */
    EXPECT_EQ(s_statusInBlocker, (int)SPI_BUSY);
    EXPECT_EQ(s_tcanJobEnd, 1u);                       /* and ran afterwards */
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(16, async_sequence_completes_with_no_main_function_call),
    TLIB_CASE(16, sequences_notify_each_job_and_each_sequence_once),
    TLIB_CASE(16, received_data_equals_the_polling_data),
    TLIB_CASE(16, one_rx_interrupt_per_frame),
    TLIB_CASE(16, a_second_sequence_queued_while_busy_follows_from_the_interrupts),
    TLIB_CASE(16, the_main_function_only_supervises_in_interrupt_mode),
    TLIB_CASE(16, interrupt_mode_enables_the_request_and_polling_mode_removes_it),
    TLIB_CASE(16, deinit_turns_interrupt_mode_off),
    TLIB_CASE(16, a_request_left_over_from_before_does_not_fire_when_interrupt_mode_starts),
    TLIB_CASE(16, set_async_mode_while_pending_returns_e_not_ok),
    TLIB_CASE(16, switching_back_to_polling_works),
    TLIB_CASE(16, without_rxen_the_sequence_hangs),
    TLIB_CASE(16, without_sre_the_sequence_hangs),
    TLIB_CASE(16, with_tos_not_cpu0_the_sequence_hangs),
    TLIB_CASE(16, without_an_installed_vector_the_sequence_hangs),
    TLIB_CASE(16, polling_mode_gives_up_on_a_stopped_unit_too),
    TLIB_CASE(16, a_failed_sequence_fails_its_unsent_jobs_too),
    TLIB_CASE(16, a_late_reply_does_not_answer_the_next_frame),
    TLIB_CASE(16, the_timeout_is_ten_frame_durations_when_that_is_longer),
    TLIB_CASE(16, sync_transmit_works_in_interrupt_mode),
    TLIB_CASE(16, cancel_works_in_interrupt_mode),
    TLIB_CASE(16, chained_sequences_in_interrupt_mode),
    TLIB_CASE(16, chained_sequences_in_polling_mode),
    TLIB_CASE(16, a_higher_srpn_runs_before_the_spi_interrupt_and_a_lower_one_after),
    TLIB_CASE(16, equal_srpn_keeps_source_order),
    TLIB_CASE(16, a_running_isr_is_not_interrupted_by_the_spi_interrupt),
};

const Tlib_Suite Suite_SpiIrq = { "SpiIrq", setup, s_cases, TLIB_COUNT(s_cases) };
