/* test_spi_aurix.c - the Spi driver on the real board: a TCAN2451 on one chip-select line, the L9966 pair (A and B, told
 * apart by their chip address) on another and L9966 C on a third (Bench_Config; the lines are those of the board's SLSOn
 * outputs). The fixture configuration (tests/config/aurix/Mcal.arxml) has one SpiExternalDevice for each of the three lines.
 * Step 0: the fixture fits the board.  Step 9: Spi_Init/Spi_DeInit and the unit's registers.  Step 10: one synchronous
 * TCAN2451 frame.  Step 11: channels, jobs and sequences (IB, EB, the 24-bit two-byte frame, the L9966 pair and burst).
 * Step 12: asynchronous polling across the TCAN2451 and L9966 sequences.
 * Chip facts, each from its data sheet: TCAN2451-Q1 SLLSFO8C 8.3.9 (16-bit frame: ADDRESS[6:0] R/W then one data byte; with
 * SPI_CONFIG.BYTE_CNT 24 bits, address and address + 1), 6.9 (SPI mode 0 at reset, fSCK 4 MHz, 2 MHz in two-byte mode);
 * L9966 DS12459 Rev 10 13.2..13.5 (32-bit in-frame protocol, chip address in bits [31:30], burst mode), 13.3 (CPOL 0,
 * CPHA 1), 5.6 and 16.17 (RST rising gives INIT for the blanking time PB = 160 us, then NORMAL). */
#include "lab_test.h"
#include "spi_test.h"
#include "dev_l9966.h"
#include "dev_tcan2451.h"
#include "Spi.h"
#include "Bench_Cfg.h"

#define TCAN_DEV  SpiConf_SpiExternalDevice_Tcan
#define PAIR_DEV  SpiConf_SpiExternalDevice_L9966Pair
#define C_DEV     SpiConf_SpiExternalDevice_L9966C
#define US        1000ull

/* TCAN2451 16-bit frames: ADDRESS[6:0], R/W (1 = write), data (8.3.9) */
#define TCAN_RD(a)    ((Spi_DataBufferType)(a) << 9)
#define TCAN_WR(a, d) (((Spi_DataBufferType)(a) << 9) | 0x100u | (d))
#define TCAN_DEVICE_ID_0 0x43u   /* 'C' of "C2451", DEVICE_ID at 00h (Table 9-1) */
#define TCAN_DEVICE_ID_1 0x32u   /* '2' */

/* L9966 frames: odd parity on every 16-bit word (13.4), chip address 10b = 0, 11b = 1 (bit 30) */
static int odd(uint32_t w)
{
    unsigned n = 0u;
    w &= 0xFFFFu;
    while (w) { n += w & 1u; w >>= 1; }
    return (int)(n & 1u);
}
static uint16_t lp(uint16_t ins) { return odd(ins) ? ins : (uint16_t)(ins | 1u); }                          /* instruction word, parity in bit 0 */
static uint16_t ld(uint16_t v) { v &= 0x7FFFu; return odd(v) ? v : (uint16_t)(v | 0x8000u); }                /* data word, parity in bit 15 */
#define L_RD(a, reg)    (((Spi_DataBufferType)lp(L9966_INSTR(a, 0u, 1u, reg)) << 16) | ld(0u))
#define L_WR(a, reg, v) (((Spi_DataBufferType)lp(L9966_INSTR(a, 1u, 1u, reg)) << 16) | ld(v))
/* the answer (Table 38): [31:30] undriven (the board's MISO pull decides), 10101b, TRANS_F, address echo, data */
#define L_REPLY(transF, reg, v) (0x2A000000u | ((Spi_DataBufferType)(transF) << 24) | ((Spi_DataBufferType)(reg) << 16) | ld(v))
#define L_MASK 0x3FFFFFFFu
#define L_DEV_ID 0x5Au   /* DEV_ID (13.7) */

uint32_t s_tcanJobEnd, s_tcanSeqEnd, s_boardSeqEnd;   /* also read by test_spi_irq_aurix.c */

/* notifications named in the fixture configuration */
void (*Test_SpiNotifyHook)(int which);   /* step 16 tests: runs inside the notification (0 Tcan job, 1 Tcan sequence, 2 Board sequence) */
void Test_SpiTcanJobEnd(void) { s_tcanJobEnd++; if (Test_SpiNotifyHook != NULL) Test_SpiNotifyHook(0); }
void Test_SpiTcanSeqEnd(void) { s_tcanSeqEnd++; if (Test_SpiNotifyHook != NULL) Test_SpiNotifyHook(1); }
void Test_SpiBoardSeqEnd(void) { s_boardSeqEnd++; if (Test_SpiNotifyHook != NULL) Test_SpiNotifyHook(2); }

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetSpiBench(&Bench_Config);
    Vmcu_Reset();
    Test_SpiNotifyHook = NULL;
    s_tcanJobEnd = s_tcanSeqEnd = s_boardSeqEnd = 0u;
}

/* the chip-select roles of Vmcu_ChipBoard.cs: the wire line of each chip */
enum { R_TCAN = 0, R_PAIR = 1, R_C = 2 };
static uint8_t line_of(int role) { return Bench_Config.chips->cs[role]; }
/* chip address of L9966 idx (0 = A, 1 = B, 2 = C) from its CTRL_CFG strap: 10b or 11b */
static uint8_t addr_of(int idx) { return Bench_Config.chips->ctrlCfgHigh[idx] ? 1u : 0u; }

/* the SPI pins of the board in their function (the Port driver's job in the application), MISO an input */
static void route_pins(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    int r;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    for (r = R_TCAN; r <= R_C; r++) SpiTest_PinFunction(m->cs[line_of(r)], m->csAlt[line_of(r)]);
    SpiTest_PinInput(m->miso);
}

/* the application's part of the L9966 bring-up, with raw pin writes: every RST net driven high, then the blanking time
 * PB after RST rises (160 us at reset, 16.17 Table 69) before the first frame */
static void release_rst_and_wait_pb(void)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    for (n = 0u; n < cb->netCount; n++)
        if (cb->nets[n].kind == VMCU_NET_L9966_RST) SpiTest_PinGpioOut(cb->nets[n].pin, 1);
    Vmcu_RunFor(200u * US);
}

/* the fixture configuration, initialised on wired pins with the L9966 in NORMAL */
static void init_wired(void)
{
    route_pins();
    release_rst_and_wait_pb();
    Spi_Init(&Spi_Config);
}

/* one synchronous frame on an IB channel through a sequence; returns the reply */
static Spi_DataBufferType ib_sync(Spi_ChannelType ch, Spi_SequenceType seq, Spi_DataBufferType frame)
{
    Spi_DataBufferType rx = 0xFFFFFFFFu;
    EXPECT_EQ(Spi_WriteIB(ch, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(seq), E_OK);
    EXPECT_EQ(Spi_ReadIB(ch, &rx), E_OK);
    Vmcu_RunFor(2000u);   /* CS high time before the next frame */
    return rx;
}
static Spi_DataBufferType tcan_sync(Spi_DataBufferType frame) { return ib_sync(SpiConf_SpiChannel_TcanFrame, SpiConf_SpiSequence_TcanSeq, frame); }
static Spi_DataBufferType pair_sync(Spi_DataBufferType frame) { return ib_sync(SpiConf_SpiChannel_L9966Frame, SpiConf_SpiSequence_PairSeq, frame); }
static Spi_DataBufferType c_sync(Spi_DataBufferType frame) { return ib_sync(SpiConf_SpiChannel_L9966Frame, SpiConf_SpiSequence_CSeq, frame); }

/* asynchronous polling: calls Spi_MainFunction_Handling every 2 us until the driver is idle; returns the calls */
static uint32_t run_async(void)
{
    uint32_t calls = 0u;
    while (Spi_GetStatus() == SPI_BUSY && calls < 10000u) {
        Spi_MainFunction_Handling();
        Vmcu_RunFor(2000u);
        calls++;
    }
    return calls;
}

/* like run_async, but stops once the job's result is no longer QUEUED or PENDING */
static void run_async_until_done(Spi_JobType job)
{
    uint32_t calls = 0u;
    while ((Spi_GetJobResult(job) == SPI_JOB_QUEUED || Spi_GetJobResult(job) == SPI_JOB_PENDING) && calls < 10000u) {
        Spi_MainFunction_Handling();
        Vmcu_RunFor(2000u);
        calls++;
    }
}

/* stops the unit so that no frame ever finishes */
static void halt_unit(void)
{
    VMCU_WRITE32(QSPI(Bench_Config.mcu.module)->GLOBALCON, 0u);
}

/* the burst of PairBurstJob: n 16-bit words in one CS window; the reply words land in rx */
static Spi_DataBufferType s_burstTx[8], s_burstRx[8];
static void burst_setup(const Spi_DataBufferType *tx, Spi_NumberOfDataType n)
{
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_L9966Burst, tx, s_burstRx, n), E_OK);
}
/* a burst read of one register of chip idx on the pair line: the instruction word with CLK_MON = 0, then n - 1 empty data words */
static void burst_read_setup(int idx, uint8_t reg, Spi_NumberOfDataType n)
{
    Spi_NumberOfDataType i;
    s_burstTx[0] = lp(L9966_INSTR(addr_of(idx), 0u, 0u, reg));
    for (i = 1u; i < n; i++) s_burstTx[i] = ld(0u);
    burst_setup(s_burstTx, n);
}

static void l9966_pair_is_in_normal(void)
{
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_NORMAL);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_NORMAL);
}

/* ---------------------------------------------------------------- step 0: the fixture fits the board */
static void fixture_fits_the_board(void)
{
    const Spi_ExternalDeviceConfigType *tcan = &Spi_Config.Devices[TCAN_DEV];
    const Spi_ExternalDeviceConfigType *pair = &Spi_Config.Devices[PAIR_DEV];
    const Spi_ExternalDeviceConfigType *c = &Spi_Config.Devices[C_DEV];
    EXPECT_EQ(tcan->CsId, line_of(R_TCAN));
    EXPECT_EQ(pair->CsId, line_of(R_PAIR));
    EXPECT_EQ(c->CsId, line_of(R_C));
    EXPECT_TRUE((line_of(R_TCAN) & 7u) != (line_of(R_PAIR) & 7u));   /* the QSPI has one ECON per line & 7 */
    EXPECT_TRUE((line_of(R_TCAN) & 7u) != (line_of(R_C) & 7u));
    EXPECT_TRUE((line_of(R_PAIR) & 7u) != (line_of(R_C) & 7u));
    /* TCAN2451: mode 0 (CPOL 0, CPHA 0), fSCK at most 4 MHz, 2 MHz in the two-byte mode the TcanWide channel uses (6.9) */
    EXPECT_EQ(tcan->Cpol, 0u);
    EXPECT_EQ(tcan->Cpha, 0u);
    EXPECT_TRUE(tcan->BaudrateHz <= 2000000u);
    /* L9966: CPOL 0, CPHA 1, fSPICLK at most 10 MHz (13.3, 13.6 Table 39) */
    EXPECT_EQ(pair->Cpol, 0u);
    EXPECT_EQ(pair->Cpha, 1u);
    EXPECT_TRUE(pair->BaudrateHz <= 10000000u);
    EXPECT_EQ(c->Cpol, 0u);
    EXPECT_EQ(c->Cpha, 1u);
    EXPECT_TRUE(c->BaudrateHz <= 10000000u);
    EXPECT_EQ(Spi_Config.MisoSelect, Bench_Config.mcu.misoSelect);
    EXPECT_EQ(Spi_Config.Module, Bench_Config.mcu.module);
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_TcanFrame].DataWidth, 16u);    /* ADDRESS, R/W, one data byte */
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_TcanWide].DataWidth, 24u);     /* two-byte access */
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_L9966Frame].DataWidth, 32u);   /* the in-frame protocol */
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_L9966Burst].DataWidth, 16u);   /* burst words */
}

static void ib_channels_get_their_own_part_of_the_pool(void)
{
    const Spi_ChannelConfigType *ch = Spi_Config.Channels;
    EXPECT_EQ(ch[SpiConf_SpiChannel_TcanFrame].IbOffset, 0u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_TcanWide].IbOffset, 1u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_L9966Frame].IbOffset, 2u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_L9966Burst].BufferType, SPI_EB);
    EXPECT_EQ(ch[SpiConf_SpiChannel_L9966Burst].Length, 8u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_TcanFrame].DefaultData, 0u);   /* an empty frame reads DEVICE_ID */
}

static void jobs_and_sequences_follow_the_arxml_order(void)
{
    const Spi_JobConfigType *burst = &Spi_Config.Jobs[SpiConf_SpiJob_PairBurstJob];
    const Spi_SequenceConfigType *board = &Spi_Config.Sequences[SpiConf_SpiSequence_BoardSeq];
    const Spi_SequenceConfigType *locked = &Spi_Config.Sequences[SpiConf_SpiSequence_BoardLockedSeq];
    EXPECT_EQ(burst->ChannelCount, 1u);
    EXPECT_EQ(burst->Channels[0], SpiConf_SpiChannel_L9966Burst);
    EXPECT_EQ(burst->Device, PAIR_DEV);
    EXPECT_EQ(Spi_Config.Jobs[SpiConf_SpiJob_CJob].Device, C_DEV);
    EXPECT_EQ(Spi_Config.Jobs[SpiConf_SpiJob_TcanWideJob].Device, TCAN_DEV);
    EXPECT_EQ(board->JobCount, 2u);
    EXPECT_EQ(board->Jobs[0], SpiConf_SpiJob_PairJob);
    EXPECT_EQ(board->Jobs[1], SpiConf_SpiJob_PairBurstJob);
    EXPECT_TRUE(board->Interruptible);
    EXPECT_TRUE(!locked->Interruptible);
    EXPECT_EQ(locked->JobCount, 2u);
    EXPECT_TRUE(Spi_Config.Jobs[SpiConf_SpiJob_TcanJob].EndNotification == Test_SpiTcanJobEnd);
    EXPECT_TRUE(board->EndNotification == Test_SpiBoardSeqEnd);
}

/* ---------------------------------------------------------------- step 9: Spi_Init and Spi_DeInit */
static void init_checks_its_pointer_and_runs_once(void)
{
    Spi_Init(NULL_PTR);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_INIT, SPI_E_PARAM_POINTER);
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    Spi_Init(&Spi_Config);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED);
}

static void calls_before_init_report_uninit(void)
{
    Spi_DataBufferType d[3] = { 0u, 0u, 0u };
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);   /* GetStatus is the one call allowed before init */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_DEINIT, SPI_E_UNINIT);
}

static void results_start_ok_and_polling_is_the_only_async_mode(void)
{
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(Spi_SetAsyncMode((Spi_AsyncModeType)2), E_NOT_OK);   /* no such mode (interrupt mode is step 16) */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetHWUnitStatus(1u), SPI_UNINIT);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_CJob + 1u), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_PARAM_JOB);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardLockedSeq + 1u), SPI_SEQ_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_SEQUENCE_RESULT, SPI_E_PARAM_SEQ);
}

/* SSOC enables the chip-select line of each of the three devices; ECON[line & 7] holds its baud fields and mode */
static void init_sets_up_the_unit(void)
{
    Vmcu_QspiRegs *q = QSPI(Bench_Config.mcu.module);
    uint8_t d;
    uint32_t ssoc = 0u;
    Spi_Init(&Spi_Config);
    EXPECT_EQ(VMCU_READ32(q->PISEL) & QSPI_PISEL_MRIS_MASK, Bench_Config.mcu.misoSelect);
    for (d = 0u; d < 3u; d++) {
        const Spi_ExternalDeviceConfigType *dev = &Spi_Config.Devices[d];
        /* TCAN2451: mode 0 so CPH = 1 (latch on the leading edge); L9966: CPHA 1 so CPH = 0 */
        EXPECT_EQ(VMCU_READ32(q->ECON[dev->CsId & 7u]), dev->HwTiming | (dev->Cpha == 0u ? QSPI_ECON_CPH : 0u));
        ssoc |= QSPI_SSOC_OEN(dev->CsId);                      /* the CS lines are driven, active low */
    }
    EXPECT_EQ(VMCU_READ32(q->SSOC), ssoc);
    EXPECT_EQ(VMCU_READ32(q->SSOC), QSPI_SSOC_OEN(line_of(R_TCAN)) | QSPI_SSOC_OEN(line_of(R_PAIR)) | QSPI_SSOC_OEN(line_of(R_C)));
    EXPECT_EQ(VMCU_READ32(q->GLOBALCON), QSPI_GLOBALCON_EN);   /* master, TQ 0, running */
}

static void deinit_returns_the_unit_to_reset(void)
{
    Vmcu_QspiRegs *q = QSPI(Bench_Config.mcu.module);
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_DeInit(), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
    EXPECT_EQ(VMCU_READ32(q->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(q->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(q->PISEL), 0u);
    Spi_Init(&Spi_Config);   /* and it can start again */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
}

/* ---------------------------------------------------------------- step 10: one synchronous frame */
static void sync_reads_the_tcan_device_id(void)
{
    uint8_t global;
    Spi_DataBufferType rx;
    init_wired();
    global = DevTcan_Reg(TCAN_REG_INT_GLOBAL);   /* the answer to the command byte: PWRON is pending */
    rx = tcan_sync(TCAN_RD(TCAN_REG_DEVICE_ID));
    EXPECT_EQ(rx & 0xFFu, TCAN_DEVICE_ID_0);     /* "C2451": 'C' */
    EXPECT_EQ((rx >> 8) & 0xFFu, global);
    EXPECT_EQ(tcan_sync(TCAN_RD(TCAN_REG_DEVICE_ID + 1u)) & 0xFFu, TCAN_DEVICE_ID_1);   /* '2' */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_NO_DET();
}

static void sync_frame_meets_the_tcan_timing(void)
{
    init_wired();
    (void)tcan_sync(TCAN_WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x5Au);
    EXPECT_EQ(tcan_sync(TCAN_RD(TCAN_REG_SCRATCH_PAD)) & 0xFFu, 0x5Au);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_SPIERR, 0u);   /* no SPIERR: mode, SCLK, lead and trail all fit */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void sync_transmit_calls_no_notification(void)
{
    init_wired();
    (void)tcan_sync(TCAN_RD(TCAN_REG_DEVICE_ID));
    EXPECT_EQ(s_tcanJobEnd, 0u);
    EXPECT_EQ(s_tcanSeqEnd, 0u);
}

static void sync_wait_gives_up_on_a_stopped_unit(void)
{
    Spi_DataBufferType frame = TCAN_RD(TCAN_REG_DEVICE_ID);
    init_wired();
    halt_unit();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_NOT_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);   /* the driver is free again */
}

static void sync_transmit_checks_the_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_BoardLockedSeq + 1u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ);
}

/* ---------------------------------------------------------------- step 11: channels, jobs, sequences */
static void buffer_calls_check_their_channel(void)
{
    Spi_DataBufferType d[32] = { 0u };
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Burst, d), E_NOT_OK);   /* L9966Burst is an EB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_TcanFrame, d, d, 1u), E_NOT_OK);   /* TcanFrame is an IB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_L9966Burst + 1u, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, NULL_PTR), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_POINTER);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_L9966Burst, d, d, 0u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_L9966Burst, d, d, 9u), E_NOT_OK);   /* SpiEbMaxLength 8 */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
}

static void write_ib_without_data_sends_the_default_data(void)
{
    Spi_DataBufferType junk = TCAN_WR(TCAN_REG_SCRATCH_PAD, 0x55u), rx = 0xFFFFFFFFu;
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &junk), E_OK);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, NULL_PTR), E_OK);   /* back to SpiDefaultData 0: read DEVICE_ID */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, &rx), E_OK);
    EXPECT_EQ(rx & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);   /* the junk write never went out */
}

/* the two L9966 of the pair share one chip-select line; the chip address in each frame (10b / 11b, from CTRL_CFG) tells them apart */
static void the_pair_is_told_apart_by_chip_address(void)
{
    init_wired();
    l9966_pair_is_in_normal();
    EXPECT_EQ(pair_sync(L_RD(addr_of(0), L9966_REG_DEV_ID)) & L_MASK, L_REPLY(0u, L9966_REG_DEV_ID, L_DEV_ID));
    EXPECT_EQ(pair_sync(L_RD(addr_of(1), L9966_REG_DEV_ID)) & L_MASK, L_REPLY(0u, L9966_REG_DEV_ID, L_DEV_ID));
    EXPECT_TRUE(addr_of(0) != addr_of(1));
    (void)pair_sync(L_WR(addr_of(1), L9966_REG_CURR_SRC_CTRL(1), 0x0155u));   /* a write for B reaches B only */
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(1)), 0x0155u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);          /* the reset value */
    (void)pair_sync(L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(2), 0x0222u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(2)), 0x0222u);
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(2)), 0x0030u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void chip_c_answers_on_its_own_line(void)
{
    init_wired();
    EXPECT_EQ(c_sync(L_RD(addr_of(2), L9966_REG_DEV_ID)) & L_MASK, L_REPLY(0u, L9966_REG_DEV_ID, L_DEV_ID));
    (void)c_sync(L_WR(addr_of(2), L9966_REG_CURR_SRC_CTRL(1), 0x0111u));
    EXPECT_EQ(DevL9966_Reg(2u, L9966_REG_CURR_SRC_CTRL(1)), 0x0111u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);   /* the pair never saw it */
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
}

/* an EB channel in one CS window: a burst write of three registers, then a burst read of them (13.5) */
static void l9966_burst_write_then_burst_read_through_an_eb_channel(void)
{
    Spi_DataBufferType w[4];
    init_wired();
    w[0] = lp(L9966_INSTR(addr_of(0), 1u, 0u, L9966_REG_CURR_SRC_CTRL(1)));   /* CLK_MON = 0: burst */
    w[1] = ld(0x0101u);
    w[2] = ld(0x0202u);
    w[3] = ld(0x0303u);
    burst_setup(w, 4u);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0101u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(2)), 0x0202u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(3)), 0x0303u);
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    Vmcu_RunFor(2000u);
    burst_read_setup(0, L9966_REG_CURR_SRC_CTRL(1), 4u);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_OK);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(0x0101u));   /* word i + 1 carries register start + i */
    EXPECT_EQ(s_burstRx[2], (Spi_DataBufferType)ld(0x0202u));
    EXPECT_EQ(s_burstRx[3], (Spi_DataBufferType)ld(0x0303u));
    Vmcu_RunFor(2000u);
    EXPECT_EQ(pair_sync(L_RD(addr_of(0), L9966_REG_DEV_ID)) >> 24 & 1u, 0u);   /* TRANS_F clear: both accesses were valid */
}

/* a 24-bit frame: with SPI_CONFIG.BYTE_CNT = 1 every access is address and address + 1 (8.3.9, two-byte mode; 2 MHz at most) */
static void tcan_two_byte_frame_of_24_bits(void)
{
    Spi_DataBufferType rx = 0u, w = 0u;
    init_wired();
    (void)tcan_sync(TCAN_WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SPI_CONFIG) & TCAN_SPI_BYTE_CNT, TCAN_SPI_BYTE_CNT);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanWide, &w), E_OK);   /* read 00h, 01h */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanWideSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanWide, &rx), E_OK);
    EXPECT_EQ(rx & 0xFFFFu, (TCAN_DEVICE_ID_0 << 8) | TCAN_DEVICE_ID_1);
    Vmcu_RunFor(2000u);
    w = (TCAN_WR(TCAN_REG_SCRATCH_PAD, 0x11u) << 8) | 0x22u;       /* 0Fh = 11h and 10h = 22h in one frame */
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanWide, &w), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanWideSeq), E_OK);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x11u);
    EXPECT_EQ(DevTcan_Reg(0x10u), 0x22u);
    Vmcu_RunFor(2000u);
    w = (TCAN_WR(TCAN_REG_SPI_CONFIG, 0u) << 8);                     /* back to the one-byte mode */
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanWide, &w), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanWideSeq), E_OK);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SPI_CONFIG) & TCAN_SPI_BYTE_CNT, 0u);
    EXPECT_EQ(tcan_sync(TCAN_RD(TCAN_REG_SCRATCH_PAD)) & 0xFFu, 0x11u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_SPIERR, 0u);   /* every frame had the right length and speed */
}

/* ---------------------------------------------------------------- step 12: asynchronous polling */
static void async_moves_only_in_the_main_function(void)
{
    Spi_DataBufferType frame = TCAN_RD(TCAN_REG_DEVICE_ID), rx = 0xFFFFFFFFu;
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &frame), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_QUEUED);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);   /* queued, not on the unit yet */
    Vmcu_RunFor(100000u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_QUEUED);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_BUSY);
    EXPECT_TRUE(run_async() > 0u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, &rx), E_OK);
    EXPECT_EQ(rx & 0xFFu, TCAN_DEVICE_ID_0);
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
}

static void higher_priority_job_goes_first(void)
{
    Spi_DataBufferType frame = L_RD(addr_of(2), L9966_REG_DEV_ID);
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &frame), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_CSeq), E_OK);       /* priority 0, started first */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);    /* priority 3 */
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_CJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_CJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_CSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
}

/* BoardSeq (a write frame to chip A, then a burst read of DEV_ID) is interruptible: the TCAN job (priority 3) goes between its jobs */
static void interruptible_sequence_lets_a_higher_job_in(void)
{
    Spi_DataBufferType wr = L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(1), 0x0123u);
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &wr), E_OK);
    burst_read_setup(0, L9966_REG_DEV_ID, 2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    Spi_MainFunction_Handling();   /* PairJob on the unit */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_TcanJob);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_PENDING);   /* started in the call that ended the TCAN job */
    EXPECT_EQ(s_tcanJobEnd, 1u);
    EXPECT_EQ(s_boardSeqEnd, 0u);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_boardSeqEnd, 1u);
    EXPECT_EQ(s_tcanSeqEnd, 1u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0123u);
    EXPECT_EQ(s_burstRx[1], (Spi_DataBufferType)ld(L_DEV_ID));
}

/* BoardLockedSeq has the same jobs but is not interruptible: the TCAN job waits for both */
static void non_interruptible_sequence_keeps_the_unit(void)
{
    Spi_DataBufferType wr = L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(1), 0x0124u);
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &wr), E_OK);
    burst_read_setup(0, L9966_REG_DEV_ID, 2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardLockedSeq), E_OK);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_TcanSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_PairJob);
    Spi_MainFunction_Handling();   /* the burst job already got the unit in the call that ended PairJob; this call moves one more frame */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_TcanJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardLockedSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_TcanSeq), SPI_SEQ_OK);
}

static void a_job_belongs_to_one_pending_sequence(void)
{
    init_wired();
    burst_read_setup(0, L9966_REG_DEV_ID, 2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    DetSpy_Reset();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_PairBurstSeq), E_NOT_OK);   /* shares PairBurstJob */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_NOT_OK);   /* not while a transmission runs */
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
}

static void cancel_a_queued_sequence(void)
{
    Spi_DataBufferType wr = L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(1), 0x0155u);
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &wr), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    Spi_Cancel(SpiConf_SpiSequence_BoardSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);   /* nothing was sent */
}

/* the job on the unit finishes; the rest of the sequence is never sent and no notification comes */
static void cancel_lets_the_running_job_finish(void)
{
    Spi_DataBufferType wr = L_WR(addr_of(0), L9966_REG_CURR_SRC_CTRL(1), 0x0101u);
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &wr), E_OK);
    burst_read_setup(0, L9966_REG_DEV_ID, 2u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_BoardSeq), E_OK);
    Spi_MainFunction_Handling();   /* PairJob on the unit */
    Spi_Cancel(SpiConf_SpiSequence_BoardSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_PENDING);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_BoardSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_PairBurstJob), SPI_JOB_OK);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0101u);   /* the write went out */
    EXPECT_EQ(s_boardSeqEnd, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_board),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
    TLIB_CASE(9, init_checks_its_pointer_and_runs_once),
    TLIB_CASE(9, calls_before_init_report_uninit),
    TLIB_CASE(9, results_start_ok_and_polling_is_the_only_async_mode),
    TLIB_CASE(9, init_sets_up_the_unit),
    TLIB_CASE(9, deinit_returns_the_unit_to_reset),
    TLIB_CASE(10, sync_reads_the_tcan_device_id),
    TLIB_CASE(10, sync_frame_meets_the_tcan_timing),
    TLIB_CASE(10, sync_transmit_calls_no_notification),
    TLIB_CASE(10, sync_wait_gives_up_on_a_stopped_unit),
    TLIB_CASE(10, sync_transmit_checks_the_sequence),
    TLIB_CASE(11, buffer_calls_check_their_channel),
    TLIB_CASE(11, write_ib_without_data_sends_the_default_data),
    TLIB_CASE(11, the_pair_is_told_apart_by_chip_address),
    TLIB_CASE(11, chip_c_answers_on_its_own_line),
    TLIB_CASE(11, l9966_burst_write_then_burst_read_through_an_eb_channel),
    TLIB_CASE(11, tcan_two_byte_frame_of_24_bits),
    TLIB_CASE(12, async_moves_only_in_the_main_function),
    TLIB_CASE(12, higher_priority_job_goes_first),
    TLIB_CASE(12, interruptible_sequence_lets_a_higher_job_in),
    TLIB_CASE(12, non_interruptible_sequence_keeps_the_unit),
    TLIB_CASE(12, a_job_belongs_to_one_pending_sequence),
    TLIB_CASE(12, cancel_a_queued_sequence),
    TLIB_CASE(12, cancel_lets_the_running_job_finish),
};

const Tlib_Suite Suite_Spi = { "Spi", setup, s_cases, TLIB_COUNT(s_cases) };
