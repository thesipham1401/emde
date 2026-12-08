/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers. */
#include "lab_test.h"
#include "spi_test.h"
#include "Spi.h"
#include "Bench_Cfg.h"

#define SBC_DEV SpiConf_SpiExternalDevice_Sbc
#define EE_DEV  SpiConf_SpiExternalDevice_Eeprom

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
    EXPECT_EQ(VMCU_READ32(QSPI0->PISEL) & QSPI_PISEL_MRIS_MASK, Bench_Config.mcu.misoSelect);
    /* SBC: mode 1 (CPHA 1) so CPH = 0; EEPROM: mode 0 so CPH = 1 (latch on the leading edge) */
    EXPECT_EQ(VMCU_READ32(QSPI0->ECON[0]), Spi_Config.Devices[SBC_DEV].HwTiming);
    EXPECT_EQ(VMCU_READ32(QSPI0->ECON[1]), Spi_Config.Devices[EE_DEV].HwTiming | QSPI_ECON_CPH);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));   /* both CS driven, active low */
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), QSPI_GLOBALCON_EN);                     /* master, TQ 0, running */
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
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->PISEL), 0u);
#else
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_RESET);
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]), 0u);
#endif
    Spi_Init(&Spi_Config);   /* and it can start again */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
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
};

const Tlib_Suite Suite_Spi = { "Spi", setup, s_cases, TLIB_COUNT(s_cases) };
