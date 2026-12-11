/* test_spi_dma_aurix.c - step 17: the Spi driver in DMA mode on the real board (the TCAN2451 and the L9966 pair of
 * test_spi_aurix.c). With SpiLabDmaEnable, Spi_SetAsyncMode(SPI_INTERRUPT_MODE) routes the module's TX and RX requests to two
 * DMA channels (SRC TOS = 1, SRPN = the channel); a whole job is staged in lab DMA RAM and moved by the channels, and the RX
 * channel's end interrupt (one per job) stores the replies and ends the job: no Spi_MainFunction_Handling call, no QSPI
 * interrupt. The job ends on the RX channel, never on TX-done. Lab extension, as in interrupt mode: a job not done within
 * max(1 ms, 10 x the sum of its frames' durations) fails and reports SPI_E_HARDWARE_ERROR as a runtime error.
 * Fault cases inject by writing the DMA / SRC registers after the driver has set them up. The TC3xx DMA facts are
 * unverified against a user manual (see the MCU page "DMA"); register positions are lab layout. */
#include "lab_test.h"
#include "spi_test.h"
#include "dev_l9966.h"
#include "dev_tcan2451.h"
#include "Spi.h"
#include "Mcal_Hw.h"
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
#define TX_NODE (SRC->QSPISR[MOD][QSPI_SR_TX])
#define RX_NODE (SRC->QSPISR[MOD][QSPI_SR_RX])
#define TXCH    (Spi_Config.DmaTxChannel)
#define RXCH    (Spi_Config.DmaRxChannel)
#define END_SRC ((int)IRQ_DMA_CH0 + (int)RXCH)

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
    Spi_Init(&Spi_Config);
}

static void init_dma(void)
{
    init_wired();
    EXPECT_EQ(Spi_Config.DmaEnable, TRUE);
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


/* ---- the DMA's view of the driver's tables ---- */
static uint32_t global_of(const void *p) { return Vmcu_Addr(p) - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL; }
static uint32_t *tx_table(void) { return (uint32_t *)Vmcu_DmaBuf("Spi.tx", 8u * SPI_LAB_DMA_MAX_FRAMES); }
static uint32_t *rx_table(void) { return (uint32_t *)Vmcu_DmaBuf("Spi.rx", 4u * SPI_LAB_DMA_MAX_FRAMES); }

static int qspi_irqs(void)   /* CPU interrupts taken from any QSPI node */
{
    int i, n = 0;
    for (i = 0; i < s_srcN; i++) if (s_src[i] >= (int)IRQ_QSPI0_TX && s_src[i] <= (int)IRQ_QSPI3_ERR) n++;
    return n;
}

/* ---------------------------------------------------------------- a sequence runs by DMA */
static void async_sequence_completes_in_dma_mode_with_no_main_function_call(void)
{
    init_dma();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_BUSY);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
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

static void one_cpu_interrupt_per_job_and_none_from_the_qspi_nodes(void)
{
    init_dma();
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(s_frames, 1);
    EXPECT_EQ(count_src(END_SRC), 1);                      /* one job: the RX channel's end interrupt */
    EXPECT_EQ(s_srcN, 1);
    s_srcN = 0;
    s_frames = 0;
    board_seq_setup(5u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_frames, 6);                                /* the write frame and the five burst words ... */
    EXPECT_EQ(count_src(END_SRC), 2);                      /* ... two jobs, two interrupts */
    EXPECT_EQ(qspi_irqs(), 0);
    EXPECT_EQ(s_srcN, 2);
    unwatch_irqs();
    EXPECT_NO_DET();
}

static void sequences_notify_each_job_and_each_sequence_once(void)
{
    init_dma();
    board_seq_setup(2u);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(s_boardSeqEnd, 1u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_OK);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0123u);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_NO_DET();
}

static void received_data_equals_the_polling_data(void)
{
    Spi_DataBufferType pollIb = 0u, dmaIb = 0u, pollBurst[4], dmaBurst[4];
    int i;
    init_wired();
    board_seq_setup(4u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    run_polling();
    board_seq_setup(4u);   /* again: the write's reply is the register's old value, so the second run is the one to compare */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_L9966Frame, &pollIb), E_OK);
    for (i = 0; i < 4; i++) pollBurst[i] = s_burstRx[i];
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    board_seq_setup(4u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_L9966Frame, &dmaIb), E_OK);
    for (i = 0; i < 4; i++) dmaBurst[i] = s_burstRx[i];
    EXPECT_EQ(dmaIb & 0x3FFFFFFFu, pollIb & 0x3FFFFFFFu);   /* bits 31:30 are undriven (the MISO pull decides) */
    for (i = 0; i < 4; i++) EXPECT_EQ(dmaBurst[i], pollBurst[i]);
    EXPECT_EQ(dmaBurst[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_NO_DET();
}

/* ---------------------------------------------------------------- the routing, and how the channels are programmed */
static void dma_mode_routes_both_requests_to_the_channels_and_the_end_to_the_cpu(void)
{
    Vmcu_QspiRegs *q = QSPI(MOD);
    init_dma();
    EXPECT_TRUE(TXCH != RXCH);
    EXPECT_EQ(RX_NODE & SRC_SRPN_MASK, (uint32_t)RXCH);
    EXPECT_EQ((RX_NODE >> SRC_TOS_SHIFT) & SRC_TOS_MASK, SRC_TOS_DMA);
    EXPECT_EQ(RX_NODE & SRC_SRE, SRC_SRE);
    EXPECT_EQ(TX_NODE & SRC_SRPN_MASK, (uint32_t)TXCH);
    EXPECT_EQ((TX_NODE >> SRC_TOS_SHIFT) & SRC_TOS_MASK, SRC_TOS_DMA);
    EXPECT_EQ(TX_NODE & SRC_SRE, SRC_SRE);
    EXPECT_EQ(SRC->DMACH[RXCH] & SRC_SRPN_MASK, Spi_Config.IrqPriority);
    EXPECT_EQ((SRC->DMACH[RXCH] >> SRC_TOS_SHIFT) & SRC_TOS_MASK, 0u);
    EXPECT_EQ(SRC->DMACH[RXCH] & SRC_SRE, SRC_SRE);
    EXPECT_EQ(q->GLOBALCON1 & (QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN), QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN);
    EXPECT_EQ(TX_NODE & SRC_SRR, 0u);
    EXPECT_EQ(RX_NODE & SRC_SRR, 0u);
    EXPECT_NO_DET();
}

static void a_job_programs_the_channels_with_global_addresses(void)
{
    Vmcu_DmaChRegs *tx, *rx;
    init_dma();
    tx = &DMA->CH[TXCH];
    rx = &DMA->CH[RXCH];
    board_seq_setup(4u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);   /* one job, four frames */
    EXPECT_EQ(rx->CHCFGR & DMA_CHCFGR_TREL_MASK, 4u);
    EXPECT_EQ((rx->CHCFGR >> DMA_CHCFGR_BLKM_SHIFT) & DMA_CHCFGR_BLKM_MASK, 0u);
    EXPECT_EQ((rx->CHCFGR >> DMA_CHCFGR_CHDW_SHIFT) & DMA_CHCFGR_CHDW_MASK, DMA_CHDW_32);
    EXPECT_EQ((rx->ADICR >> DMA_ADICR_INTCT_SHIFT) & DMA_ADICR_INTCT_MASK, DMA_INTCT_END);
    EXPECT_EQ(rx->ADICR & DMA_ADICR_SCBE, DMA_ADICR_SCBE);
    EXPECT_EQ((rx->ADICR >> DMA_ADICR_CBLS_SHIFT) & DMA_ADICR_CBL_MASK, 2u);   /* RXEXIT: a circular source of 4 bytes */
    EXPECT_EQ(rx->ADICR & DMA_ADICR_INCD, DMA_ADICR_INCD);
    EXPECT_EQ(rx->SADR, Vmcu_Addr(&QSPI(MOD)->RXEXIT));
    EXPECT_EQ(tx->CHCFGR & DMA_CHCFGR_TREL_MASK, 4u);
    EXPECT_EQ((tx->CHCFGR >> DMA_CHCFGR_BLKM_SHIFT) & DMA_CHCFGR_BLKM_MASK, 1u);    /* a {BACON, data} pair per move */
    EXPECT_EQ(tx->ADICR & DMA_ADICR_DCBE, DMA_ADICR_DCBE);
    EXPECT_EQ((tx->ADICR >> DMA_ADICR_CBLD_SHIFT) & DMA_ADICR_CBL_MASK, 3u);   /* BACONENTRY, DATAENTRY: a circular destination of 8 bytes */
    EXPECT_EQ(tx->ADICR & DMA_ADICR_INCS, DMA_ADICR_INCS);
    EXPECT_EQ(tx->DADR & ~7u, Vmcu_Addr(&QSPI(MOD)->BACONENTRY));            /* after the kick: back at the circular window start */
    /* the tables are reached by the GLOBAL address, never the local alias (uint32)&p */
    EXPECT_TRUE(rx->DADR >= global_of(rx_table()) && rx->DADR <= global_of(rx_table()) + 4u);
    EXPECT_TRUE(tx->SADR >= global_of(tx_table()) && tx->SADR <= global_of(tx_table()) + 8u * 4u);
    EXPECT_TRUE(tx->SADR >= VMCU_DMA_RAM_GLOBAL && rx->DADR >= VMCU_DMA_RAM_GLOBAL);
    EXPECT_EQ(tx->TSR & DMA_TSR_HTRE, DMA_TSR_HTRE);
    EXPECT_EQ(rx->TSR & DMA_TSR_HTRE, DMA_TSR_HTRE);
    /* the staged table: BACON then data, LAST on the final frame only */
    EXPECT_EQ(tx_table()[0] & QSPI_BACON_LAST, 0u);
    EXPECT_EQ(tx_table()[2] & QSPI_BACON_LAST, 0u);
    EXPECT_EQ(tx_table()[6] & QSPI_BACON_LAST, QSPI_BACON_LAST);
    EXPECT_EQ(tx_table()[1], s_burstTx[0]);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairBurstSeq), SPI_SEQ_OK);
    EXPECT_EQ(rx->CHCSR & DMA_CHCSR_TCOUNT_MASK, 0u);
    EXPECT_EQ(rx->CHCSR & DMA_CHCSR_ICH, 0u);          /* the ISR cleared it */
    EXPECT_EQ(rx_table()[1], s_burstRx[1]);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_NO_DET();
}

static void the_job_ends_on_the_rx_channel_after_the_tx_channel_is_done(void)
{
    int sawTxDoneJobPending = 0, i;
    init_dma();
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    for (i = 0; i < 400 && Spi_GetStatus() == SPI_BUSY; i++) {
        if ((DMA->CH[TXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK) == 0u && Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob) == SPI_JOB_PENDING) {
            sawTxDoneJobPending = 1;   /* the last reply is still on its way: ending on TX-done would lose it */
            EXPECT_TRUE((DMA->CH[RXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK) != 0u);
        }
        Vmcu_RunFor(1u * US);
    }
    EXPECT_EQ(sawTxDoneJobPending, 1);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairBurstSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_NO_DET();
}

/* ---------------------------------------------------------------- the stale TX request */
static void the_stale_tx_request_of_the_first_job_does_not_shift_the_second(void)
{
    int expectFrames;
    init_dma();
    watch_irqs();
    board_seq_setup(3u);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    expectFrames = 1 + 3 + 1;
    EXPECT_EQ(s_frames, expectFrames);                      /* no frame started early or twice */
    EXPECT_EQ(count_src(END_SRC), 3);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_OK);
    /* again: the same sequence on the same channels */
    s_srcN = 0;
    s_frames = 0;
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    wait_idle();
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_EQ(s_frames, 4);
    unwatch_irqs();
    EXPECT_NO_DET();
}

/* the pairs the TX channel has moved minus the replies the RX channel has moved: at most 1 (pair k is moved at the end of
 * frame k - 1). The stale TX request of a job's last frame would add one at the next job's start. */
static void the_tx_channel_never_runs_more_than_one_pair_ahead(void)
{
    int i, lead, maxLead = 0, frames = 0;
    init_dma();
    watch_irqs();
    board_seq_setup(4u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);   /* job 1: one frame, job 2: four, started by the job 1 end */
    for (i = 0; i < 400 && Spi_GetStatus() == SPI_BUSY; i++) {
        const Vmcu_DmaChRegs *tx = &DMA->CH[TXCH], *rx = &DMA->CH[RXCH];
        lead = (int)(tx->CHCFGR & DMA_CHCFGR_TREL_MASK) - (int)(tx->CHCSR & DMA_CHCSR_TCOUNT_MASK) -
               ((int)(rx->CHCFGR & DMA_CHCFGR_TREL_MASK) - (int)(rx->CHCSR & DMA_CHCSR_TCOUNT_MASK));
        if (lead > maxLead) maxLead = lead;
        Vmcu_RunFor(500u);
    }
    frames = s_frames;
    unwatch_irqs();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(frames, 5);
    EXPECT_EQ(maxLead, 1);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_NO_DET();
}

static void the_last_tx_request_waits_in_srr_and_the_next_job_clears_it(void)
{
    init_dma();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(TX_NODE & SRC_SRR, SRC_SRR);                  /* the request after the last frame found HTRE 0 */
    EXPECT_EQ(DMA->CH[TXCH].TSR & DMA_TSR_HTRE, 0u);
    board_seq_setup(3u);                                    /* a 3-frame job: one pair too many would show in TCOUNT */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    EXPECT_EQ(TX_NODE & SRC_SRR, 0u);                       /* CLRR before ECH */
    EXPECT_EQ(DMA->CH[TXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK, (DMA->CH[TXCH].CHCFGR & DMA_CHCFGR_TREL_MASK) - 1u);   /* only the SCH move: the stale request did not move a pair at ECH */
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairBurstSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
}

/* ---------------------------------------------------------------- faults: each ends in the hang timeout */
/* a job that never ends: after 1 ms the main function fails it, reports the runtime error and gives the channels up */
static void expect_dma_hang(Spi_SequenceType seq, Spi_JobType job)
{
    watch_irqs();
    Vmcu_RunFor(500u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(job), SPI_JOB_PENDING);      /* not yet 1 ms */
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_NO_DET();
    Vmcu_RunFor(600u * US);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(job), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(seq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DetSpy_Count(), 1u);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);
    EXPECT_EQ(s_detRuntime, 1);
    EXPECT_EQ(s_detDevelopment, 0);
    EXPECT_EQ(DMA->CH[TXCH].TSR & DMA_TSR_HTRE, 0u);        /* Spi_Hw_DmaAbort */
    EXPECT_EQ(DMA->CH[RXCH].TSR & DMA_TSR_HTRE, 0u);
    unwatch_irqs();
}

/* the unit and the driver work again, first in polling mode, then in DMA mode */
static void expect_recovery(void)
{
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(DetSpy_Count(), 1u);                          /* no second report */
}

static void the_rx_channel_writing_to_the_local_alias_is_a_bus_error_and_the_job_hangs(void)
{
    init_dma();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    VMCU_WRITE32(DMA->CH[RXCH].DADR, Vmcu_Addr(rx_table()));   /* (uint32)&buf: CPU0's local alias */
    expect_dma_hang(SpiConf_SpiSequence_TcanSeq, SpiConf_SpiJob_TcanJob);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_DER, DMA_ERRSR_DER);
    EXPECT_EQ((DMA->ERRSR >> DMA_ERRSR_ERRCH_SHIFT) & DMA_ERRSR_ERRCH_MASK, (uint32_t)RXCH);
    VMCU_WRITE32(DMA->CLRE, DMA_ERRSR_SER | DMA_ERRSR_DER);
    expect_recovery();
}

static void the_tx_channel_reading_from_the_local_alias_is_a_bus_error_and_the_job_hangs(void)
{
    init_dma();
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);   /* pair 0 is moved by the kick: the next one fails */
    VMCU_WRITE32(DMA->CH[TXCH].SADR, Vmcu_Addr(tx_table()) + 8u);
    expect_dma_hang(SpiConf_SpiSequence_PairBurstSeq, SpiConf_SpiJob_PairBurstJob);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_SER, DMA_ERRSR_SER);
    EXPECT_EQ((DMA->ERRSR >> DMA_ERRSR_ERRCH_SHIFT) & DMA_ERRSR_ERRCH_MASK, (uint32_t)TXCH);
    VMCU_WRITE32(DMA->CLRE, DMA_ERRSR_SER | DMA_ERRSR_DER);
    EXPECT_EQ(DMA->ERRSR & (DMA_ERRSR_SER | DMA_ERRSR_DER), 0u);
    expect_recovery();
}

static void a_qspi_node_left_at_tos_cpu0_hangs_the_job(void)
{
    init_dma();
    VMCU_WRITE32(RX_NODE, (uint32_t)RXCH | SRC_SRE);        /* TOS 0: the request goes to the CPU, not to the DMA */
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    expect_dma_hang(SpiConf_SpiSequence_TcanSeq, SpiConf_SpiJob_TcanJob);
    expect_recovery();
}

static void a_tx_node_left_at_tos_cpu0_hangs_the_job(void)
{
    init_dma();
    VMCU_WRITE32(TX_NODE, (uint32_t)TXCH | SRC_SRE);
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    expect_dma_hang(SpiConf_SpiSequence_PairBurstSeq, SpiConf_SpiJob_PairBurstJob);
    expect_recovery();
}

static void an_srpn_that_is_not_the_channel_hangs_the_job(void)
{
    init_dma();
    VMCU_WRITE32(RX_NODE, ((uint32_t)RXCH + 1u) | SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT));   /* the next channel never ran */
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    expect_dma_hang(SpiConf_SpiSequence_TcanSeq, SpiConf_SpiJob_TcanJob);
    expect_recovery();
}

static void a_channel_with_hardware_requests_off_hangs_the_job(void)
{
    init_dma();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    VMCU_WRITE32(DMA->CH[RXCH].TSR, DMA_TSR_DCH);           /* HTRE off after the driver enabled it */
    expect_dma_hang(SpiConf_SpiSequence_TcanSeq, SpiConf_SpiJob_TcanJob);
    expect_recovery();
}

static void a_tx_channel_with_hardware_requests_off_hangs_a_multi_frame_job(void)
{
    init_dma();
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    VMCU_WRITE32(DMA->CH[TXCH].TSR, DMA_TSR_DCH);
    expect_dma_hang(SpiConf_SpiSequence_PairBurstSeq, SpiConf_SpiJob_PairBurstJob);
    expect_recovery();
}

/* an RX-side fault in a 3-frame job: the TX channel still sends every frame, so the RX FIFO holds replies nobody took; the driver
 * drains them all when it gives the job up, or every later job (polling too) would get shifted data with no error */
static void an_rx_fault_in_a_multi_frame_job_leaves_no_stale_replies(void)
{
    init_dma();
    board_seq_setup(3u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    VMCU_WRITE32(DMA->CH[RXCH].TSR, DMA_TSR_DCH);           /* replies stop reaching the receive table, TX goes on */
    expect_dma_hang(SpiConf_SpiSequence_PairBurstSeq, SpiConf_SpiJob_PairBurstJob);
    EXPECT_EQ((QSPI(MOD)->STATUS >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK, 0u);
    expect_recovery();
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);
    board_seq_setup(3u);                                    /* by DMA */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairBurstSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    board_seq_setup(3u);                                    /* by polling */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_PairBurstSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
}

/* ---------------------------------------------------------------- modes */
static void switching_back_to_polling_removes_the_routing_and_works(void)
{
    Vmcu_QspiRegs *q = QSPI(MOD);
    init_dma();
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(q->GLOBALCON1 & (QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN), 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(TX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(SRC->DMACH[RXCH] & SRC_SRE, 0u);
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_QUEUED);   /* polling: nothing moves without the main function */
    run_polling();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(s_srcN, 0);
    EXPECT_EQ(DMA->CH[RXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK, 0u);            /* the DMA did nothing */
    unwatch_irqs();
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_OK);                  /* and back to DMA mode */
    tcan_read_setup();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_tcanSeqEnd, 2u);
}

static void sync_transmit_stays_cpu_driven_in_dma_mode(void)
{
    init_dma();
    watch_irqs();
    tcan_read_setup();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    Vmcu_RunFor(50u * US);
    EXPECT_EQ(s_srcN, 0);                                                   /* no CPU interrupt, no DMA end */
    EXPECT_EQ(DMA->CH[RXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK, 0u);
    EXPECT_EQ(DMA->CH[TXCH].CHCSR & DMA_CHCSR_TCOUNT_MASK, 0u);
    unwatch_irqs();
    tcan_read_setup();                                                      /* an async job after it is not shifted by its requests */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    wait_idle();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(tcan_rx() & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_NO_DET();
}

static void deinit_turns_dma_mode_off(void)
{
    Vmcu_QspiRegs *q = QSPI(MOD);
    init_dma();
    EXPECT_EQ(Spi_DeInit(), E_OK);
    EXPECT_EQ(q->GLOBALCON1 & (QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN), 0u);
    EXPECT_EQ(RX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(TX_NODE & SRC_SRE, 0u);
    EXPECT_EQ(SRC->DMACH[RXCH] & SRC_SRE, 0u);
    EXPECT_EQ(DMA->CH[TXCH].TSR & DMA_TSR_HTRE, 0u);
    EXPECT_EQ(DMA->CH[RXCH].TSR & DMA_TSR_HTRE, 0u);
    EXPECT_EQ(q->GLOBALCON, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(17, async_sequence_completes_in_dma_mode_with_no_main_function_call),
    TLIB_CASE(17, one_cpu_interrupt_per_job_and_none_from_the_qspi_nodes),
    TLIB_CASE(17, sequences_notify_each_job_and_each_sequence_once),
    TLIB_CASE(17, received_data_equals_the_polling_data),
    TLIB_CASE(17, dma_mode_routes_both_requests_to_the_channels_and_the_end_to_the_cpu),
    TLIB_CASE(17, a_job_programs_the_channels_with_global_addresses),
    TLIB_CASE(17, the_job_ends_on_the_rx_channel_after_the_tx_channel_is_done),
    TLIB_CASE(17, the_stale_tx_request_of_the_first_job_does_not_shift_the_second),
    TLIB_CASE(17, the_tx_channel_never_runs_more_than_one_pair_ahead),
    TLIB_CASE(17, the_last_tx_request_waits_in_srr_and_the_next_job_clears_it),
    TLIB_CASE(17, the_rx_channel_writing_to_the_local_alias_is_a_bus_error_and_the_job_hangs),
    TLIB_CASE(17, the_tx_channel_reading_from_the_local_alias_is_a_bus_error_and_the_job_hangs),
    TLIB_CASE(17, a_qspi_node_left_at_tos_cpu0_hangs_the_job),
    TLIB_CASE(17, a_tx_node_left_at_tos_cpu0_hangs_the_job),
    TLIB_CASE(17, an_srpn_that_is_not_the_channel_hangs_the_job),
    TLIB_CASE(17, a_channel_with_hardware_requests_off_hangs_the_job),
    TLIB_CASE(17, a_tx_channel_with_hardware_requests_off_hangs_a_multi_frame_job),
    TLIB_CASE(17, an_rx_fault_in_a_multi_frame_job_leaves_no_stale_replies),
    TLIB_CASE(17, switching_back_to_polling_removes_the_routing_and_works),
    TLIB_CASE(17, sync_transmit_stays_cpu_driven_in_dma_mode),
    TLIB_CASE(17, deinit_turns_dma_mode_off),
};

const Tlib_Suite Suite_SpiDma = { "SpiDma", setup, s_cases, TLIB_COUNT(s_cases) };
