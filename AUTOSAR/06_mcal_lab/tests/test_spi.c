/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers.  Step 10: one synchronous SBC frame.
 * Step 11: channels, jobs and sequences (IB and EB, CS held across a job).  Step 12: asynchronous polling. */
#include "lab_test.h"
#include "spi_test.h"
#include "Spi.h"
#include "Bench_Cfg.h"

#define SBC_DEV SpiConf_SpiExternalDevice_Sbc
#define EE_DEV  SpiConf_SpiExternalDevice_Eeprom
#define SBC_RD(a) ((Spi_DataBufferType)(a) << 8)
#define SBC_WR(a, d) (0x8000u | ((Spi_DataBufferType)(a) << 8) | (d))
#define EE_WRITE 0x02u
#define EE_READ  0x03u
#define EE_RDSR  0x05u
#define EE_WIP   0x01u
#define EE_WEL   0x02u

static uint32_t s_sbcJobEnd, s_sbcSeqEnd, s_eeSeqEnd;

/* notifications named in the fixture configuration */
void Test_SpiSbcJobEnd(void) { s_sbcJobEnd++; }
void Test_SpiSbcSeqEnd(void) { s_sbcSeqEnd++; }
void Test_SpiEeSeqEnd(void) { s_eeSeqEnd++; }

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetSpiBench(&Bench_Config);
    Vmcu_Reset();
    s_sbcJobEnd = s_sbcSeqEnd = s_eeSeqEnd = 0u;
}

/* the SPI pins of the variant in their function (the Port driver's job in the application), MISO an input */
static void route_pins(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    SpiTest_PinFunction(m->cs[0], m->csAlt[0]);
    SpiTest_PinFunction(m->cs[1], m->csAlt[1]);
    SpiTest_PinInput(m->miso);
}

/* the fixture configuration, initialised on wired pins */
static void init_wired(void)
{
    route_pins();
    Spi_Init(&Spi_Config);
}

/* one synchronous SBC frame: returns the reply (the answer to the previous frame) */
static Spi_DataBufferType sbc_sync(Spi_DataBufferType frame)
{
    Spi_DataBufferType rx = 0xFFFFu;
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, &rx), E_OK);
    Vmcu_RunFor(2000u);   /* CS high time before the next frame */
    return rx;
}

/* the command bytes of an EEPROM access: instruction and a 2-byte address (EE-A) */
static void ee_cmd(uint8 instruction, uint16 addr)
{
    Spi_DataBufferType cmd[3];
    cmd[0] = instruction;
    cmd[1] = (Spi_DataBufferType)(addr >> 8);
    cmd[2] = (Spi_DataBufferType)(addr & 0xFFu);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeCmd, cmd), E_OK);
}

/* the EEPROM status register, read with RDSR through the EeStatus IB channel */
static uint8 ee_status(void)
{
    Spi_DataBufferType tx[2] = { EE_RDSR, 0x00u }, rx[2] = { 0u, 0u };
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeStatus, tx), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeStatusSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeStatus, rx), E_OK);
    return (uint8)rx[1];
}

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
#if defined(VMCU_AURIX)
    VMCU_WRITE32(QSPI(Bench_Config.mcu.module)->GLOBALCON, 0u);
#else
    VMCU_MODIFY32(DSPI_0->MCR, DSPI_MCR_HALT, DSPI_MCR_HALT);
#endif
}

static void fixture_fits_the_bench(void)
{
    const Spi_ExternalDeviceConfigType *sbc = &Spi_Config.Devices[SBC_DEV];
    const Spi_ExternalDeviceConfigType *ee = &Spi_Config.Devices[EE_DEV];
    EXPECT_EQ(sbc->CsId, Bench_Config.sbcCs);
    EXPECT_EQ(sbc->Cpol, Bench_Config.sbc.cpol);
    EXPECT_EQ(sbc->Cpha, Bench_Config.sbc.cpha);
    EXPECT_TRUE(sbc->BaudrateHz <= Bench_Config.sbc.sclkMaxHz);
    EXPECT_EQ(ee->CsId, Bench_Config.eepromCs);
    EXPECT_EQ(ee->Cpol, 0u);   /* the EEPROM takes mode 0 or 3 */
    EXPECT_EQ(ee->Cpha, 0u);
    EXPECT_TRUE(ee->BaudrateHz <= Bench_Config.eeprom.sclkMaxHz);
    EXPECT_EQ(Spi_Config.MisoSelect, Bench_Config.mcu.misoSelect);
    EXPECT_EQ(Spi_Config.Module, Bench_Config.mcu.module);
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame].DataWidth, Bench_Config.sbc.frameBits);
}

static void ib_channels_get_their_own_part_of_the_pool(void)
{
    const Spi_ChannelConfigType *ch = Spi_Config.Channels;
    EXPECT_EQ(ch[SpiConf_SpiChannel_SbcFrame].IbOffset, 0u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeCmd].IbOffset, 1u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeStatus].IbOffset, 4u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeWren].IbOffset, 6u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeData].BufferType, SPI_EB);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeWren].DefaultData, 0x06u);   /* WREN is sent from the default data */
}

static void jobs_and_sequences_follow_the_arxml_order(void)
{
    const Spi_JobConfigType *access = &Spi_Config.Jobs[SpiConf_SpiJob_EeAccessJob];
    const Spi_SequenceConfigType *write = &Spi_Config.Sequences[SpiConf_SpiSequence_EeWriteSeq];
    EXPECT_EQ(access->ChannelCount, 2u);
    EXPECT_EQ(access->Channels[0], SpiConf_SpiChannel_EeCmd);
    EXPECT_EQ(access->Channels[1], SpiConf_SpiChannel_EeData);
    EXPECT_EQ(access->Device, EE_DEV);
    EXPECT_EQ(write->JobCount, 2u);
    EXPECT_EQ(write->Jobs[0], SpiConf_SpiJob_EeWrenJob);
    EXPECT_EQ(write->Jobs[1], SpiConf_SpiJob_EeAccessJob);
    EXPECT_TRUE(write->Interruptible);
    EXPECT_TRUE(Spi_Config.Jobs[SpiConf_SpiJob_SbcJob].EndNotification == Test_SpiSbcJobEnd);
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
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_DEINIT, SPI_E_UNINIT);
}

static void results_start_ok_and_polling_is_the_only_async_mode(void)
{
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_NOT_OK);   /* lab: arrives with milestone 3 */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetHWUnitStatus(1u), SPI_UNINIT);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob + 1u), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_PARAM_JOB);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteLockedSeq + 1u), SPI_SEQ_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_SEQUENCE_RESULT, SPI_E_PARAM_SEQ);
}

static void init_sets_up_the_unit(void)
{
    Spi_Init(&Spi_Config);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->PISEL) & QSPI_PISEL_MRIS_MASK, Bench_Config.mcu.misoSelect);
    /* SBC: mode 1 (CPHA 1) so CPH = 0; EEPROM: mode 0 so CPH = 1 (latch on the leading edge) */
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->ECON[0]), Spi_Config.Devices[SBC_DEV].HwTiming);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->ECON[1]), Spi_Config.Devices[EE_DEV].HwTiming | QSPI_ECON_CPH);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->SSOC), QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));   /* both CS driven, active low */
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->GLOBALCON), QSPI_GLOBALCON_EN);                     /* master, TQ 0, running */
#else
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]) & SIUL2_IMCR_SSS_MASK, Bench_Config.mcu.misoSelect);
    EXPECT_TRUE((VMCU_READ32(DSPI_0->MCR) & DSPI_MCR_MSTR) != 0u);
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & (DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u)), DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u));
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & (DSPI_MCR_HALT | DSPI_MCR_MDIS), 0u);
#endif
}

static void deinit_returns_the_unit_to_reset(void)
{
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_DeInit(), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->PISEL), 0u);
#else
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_RESET);
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]), 0u);
#endif
    Spi_Init(&Spi_Config);   /* and it can start again */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
}

/* ---------------------------------------------------------------- step 10: one synchronous frame */
static void sync_reads_the_sbc_device_id(void)
{
    init_wired();
    EXPECT_EQ(sbc_sync(SBC_RD(SBC_REG_DEV_ID)), 0x0000u);   /* the SBC answers one frame late */
    EXPECT_EQ(sbc_sync(SBC_RD(SBC_REG_DEV_ID)), Bench_Config.sbc.devId);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_NO_DET();
}

static void sync_frame_meets_the_sbc_timing(void)
{
    init_wired();
    (void)sbc_sync(SBC_WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_NORMAL);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);   /* no SPIERR: mode, SCLK, lead and trail all fit */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void sync_transmit_calls_no_notification(void)
{
    init_wired();
    (void)sbc_sync(SBC_RD(SBC_REG_DEV_ID));
    EXPECT_EQ(s_sbcJobEnd, 0u);
    EXPECT_EQ(s_sbcSeqEnd, 0u);
}

static void sync_wait_gives_up_on_a_stopped_unit(void)
{
    Spi_DataBufferType frame = SBC_RD(SBC_REG_DEV_ID);
    init_wired();
    halt_unit();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);   /* the driver is free again */
}

static void sync_transmit_checks_the_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteLockedSeq + 1u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ);
}

/* ---------------------------------------------------------------- step 11: channels, jobs, sequences */
static void buffer_calls_check_their_channel(void)
{
    Spi_DataBufferType d[32] = { 0u };
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeData, d), E_NOT_OK);   /* EeData is an EB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_SbcFrame, d, d, 1u), E_NOT_OK);   /* SbcFrame is an IB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeWren + 1u, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, NULL_PTR), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_POINTER);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, d, d, 0u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, d, d, 33u), E_NOT_OK);   /* SpiEbMaxLength 32 */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
}

static void write_ib_without_data_sends_the_default_data(void)
{
    Spi_DataBufferType junk = SBC_WR(SBC_REG_MODE, 7u);   /* an invalid mode: would set SPIERR */
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &junk), E_OK);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, NULL_PTR), E_OK);   /* back to SpiDefaultData 0: read DEV_ID */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
}

/* EeWriteSeq = WREN job (EeWren from its default data 0x06) + access job (EeCmd IB + EeData EB in one CS window) */
static void eeprom_page_write_and_read_back(void)
{
    static const Spi_DataBufferType data[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    Spi_DataBufferType got[4] = { 0u, 0u, 0u, 0u };
    uint8 i;
    init_wired();
    ee_cmd(EE_WRITE, 0x0040u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, data, NULL_PTR, 4u), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    for (i = 0u; i < 4u; i++) EXPECT_EQ(DevEeprom_Peek(0x0040u + i), data[i]);
    ee_cmd(EE_READ, 0x0040u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, NULL_PTR, got, 4u), E_OK);   /* no source: sends 0xFF */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeReadSeq), E_OK);
    for (i = 0u; i < 4u; i++) EXPECT_EQ(got[i], data[i]);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void eeprom_status_shows_the_write_cycle(void)
{
    static const Spi_DataBufferType one = 0x5Au;
    init_wired();
    EXPECT_EQ(ee_status(), 0u);
    ee_cmd(EE_WRITE, 0x0100u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(ee_status() & EE_WIP, EE_WIP);   /* busy writing */
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    EXPECT_EQ(ee_status(), 0u);                /* done, WEL cleared by the write */
    EXPECT_EQ(DevEeprom_Peek(0x0100u), 0x5Au);
}

/* SBC-B style frames: 24 bits with a CRC-8, one buffer element per frame (DSPI sends them as 8 + 16 bits) */
static void sbc_crc_frame_of_24_bits(void)
{
    static Vmcu_SpiBench crcBench;
    static const Spi_ChannelType chans[1] = { 0u };
    static const Spi_JobType jobs[1] = { 0u };
    static Spi_ChannelConfigType ch;
    static Spi_JobConfigType job;
    static Spi_SequenceConfigType seq;
    static Spi_ConfigType cfg;
    Spi_DataBufferType tx, rx = 0u;
    crcBench = Bench_Config;
    crcBench.sbc.crc = 1u;
    crcBench.sbc.frameBits = 24u;
    crcBench.sbc.crcPoly = 0x1Du;
    crcBench.sbc.crcInit = 0xFFu;
    Vmcu_SetSpiBench(&crcBench);
    Vmcu_Reset();
    ch = Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame];
    ch.DataWidth = 24u;
    job = Spi_Config.Jobs[SpiConf_SpiJob_SbcJob];
    job.Channels = chans;
    job.ChannelCount = 1u;
    job.EndNotification = NULL_PTR;
    seq = Spi_Config.Sequences[SpiConf_SpiSequence_SbcSeq];
    seq.Jobs = jobs;
    seq.JobCount = 1u;
    seq.EndNotification = NULL_PTR;
    cfg = Spi_Config;
    cfg.Channels = &ch;
    cfg.ChannelCount = 1u;
    cfg.Jobs = &job;
    cfg.JobCount = 1u;
    cfg.Sequences = &seq;
    cfg.SequenceCount = 1u;
    route_pins();
    Spi_Init(&cfg);
    tx = (SBC_RD(SBC_REG_DEV_ID) << 8) | DevSbc_Crc8(0x00u, 0x00u);
    EXPECT_EQ(Spi_WriteIB(0u, &tx), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(0u), E_OK);
    Vmcu_RunFor(2000u);
    EXPECT_EQ(Spi_SyncTransmit(0u), E_OK);
    EXPECT_EQ(Spi_ReadIB(0u, &rx), E_OK);
    EXPECT_EQ(rx, ((Spi_DataBufferType)Bench_Config.sbc.devId << 8) | DevSbc_Crc8(0x00u, Bench_Config.sbc.devId));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);   /* no CRCERR, no SPIERR */
}

/* ---------------------------------------------------------------- step 12: asynchronous polling */
static void async_moves_only_in_the_main_function(void)
{
    Spi_DataBufferType frame = SBC_RD(SBC_REG_DEV_ID), rx = 0xFFFFu;
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);   /* queued, not on the unit yet */
    Vmcu_RunFor(100000u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_BUSY);
    EXPECT_TRUE(run_async() > 0u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, &rx), E_OK);
    EXPECT_EQ(rx, 0u);
    EXPECT_EQ(s_sbcJobEnd, 1u);
    EXPECT_EQ(s_sbcSeqEnd, 1u);
}

static void higher_priority_job_goes_first(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeStatusSeq), E_OK);   /* priority 0, started first */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);        /* priority 3 */
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeStatusSeq), SPI_SEQ_OK);
}

/* EeWriteSeq is interruptible: the SBC job (priority 3) goes between its WREN and access jobs */
static void interruptible_sequence_lets_a_higher_job_in(void)
{
    static const Spi_DataBufferType one = 0x77u;
    init_wired();
    ee_cmd(EE_WRITE, 0x0200u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_MainFunction_Handling();   /* WREN on the unit */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_SbcJob);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_PENDING);   /* started in the call that ended the SBC job */
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_eeSeqEnd, 1u);
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    EXPECT_EQ(DevEeprom_Peek(0x0200u), 0x77u);
}

/* EeWriteLockedSeq has the same jobs but is not interruptible: the SBC job waits for both */
static void non_interruptible_sequence_keeps_the_unit(void)
{
    static const Spi_DataBufferType one = 0x78u;
    init_wired();
    ee_cmd(EE_WRITE, 0x0200u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteLockedSeq), E_OK);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_EeWrenJob);
    Spi_MainFunction_Handling();   /* the access job already got the unit in the call that ended WREN; this call moves one more frame */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteLockedSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
}

static void a_job_belongs_to_one_pending_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    DetSpy_Reset();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeReadSeq), E_NOT_OK);   /* shares EeAccessJob */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_NOT_OK);   /* not while a transmission runs */
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
}

static void cancel_a_queued_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_Cancel(SpiConf_SpiSequence_EeWriteSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DevEeprom_Status() & EE_WEL, 0u);   /* nothing was sent */
}

/* the job on the unit finishes; the rest of the sequence is never sent and no notification comes */
static void cancel_lets_the_running_job_finish(void)
{
    init_wired();
    ee_cmd(EE_WRITE, 0x0300u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_MainFunction_Handling();   /* WREN on the unit */
    Spi_Cancel(SpiConf_SpiSequence_EeWriteSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_PENDING);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    EXPECT_EQ(DevEeprom_Status() & EE_WEL, EE_WEL);   /* WREN went out */
    EXPECT_EQ(s_eeSeqEnd, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
    TLIB_CASE(9, init_checks_its_pointer_and_runs_once),
    TLIB_CASE(9, calls_before_init_report_uninit),
    TLIB_CASE(9, results_start_ok_and_polling_is_the_only_async_mode),
    TLIB_CASE(9, init_sets_up_the_unit),
    TLIB_CASE(9, deinit_returns_the_unit_to_reset),
    TLIB_CASE(10, sync_reads_the_sbc_device_id),
    TLIB_CASE(10, sync_frame_meets_the_sbc_timing),
    TLIB_CASE(10, sync_transmit_calls_no_notification),
    TLIB_CASE(10, sync_wait_gives_up_on_a_stopped_unit),
    TLIB_CASE(10, sync_transmit_checks_the_sequence),
    TLIB_CASE(11, buffer_calls_check_their_channel),
    TLIB_CASE(11, write_ib_without_data_sends_the_default_data),
    TLIB_CASE(11, eeprom_page_write_and_read_back),
    TLIB_CASE(11, eeprom_status_shows_the_write_cycle),
    TLIB_CASE(11, sbc_crc_frame_of_24_bits),
    TLIB_CASE(12, async_moves_only_in_the_main_function),
    TLIB_CASE(12, higher_priority_job_goes_first),
    TLIB_CASE(12, interruptible_sequence_lets_a_higher_job_in),
    TLIB_CASE(12, non_interruptible_sequence_keeps_the_unit),
    TLIB_CASE(12, a_job_belongs_to_one_pending_sequence),
    TLIB_CASE(12, cancel_a_queued_sequence),
    TLIB_CASE(12, cancel_lets_the_running_job_finish),
};

const Tlib_Suite Suite_Spi = { "Spi", setup, s_cases, TLIB_COUNT(s_cases) };
