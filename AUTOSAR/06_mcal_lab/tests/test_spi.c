/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench. */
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

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
};

const Tlib_Suite Suite_Spi = { "Spi", setup, s_cases, TLIB_COUNT(s_cases) };
