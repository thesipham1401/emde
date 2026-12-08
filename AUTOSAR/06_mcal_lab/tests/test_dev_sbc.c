/* test_sbc.c - step 0: the LSBC system basis chip on CS0, driven straight through the wire */
#include "spi_test.h"
#include <string.h>

static Vmcu_SpiBench s_bench;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
}

/* the CRC variant: 24-bit frames, CRC-8 poly 0x1D init 0xFF */
static void use_crc_variant(void)
{
    s_bench.sbc.crc = 1u;
    s_bench.sbc.frameBits = 24u;
    s_bench.sbc.crcPoly = 0x1Du;
    s_bench.sbc.crcInit = 0xFFu;
    Vmcu_Reset();
    SpiTest_RoutePins();
}

/* one frame on CS0 in mode 1 at 1 MHz, then CS high for 2 us; returns MISO */
static uint32_t frame_bits(uint32_t word, uint8_t bits, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.cpha = 1u;
    f.bits = bits;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 300u;
    f.trailNs = 300u;
    f.startNs = Vmcu_Now();
    f.mosi = word;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(gapNs);
    return w;
}

static uint32_t sbc(uint32_t word) { return frame_bits(word, 16u, 2000u); }
#define RD(a)    ((uint32_t)(a) << 8)
#define WR(a, d) (0x8000u | ((uint32_t)(a) << 8) | (d))

static void reply_comes_one_frame_late(void)
{
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), 0x0000u);
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), 0x00A1u);
}

static void normal_mode_is_entered(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_NORMAL);
    EXPECT_EQ(sbc(RD(SBC_REG_MODE)), 0x0001u);   /* the write's read-back */
}

static void invalid_mode_sets_spierr(void)
{
    (void)sbc(WR(SBC_REG_MODE, 5u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void wd_cfg_is_locked_after_init(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    (void)sbc(WR(SBC_REG_WD_CFG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_WD_CFG), SBC_WD_CFG_EN);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void reading_status_clears_it(void)
{
    (void)sbc(WR(SBC_REG_DEV_ID, 0u));           /* read-only: SPIERR */
    (void)sbc(RD(SBC_REG_STATUS));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), SBC_ST_SPIERR);   /* the cleared status, and the value read */
}

static void wrong_length_frame_is_ignored(void)
{
    (void)frame_bits(SBC_MODE_NORMAL, 8u, 2000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void too_short_cs_high_time_is_ignored(void)
{
    (void)frame_bits(RD(SBC_REG_DEV_ID), 16u, 500u);   /* the SBC needs 1000 ns */
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void trigger_inside_the_window_is_good(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(15000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    Vmcu_RunFor(15000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void early_trigger_fails(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(2000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_WDFAIL);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void missed_windows_reset_the_ecu(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(31000000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_WDFAIL);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(60000000u);                      /* fails 2 and 3 */
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_RST_CNT), 1u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void watchdog_disabled_in_init_never_fails(void)
{
    (void)sbc(WR(SBC_REG_WD_CFG, 0u));
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(100000000u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static uint32_t crc_frame(uint16_t payload)
{
    return ((uint32_t)payload << 8) | DevSbc_Crc8((uint8_t)(payload >> 8), (uint8_t)payload);
}

static void crc_variant_accepts_good_crc(void)
{
    uint32_t r;
    use_crc_variant();
    (void)frame_bits(crc_frame(RD(SBC_REG_DEV_ID)), 24u, 2000u);
    r = frame_bits(crc_frame(RD(SBC_REG_DEV_ID)), 24u, 2000u);
    EXPECT_EQ(r, crc_frame(0x00A1u));
}

static void crc_variant_rejects_bad_crc(void)
{
    use_crc_variant();
    (void)frame_bits(crc_frame(WR(SBC_REG_MODE, SBC_MODE_NORMAL)) ^ 1u, 24u, 2000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_CRCERR);
}

static void crc_variant_rejects_16_bit_frames(void)
{
    use_crc_variant();
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reply_comes_one_frame_late),
    TLIB_CASE(0, normal_mode_is_entered),
    TLIB_CASE(0, invalid_mode_sets_spierr),
    TLIB_CASE(0, wd_cfg_is_locked_after_init),
    TLIB_CASE(0, reading_status_clears_it),
    TLIB_CASE(0, wrong_length_frame_is_ignored),
    TLIB_CASE(0, too_short_cs_high_time_is_ignored),
    TLIB_CASE(0, trigger_inside_the_window_is_good),
    TLIB_CASE(0, early_trigger_fails),
    TLIB_CASE(0, missed_windows_reset_the_ecu),
    TLIB_CASE(0, watchdog_disabled_in_init_never_fails),
    TLIB_CASE(0, crc_variant_accepts_good_crc),
    TLIB_CASE(0, crc_variant_rejects_bad_crc),
    TLIB_CASE(0, crc_variant_rejects_16_bit_frames),
};

const Tlib_Suite Suite_Sbc = { "Sbc", setup, s_cases, TLIB_COUNT(s_cases) };
