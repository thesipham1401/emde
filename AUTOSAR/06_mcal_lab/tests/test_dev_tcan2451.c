/* test_dev_tcan2451.c - step 0: the TCAN2451-Q1 SBC on CS0, driven straight through the wire.
 * Section numbers are those of the TI datasheet SLLSFO8C. */
#include "spi_test.h"
#include "dev_tcan2451.h"
#include "dev_tja1463.h"
#include <string.h>

static Vmcu_SpiBench s_bench;
static uint8_t  s_cpol, s_cpha;                     /* the master's SPI mode */
static uint32_t s_halfNs, s_leadNs, s_trailNs;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
    SpiWire_Attach(0u, DevTcan_Init(0));
    DevTja_Init();                                  /* the partner node and the chip's bus monitor, as the board wires them */
    (void)CanBus_AddListener(DevTcan_CanEdge);
    s_cpol = s_cpha = 0u;
    s_halfNs = 250u;                                /* 2 MHz: inside both SCLK limits */
    s_leadNs = s_trailNs = 300u;
}

/* one window of `bits` on CS0, then CS high for gapNs; returns MISO */
static uint32_t xfer_gap(uint32_t word, uint8_t bits, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.cpol = s_cpol;
    f.cpha = s_cpha;
    f.bits = bits;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = s_halfNs;
    f.leadNs = s_leadNs;
    f.trailNs = s_trailNs;
    f.startNs = Vmcu_Now();
    f.mosi = word;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(gapNs);
    return w;
}

static uint32_t xfer(uint32_t word, uint8_t bits) { return xfer_gap(word, bits, 2000u); }
static uint32_t tcan(uint32_t word) { return xfer(word, 16u); }

/* 16-bit frames: ADDRESS[6:0] R/W, data (8.3.9) */
#define RD(a)    ((uint32_t)(a) << 9)
#define WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))
#define MODE(m)  (0x82u | ((m) << TCAN_MODE_SEL_SHIFT))   /* SBC_CONFIG reset bits 0x86 with another SBC_MODE_SEL */
#define MS       1000000ull

static uint32_t crc_frame(uint8_t poly, uint16_t frame16)
{
    uint8_t d[2];
    d[0] = (uint8_t)(frame16 >> 8);
    d[1] = (uint8_t)frame16;
    return ((uint32_t)frame16 << 8) | DevTcan_Crc8(poly, d, 2u);
}

static void clear_pwron(void) { (void)tcan(WR(TCAN_REG_INT_2, TCAN_INT2_PWRON)); }
static void trigger(void) { (void)tcan(WR(TCAN_REG_WD_INPUT_TRIG, TCAN_WD_TRIGGER)); }

/* ---------------------------------------------------------------- frame (8.3.9, 9.1.1) */
static void device_id_reads_c2451(void)
{
    static const uint8_t id[5] = { 0x43u, 0x32u, 0x34u, 0x35u, 0x31u };
    uint8_t i;
    for (i = 0u; i < 5u; i++) EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID + i)) & 0xFFu, id[i]);
    EXPECT_EQ(tcan(RD(TCAN_REG_REV_ID)) & 0xF0u, 0x20u);
}

static void reply_starts_with_int_global(void)
{
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x2000u);   /* PWRON in INT_2: INT_GLOBAL bit 5 */
    clear_pwron();
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x0000u);
}

static void write_returns_the_previous_content(void)
{
    clear_pwron();
    EXPECT_EQ(tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au)), 0x0000u);
    EXPECT_EQ(tcan(WR(TCAN_REG_SCRATCH_PAD, 0xA5u)), 0x005Au);
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x00A5u);
}

static void two_byte_mode_uses_address_and_address_plus_one(void)
{
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    EXPECT_EQ(xfer((WR(TCAN_REG_SCRATCH_PAD, 0x11u) << 8) | 0x22u, 24u), 0x000004u);   /* 0Fh = 00h, 10h = 04h */
    EXPECT_EQ(DevTcan_Reg(0x10u), 0x22u);
    EXPECT_EQ(xfer(RD(TCAN_REG_SCRATCH_PAD) << 8, 24u), 0x001122u);
}

static void wrong_bit_count_is_ignored_and_sets_spierr(void)
{
    (void)xfer(WR(TCAN_REG_SCRATCH_PAD, 0x77u) >> 1, 15u);
    (void)xfer(WR(TCAN_REG_SCRATCH_PAD, 0x77u) << 1, 17u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void read_only_registers_ignore_writes(void)
{
    (void)tcan(WR(TCAN_REG_DEVICE_ID, 0x00u));
    (void)tcan(WR(TCAN_REG_INT_GLOBAL, 0x00u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_DEVICE_ID), 0x43u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2);
    EXPECT_EQ(tcan(RD(0x1Du)) & 0xFFu, 0x00u);          /* no register at 1Dh */
}

/* ---------------------------------------------------------------- CRC (8.3.9.1) */
static void crc_check_values_match_the_datasheet(void)
{
    static const uint8_t check[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    EXPECT_EQ(DevTcan_Crc8(0x2Fu, check, 9u), 0xDFu);   /* Table 8-5 */
    EXPECT_EQ(DevTcan_Crc8(0x1Du, check, 9u), 0x4Bu);   /* Table 8-6 */
}

static void crc_frames_are_accepted(void)
{
    uint8_t d[2];
    clear_pwron();
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x5Au)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x5Au);
    d[0] = 0x00u;                                       /* INT_GLOBAL */
    d[1] = 0x5Au;
    EXPECT_EQ(xfer(crc_frame(0x2Fu, (uint16_t)RD(TCAN_REG_SCRATCH_PAD)), 24u), 0x005A00u | DevTcan_Crc8(0x2Fu, d, 2u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), 0x00u);
}

static void bad_crc_sets_crcerr_and_writes_nothing(void)
{
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x5Au)) ^ 1u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR);
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au));       /* 16 bits while CRC is on: SPIERR */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR | TCAN_INT3_SPIERR);
}

static void j1850_polynomial_is_selectable(void)
{
    (void)tcan(WR(TCAN_REG_CRC_POLY_SET, TCAN_CRC_POLY_J1850));
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x11u)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR);
    (void)xfer(crc_frame(0x1Du, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x22u)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x22u);
}

static void crc_with_two_byte_mode_stops_the_spi_until_reset(void)
{
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT)), 24u);
    EXPECT_EQ(xfer(RD(TCAN_REG_SCRATCH_PAD) << 8, 24u), 0xFFFFFFu);   /* SDO undriven: the MISO pull-up */
    (void)xfer((WR(TCAN_REG_SCRATCH_PAD, 0x33u) << 8) | 0x44u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    SpiWire_Attach(0u, DevTcan_Init(0));                 /* a power cycle recovers */
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)), 0x2043u);
}

/* ---------------------------------------------------------------- SPI modes and timing (9.1.3, 6.9) */
static void spi_mode_follows_spi_config(void)
{
    uint8_t m;
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x96u));
    for (m = 1u; m < 4u; m++) {
        (void)tcan(WR(TCAN_REG_SPI_CONFIG, m));         /* sent in the old mode, applies from the next window */
        s_cpol = (uint8_t)(m >> 1);
        s_cpha = (uint8_t)(m & 1u);
        EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x0096u);
    }
}

static void the_old_mode_no_longer_reads(void)
{
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x96u));
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, 1u));            /* mode 1; the master stays in mode 0 */
    EXPECT_TRUE(tcan(RD(TCAN_REG_SCRATCH_PAD)) != 0x0096u);
}

static void sclk_above_4_mhz_sets_spierr(void)
{
    s_halfNs = 100u;                                    /* 5 MHz */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void two_byte_mode_allows_2_mhz_only(void)
{
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    s_halfNs = 200u;                                    /* 2.5 MHz: fine in one-byte mode, too fast here */
    (void)xfer((WR(TCAN_REG_SCRATCH_PAD, 0x11u) << 8) | 0x22u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void short_cs_setup_or_hold_sets_spierr(void)
{
    s_leadNs = 50u;                                     /* tnCSS 100 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    s_leadNs = 300u;
    s_trailNs = 50u;                                    /* tnCSH 100 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x34u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void short_cs_disable_time_sets_spierr(void)
{
    (void)xfer_gap(RD(TCAN_REG_DEVICE_ID), 16u, 20u);  /* tnCSD 50 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

/* ---------------------------------------------------------------- modes (8.4) */
static void power_up_is_standby_with_pwron(void)
{
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2), TCAN_INT2_PWRON);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_SBC_CONFIG) & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT, TCAN_MODE_SEL_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
}

static void standby_normal_standby(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_NORMAL);
    EXPECT_EQ(tcan(RD(TCAN_REG_SBC_CONFIG)) & 0xFFu, 0x8Au);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
}

static void sleep_switches_vcc1_and_the_mcu_off(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Vcc1On(), 0);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_Running(), 0);                      /* no supply: the app's loop ends, the run does not */
    EXPECT_EQ(Vmcu_BootCount(), 1u);                   /* the MCU boots again only when VCC1 is back */
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)), 0xFFFFu);  /* no SPI without VCC1 */
}

static void sleep_keeps_vcc1_when_vcc1_cfg_says_so(void)
{
    (void)tcan(WR(TCAN_REG_VREG_CONFIG1, TCAN_VCC1_ON_IN_SLEEP | 0x20u));
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)) & 0xFFu, 0x43u);
}

static void wake_goes_through_restart_to_standby(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTja_SendWup(Vmcu_Now());
    Vmcu_RunFor(TJA_WUP_DOM_NS + TJA_WUP_REC_NS + TCAN_T_WK_FILTER_MAX_NS + 10u);   /* the 2nd dominant is filtered */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ(DevTcan_Nrst(), 0);                       /* nRST is low in Restart, but a wake gives the ECU no reset cause */
    EXPECT_TRUE(DevTcan_NrstCause() == NULL);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_CANINT);
    EXPECT_EQ(DevTcan_Nrst(), 1);
}

static void local_wake_sets_lwu(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTcan_InjectWake(TCAN_WAKE_LOCAL);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_LWU);
}

static void wake_is_ignored_outside_sleep(void)
{
    DevTcan_InjectWake(TCAN_WAKE_LOCAL);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

/* ---------------------------------------------------------------- CAN wake-up pattern (8.3.12.1, Figure 8-16) */
#define US 1000ull

/* Sleep with VCC1 on (so the chip answers on SPI), then a pattern on the bus and time to see it through */
static void sleep_then_pattern(uint64_t d1, uint64_t r, uint64_t d2, uint64_t settleNs)
{
    (void)tcan(WR(TCAN_REG_VREG_CONFIG1, TCAN_VCC1_ON_IN_SLEEP | 0x20u));
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    DevTja_SendPattern(d1, r, d2, Vmcu_Now() + 10u * US);
    Vmcu_RunFor(10u * US + d1 + r + d2 + settleNs);
}

static void a_valid_wake_up_pattern_wakes_the_chip_through_restart_to_standby(void)
{
    sleep_then_pattern(TJA_WUP_DOM_NS, TJA_WUP_REC_NS, TJA_WUP_DOM_NS, 1u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_CANINT);
    EXPECT_EQ(DevTcan_Nrst(), 0);
    EXPECT_TRUE(DevTcan_NrstCause() == NULL);           /* a wake gives the ECU no reset cause */
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    EXPECT_EQ(DevTcan_Nrst(), 1);
}

static void the_wake_comes_when_the_second_dominant_has_lasted_the_filter_time(void)
{
    uint64_t at;
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    at = Vmcu_Now() + 10u * US;
    DevTja_SendPattern(5u * US, 5u * US, 100u * US, at);             /* the second dominant outlasts the filter by far */
    Vmcu_RunFor(10u * US + 10u * US + TCAN_T_WK_FILTER_MAX_NS - 100u);   /* 100 ns short of the filter time */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    Vmcu_RunFor(200u);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);                     /* woken inside the dominant phase, not at its end */
}

static void a_too_short_first_dominant_does_not_wake(void)
{
    sleep_then_pattern(TCAN_T_WK_FILTER_MIN_NS - 100u, 5u * US, 5u * US, 5u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void a_too_short_recessive_does_not_wake(void)
{
    sleep_then_pattern(5u * US, TCAN_T_WK_FILTER_MIN_NS - 100u, 5u * US, 5u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void a_too_short_second_dominant_does_not_wake(void)
{
    sleep_then_pattern(5u * US, 5u * US, TCAN_T_WK_FILTER_MIN_NS - 100u, 5u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void a_pattern_slower_than_the_wake_timeout_does_not_wake(void)
{
    sleep_then_pattern(5u * US, TCAN_T_WK_TIMEOUT_MAX_NS + 100u * US, 5u * US, 5u * US);   /* a gap past tWK_TIMEOUT(MAX) */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void a_pattern_just_inside_the_wake_timeout_wakes(void)
{
    sleep_then_pattern(5u * US, TCAN_T_WK_TIMEOUT_MIN_NS - 200u * US, 5u * US, 5u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
}

static void a_valid_pattern_after_a_timed_out_one_wakes(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTja_SendPattern(5u * US, TCAN_T_WK_TIMEOUT_MAX_NS + 100u * US, 5u * US, Vmcu_Now() + 10u * US);
    Vmcu_RunFor(3u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    DevTja_SendWup(Vmcu_Now() + 10u * US);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
}

static void a_wake_up_pattern_outside_sleep_is_ignored(void)
{
    DevTja_SendWup(Vmcu_Now() + 10u * US);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void a_bus_stuck_dominant_into_sleep_does_not_wake(void)
{
    DevTja_SendPattern(1u * MS, 5u * US, 5u * US, Vmcu_Now() + 10u * US);   /* dominant when Sleep starts: no first phase */
    Vmcu_RunFor(20u * US);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    DevTja_SendWup(Vmcu_Now() + 10u * US);                                    /* a pattern after the bus went recessive does */
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
}

static void sleep_is_refused_while_a_wake_flag_is_pending(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTja_SendWup(Vmcu_Now() + 10u * US);
    Vmcu_RunFor(3u * MS);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    (void)tcan(WR(TCAN_REG_INT_1, TCAN_INT1_CANINT));
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
}

/* ---------------------------------------------------------------- interrupts (8.3.8, 9.1.63-) */
static void flags_clear_by_writing_one(void)
{
    (void)xfer(0x1u, 15u);                              /* SPIERR */
    (void)tcan(WR(TCAN_REG_INT_3, TCAN_INT3_CRCERR));   /* another bit: no effect */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2 | TCAN_GLOBAL_INT_3);
    (void)tcan(WR(TCAN_REG_INT_3, TCAN_INT3_SPIERR));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2);
}

static void nint_follows_the_enabled_flags(void)
{
    EXPECT_EQ(DevTcan_Nint(), 0);                       /* PWRON, enabled in INT_EN_2 */
    clear_pwron();
    EXPECT_EQ(DevTcan_Nint(), 1);
    (void)xfer(0x1u, 15u);                              /* SPIERR, enabled in INT_EN_3 */
    EXPECT_EQ(DevTcan_Nint(), 0);
    (void)tcan(WR(TCAN_REG_INT_EN_3, 0x7Eu));           /* SPIERR_EN off */
    EXPECT_EQ(DevTcan_Nint(), 1);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

/* ---------------------------------------------------------------- watchdog (8.3.13.8) */
static void initial_long_window_is_600_ms(void)
{
    Vmcu_RunFor(599u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                    /* the watchdog error (the board's ESR0 net warns about the reset) */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
    EXPECT_EQ(DevTcan_Nrst(), 0);                       /* WD_ERR_CNT_SET 0: the first error restarts */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 1u);
}

static void nrst_carries_the_cause_text_of_the_ecu_reset(void)
{
    EXPECT_TRUE(DevTcan_NrstCause() == NULL);
    Vmcu_RunFor(601u * MS);
    EXPECT_EQ(DevTcan_Nrst(), 0);
    EXPECT_TRUE(DevTcan_NrstCause() != NULL);
    EXPECT_TRUE(strcmp(DevTcan_NrstCause(), "ECU reset by TCAN2451 watchdog (not triggered in the initial long window)") == 0);
}

static void long_window_follows_wd_lw_sel(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x80u));        /* window, LW 150 ms */
    Vmcu_RunFor(149u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void standby_runs_a_timeout_watchdog_after_the_long_window(void)
{
    Vmcu_RunFor(300u * MS);
    trigger();                                          /* serves the long window */
    Vmcu_RunFor(250u * MS);                             /* tWD 256 ms (WD_TIMER 011, WD_PRE 00) */
    trigger();
    Vmcu_RunFor(10u * MS);
    trigger();                                          /* a timeout watchdog has no closed window */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void wd_timer_and_prescaler_set_the_period(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x52u));        /* timeout, WD_PRE 01 (factor 2), LW 600 ms */
    (void)tcan(WR(TCAN_REG_WD_CONFIG_2, 0x00u));        /* WD_TIMER 000: 8 ms with factor 2 (Table 8-16) */
    trigger();
    Vmcu_RunFor(7u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void normal_window_early_trigger_is_an_error(void)
{
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x20u));       /* WD_ERR_CNT_SET 2 */
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));   /* window, 256 ms */
    Vmcu_RunFor(100u * MS);
    trigger();                                          /* closed half: error */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 1u);
    Vmcu_RunFor(200u * MS);
    trigger();                                          /* open half: good, the count goes down */
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 0u);
    EXPECT_EQ(DevTcan_Nrst(), 1);
}

static void normal_window_open_trigger_is_good(void)
{
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    Vmcu_RunFor(200u * MS);
    trigger();
    Vmcu_RunFor(200u * MS);
    trigger();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void errors_past_the_limit_restart_the_chip_and_reset_the_ecu(void)
{
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x10u));       /* WD_ERR_CNT_SET 1 */
    trigger();
    Vmcu_RunFor(257u * MS);                             /* error 1: no restart yet */
    EXPECT_EQ(DevTcan_Nrst(), 1);
    Vmcu_RunFor(256u * MS);                             /* error 2 > 1: Restart */
    EXPECT_EQ(DevTcan_Nrst(), 0);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 0u);
}

static void restart_counter_past_its_limit_sends_the_chip_to_sleep(void)
{
    (void)tcan(WR(TCAN_REG_RSRT_CNTR, 0x10u));          /* RSRT_CNTR_SEL 1 */
    Vmcu_RunFor(601u * MS);                             /* restart 1 */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    Vmcu_RunFor(603u * MS);                             /* 2 ms Restart, 600 ms long window: restart 2 > 1 */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_RSRT_CNT, TCAN_INT3_RSRT_CNT);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_Running(), 0);
}

static void restart_counter_clears_by_writing_one(void)
{
    Vmcu_RunFor(603u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 1u);
    trigger();                                          /* locks 16h, but RSRT_CNTR stays W1C */
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x01u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 0u);
}

static void watchdog_registers_lock_after_the_first_trigger(void)
{
    trigger();
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x40u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x82u);
}

static void re_entering_standby_allows_one_write(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x40u));        /* not in Standby: ignored */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x82u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x42u));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x82u));        /* the second write is locked out */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x42u);
}

static void standby_watchdog_can_be_disabled(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_2, 0x60u | TCAN_WD_STBY_DIS));
    Vmcu_RunFor(2000u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));   /* Normal still runs its window watchdog */
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void qa_watchdog_is_not_modelled_and_stays_off(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0xC2u));        /* Q&A */
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    Vmcu_RunFor(2000u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));  /* Standby falls back to a timeout watchdog */
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, device_id_reads_c2451),
    TLIB_CASE(0, reply_starts_with_int_global),
    TLIB_CASE(0, write_returns_the_previous_content),
    TLIB_CASE(0, two_byte_mode_uses_address_and_address_plus_one),
    TLIB_CASE(0, wrong_bit_count_is_ignored_and_sets_spierr),
    TLIB_CASE(0, read_only_registers_ignore_writes),
    TLIB_CASE(0, crc_check_values_match_the_datasheet),
    TLIB_CASE(0, crc_frames_are_accepted),
    TLIB_CASE(0, bad_crc_sets_crcerr_and_writes_nothing),
    TLIB_CASE(0, j1850_polynomial_is_selectable),
    TLIB_CASE(0, crc_with_two_byte_mode_stops_the_spi_until_reset),
    TLIB_CASE(0, spi_mode_follows_spi_config),
    TLIB_CASE(0, the_old_mode_no_longer_reads),
    TLIB_CASE(0, sclk_above_4_mhz_sets_spierr),
    TLIB_CASE(0, two_byte_mode_allows_2_mhz_only),
    TLIB_CASE(0, short_cs_setup_or_hold_sets_spierr),
    TLIB_CASE(0, short_cs_disable_time_sets_spierr),
    TLIB_CASE(0, power_up_is_standby_with_pwron),
    TLIB_CASE(0, standby_normal_standby),
    TLIB_CASE(0, sleep_switches_vcc1_and_the_mcu_off),
    TLIB_CASE(0, sleep_keeps_vcc1_when_vcc1_cfg_says_so),
    TLIB_CASE(0, wake_goes_through_restart_to_standby),
    TLIB_CASE(0, local_wake_sets_lwu),
    TLIB_CASE(0, wake_is_ignored_outside_sleep),
    TLIB_CASE(0, a_valid_wake_up_pattern_wakes_the_chip_through_restart_to_standby),
    TLIB_CASE(0, the_wake_comes_when_the_second_dominant_has_lasted_the_filter_time),
    TLIB_CASE(0, a_too_short_first_dominant_does_not_wake),
    TLIB_CASE(0, a_too_short_recessive_does_not_wake),
    TLIB_CASE(0, a_too_short_second_dominant_does_not_wake),
    TLIB_CASE(0, a_pattern_slower_than_the_wake_timeout_does_not_wake),
    TLIB_CASE(0, a_pattern_just_inside_the_wake_timeout_wakes),
    TLIB_CASE(0, a_valid_pattern_after_a_timed_out_one_wakes),
    TLIB_CASE(0, a_wake_up_pattern_outside_sleep_is_ignored),
    TLIB_CASE(0, a_bus_stuck_dominant_into_sleep_does_not_wake),
    TLIB_CASE(0, sleep_is_refused_while_a_wake_flag_is_pending),
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
    TLIB_CASE(0, initial_long_window_is_600_ms),
    TLIB_CASE(0, nrst_carries_the_cause_text_of_the_ecu_reset),
    TLIB_CASE(0, long_window_follows_wd_lw_sel),
    TLIB_CASE(0, standby_runs_a_timeout_watchdog_after_the_long_window),
    TLIB_CASE(0, wd_timer_and_prescaler_set_the_period),
    TLIB_CASE(0, normal_window_early_trigger_is_an_error),
    TLIB_CASE(0, normal_window_open_trigger_is_good),
    TLIB_CASE(0, errors_past_the_limit_restart_the_chip_and_reset_the_ecu),
    TLIB_CASE(0, restart_counter_past_its_limit_sends_the_chip_to_sleep),
    TLIB_CASE(0, restart_counter_clears_by_writing_one),
    TLIB_CASE(0, watchdog_registers_lock_after_the_first_trigger),
    TLIB_CASE(0, re_entering_standby_allows_one_write),
    TLIB_CASE(0, standby_watchdog_can_be_disabled),
    TLIB_CASE(0, qa_watchdog_is_not_modelled_and_stays_off),
};

const Tlib_Suite Suite_Tcan2451 = { "Tcan2451", setup, s_cases, TLIB_COUNT(s_cases) };
