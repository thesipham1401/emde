/* test_dev_l9966.c - step 0: three L9966 FlexInput ICs driven straight through the wire.
 * Chips 0 (address 10) and 1 (address 11) share CS0, chip 2 (address 11) is alone on CS1.
 * Section and table numbers are those of the ST datasheet DS12459 Rev 10. */
#include "spi_test.h"
#include "dev_l9966.h"
#include <string.h>

#define A10 0u                                      /* chip address bit 30: 10b */
#define A11 1u                                      /* 11b */
#define US  1000ull

static Vmcu_SpiBench s_bench;
static uint32_t s_halfNs, s_leadNs, s_trailNs;

static int odd(uint32_t w)
{
    unsigned n = 0u;
    w &= 0xFFFFu;
    while (w) { n += w & 1u; w >>= 1; }
    return (int)(n & 1u);
}
/* instruction word with PAR_MOSI_INSTR (bit 16 of the frame = bit 0 here), data word with PAR_MOSI_DATA (bit 15) */
static uint16_t P(uint16_t ins) { return odd(ins) ? ins : (uint16_t)(ins | 1u); }
static uint16_t D(uint16_t v) { v &= 0x7FFFu; return odd(v) ? v : (uint16_t)(v | 0x8000u); }

#define RD(chip, reg)    (((uint32_t)P(L9966_INSTR(chip, 0u, 1u, reg)) << 16) | D(0u))
#define WR(chip, reg, v) (((uint32_t)P(L9966_INSTR(chip, 1u, 1u, reg)) << 16) | D(v))

/* the 32-bit answer (Table 38): [31:30] undriven (the MISO pull-up reads 1), 10101b, TRANS_F, address echo, data */
static uint32_t reply(uint32_t transF, uint8_t reg, uint16_t v)
{
    return 0xC0000000u | 0x2A000000u | (transF << 24) | ((uint32_t)reg << 16) | D(v);
}

static void release(uint8_t idx) { DevL9966_SetRst(idx, 1); }

static void setup(void)
{
    s_bench = SpiTest_Bench;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
    SpiWire_Attach(0u, DevL9966_Init(0u, 0));
    SpiWire_Add(0u, DevL9966_Init(1u, 1));
    SpiWire_Attach(1u, DevL9966_Init(2u, 1));
    s_halfNs = 100u;                                /* 5 MHz */
    s_leadNs = 300u;
    s_trailNs = 100u;
}

/* every chip out of reset and in NORMAL */
static void normal(void)
{
    release(0u);
    release(1u);
    release(2u);
    Vmcu_RunFor(200u * US);
}

/* one frame of `bits` (<= 32) on `cs`; cont keeps CS low; then CS high for gapNs */
static uint32_t frame_on(uint8_t cs, uint32_t word, uint8_t bits, int cont, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = cs;
    f.cpha = 1u;                                    /* mode 1: CPOL 0, CPHA 1 (13.3) */
    f.bits = bits;
    f.cont = (uint8_t)(cont ? 1u : 0u);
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
    if (!cont) Vmcu_RunFor(gapNs);
    return w;
}

static uint32_t x0(uint32_t word) { return frame_on(0u, word, 32u, 0, 1000u); }
static uint32_t x1(uint32_t word) { return frame_on(1u, word, 32u, 0, 1000u); }

/* a burst on CS0: n 16-bit words in one CS window; answers in out[] */
static void burst(const uint16_t *w, unsigned n, uint16_t *out)
{
    unsigned i;
    for (i = 0u; i < n; i++) {
        uint32_t r = frame_on(0u, w[i], 16u, i + 1u < n, 1000u);
        if (out != NULL) out[i] = (uint16_t)r;
    }
}

/* ---------------------------------------------------------------- modes (5.6) */
static void no_answer_before_rst_rises(void)
{
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), 0xFFFFFFFFu);   /* MISO undriven: the pull-up */
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_WAKE);
}

static void rst_rising_goes_through_init_to_normal(void)
{
    release(0u);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);
    Vmcu_RunFor(150u * US);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);   /* PB = 160 us (WAK_CONFIG reset) */
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), 0xFFFFFFFFu);   /* SPI only in NORMAL; the frame ends at about 158 us */
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);
    Vmcu_RunFor(3u * US);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));
}

static void rst_low_loses_the_configuration(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
    (void)x0(WR(A10, L9966_REG_GEN_STATUS, 0x0000u));           /* CFG_CHK 00b: "configured" */
    DevL9966_SetRst(0u, 0);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_RST_ACTIVE);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_GEN_STATUS) >> L9966_GEN_CFG_CHK_SHIFT, 2u);   /* 10b: configuration lost (5.7) */
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
}

static void rst_released_with_cs_low_sets_trans_f(void)
{
    (void)frame_on(0u, 0u, 16u, 1, 0u);             /* CS0 stays low */
    release(0u);
    (void)frame_on(0u, 0u, 16u, 0, 1000u);          /* CS0 rises */
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), reply(1u, L9966_REG_DEV_ID, 0x5Au));
}

/* ---------------------------------------------------------------- frame (13.4) */
static void identification_registers(void)
{
    normal();
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_V)), reply(0u, L9966_REG_DEV_V, 0x01u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_HW_REV)), reply(0u, L9966_REG_HW_REV, 0x01u));
}

static void gen_status_wake_flag_clears_on_read(void)
{
    normal();
    EXPECT_EQ(x0(RD(A10, L9966_REG_GEN_STATUS)), reply(0u, L9966_REG_GEN_STATUS, 0x4004u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_GEN_STATUS)), reply(0u, L9966_REG_GEN_STATUS, 0x4000u));
}

static void write_returns_the_previous_content(void)
{
    normal();
    EXPECT_EQ(x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u)), reply(0u, L9966_REG_CURR_SRC_CTRL(1), 0x0030u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_CURR_SRC_CTRL(1))), reply(0u, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
}

static void read_only_bits_are_not_written(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_DEV_ID, 0x0000u));
    (void)x0(WR(A10, L9966_REG_SWITCH_ROUTE, 0x7FFFu));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_DEV_ID), 0x5Au);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SWITCH_ROUTE), 0x3FFFu);   /* bit 14 reserved */
    EXPECT_EQ(x1(RD(A11, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));   /* a valid access: no TRANS_F */
}

static void sequencer_conf_fields_read_back_zero(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, 0x3FF8u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SQNCR_INT_MSK_FLG), 0x0038u);   /* INT_EUx_CONF write-only (16.20) */
}

/* ---------------------------------------------------------------- invalid transfers (13.1 item 7) */
static void unknown_address_reads_ffff_and_sets_trans_f(void)
{
    normal();
    EXPECT_EQ(x0(RD(A10, 0x05u)) & 0xFFFFu, 0xFFFFu);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), reply(1u, L9966_REG_DEV_ID, 0x5Au));
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));   /* reported once */
}

static void instruction_parity_error_writes_nothing(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u) ^ 0x00010000u);   /* PAR_MOSI_INSTR flipped */
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void data_parity_error_writes_nothing(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u) ^ 0x00008000u);   /* PAR_MOSI_DATA flipped */
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void a_read_checks_data_parity_too(void)
{
    normal();
    (void)x0(RD(A10, L9966_REG_DEV_ID) ^ 0x00008000u);   /* 13.1 item 6 */
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void thirty_one_and_thirty_three_bits_are_rejected(void)
{
    uint32_t w = WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u);
    normal();
    (void)frame_on(0u, w >> 1, 31u, 0, 1000u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
    (void)frame_on(0u, w >> 16, 16u, 1, 0u);
    (void)frame_on(0u, (w & 0xFFFFu) << 1, 17u, 0, 1000u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void short_cs_high_time_invalidates_the_frame(void)
{
    normal();
    (void)frame_on(0u, RD(A10, L9966_REG_DEV_ID), 32u, 0, 300u);   /* tSPICS-high 400 ns */
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);                 /* the wire warns for each chip on the line */
}

static void short_trail_time_invalidates_the_frame(void)
{
    normal();
    s_trailNs = 20u;                                 /* tlag 45 ns */
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
    s_trailNs = 100u;
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

/* ---------------------------------------------------------------- shared CS (13.2) */
static void two_chips_share_cs0_by_address(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x0111u));
    (void)x0(WR(A11, L9966_REG_CURR_SRC_CTRL(1), 0x0222u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_CURR_SRC_CTRL(1))), reply(0u, L9966_REG_CURR_SRC_CTRL(1), 0x0111u));
    EXPECT_EQ(x0(RD(A11, L9966_REG_CURR_SRC_CTRL(1))), reply(0u, L9966_REG_CURR_SRC_CTRL(1), 0x0222u));
    EXPECT_EQ(DevL9966_Reg(2u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);   /* chip 2 is on CS1 */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void another_chips_frame_leaves_trans_f(void)
{
    normal();
    (void)x0(RD(A10, 0x05u));                        /* chip 0: invalid */
    EXPECT_EQ(x0(RD(A11, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void same_address_on_one_line_contends(void)
{
    SpiWire_Attach(0u, DevL9966_Init(0u, 0));
    SpiWire_Add(0u, DevL9966_Init(1u, 0));          /* both strapped to 10b */
    normal();
    (void)x0(RD(A10, L9966_REG_DEV_ID));
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void third_chip_answers_on_cs1(void)
{
    normal();
    EXPECT_EQ(x1(RD(A11, L9966_REG_DEV_ID)), reply(0u, L9966_REG_DEV_ID, 0x5Au));
    EXPECT_EQ(x1(RD(A10, L9966_REG_DEV_ID)), 0xFFFFFFFFu);   /* no chip 10b on CS1 */
}

/* ---------------------------------------------------------------- burst (13.5) */
static void burst_write_then_burst_read(void)
{
    uint16_t w[4], r[4];
    normal();
    w[0] = P(L9966_INSTR(A10, 1u, 0u, L9966_REG_CURR_SRC_CTRL(1)));
    w[1] = D(0x0101u); w[2] = D(0x0202u); w[3] = D(0x0303u);
    burst(w, 4u, r);
    EXPECT_EQ(r[1], D(0x0030u));                    /* previous contents */
    EXPECT_EQ(r[3], D(0x0030u));
    w[0] = P(L9966_INSTR(A10, 0u, 0u, L9966_REG_CURR_SRC_CTRL(1)));
    w[1] = w[2] = w[3] = D(0u);
    burst(w, 4u, r);
    EXPECT_EQ(r[1], D(0x0101u));
    EXPECT_EQ(r[2], D(0x0202u));
    EXPECT_EQ(r[3], D(0x0303u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 0u);
}

static void burst_parity_error_rejects_the_rest(void)
{
    uint16_t w[4];
    normal();
    w[0] = P(L9966_INSTR(A10, 1u, 0u, L9966_REG_CURR_SRC_CTRL(1)));
    w[1] = D(0x0101u); w[2] = (uint16_t)(D(0x0202u) ^ 0x8000u); w[3] = D(0x0303u);
    burst(w, 4u, NULL);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0101u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(2)), 0x0030u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(3)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void burst_trailing_bits_are_dropped(void)
{
    normal();
    (void)frame_on(0u, P(L9966_INSTR(A10, 1u, 0u, L9966_REG_CURR_SRC_CTRL(1))), 16u, 1, 0u);
    (void)frame_on(0u, D(0x0101u), 16u, 1, 0u);
    (void)frame_on(0u, 0xFFu, 8u, 0, 1000u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0101u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(2)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

static void burst_runs_through_an_unknown_address(void)
{
    uint16_t w[4], r[4];
    normal();
    w[0] = P(L9966_INSTR(A10, 0u, 0u, L9966_REG_DWT_VOLT_SRC));   /* 31h, 32h (none), 33h */
    w[1] = w[2] = w[3] = D(0u);
    burst(w, 4u, r);
    EXPECT_EQ(r[1], D(0x0000u));
    EXPECT_EQ(r[2], 0xFFFFu);
    EXPECT_EQ(r[3], D(0x0000u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 0u);
}

static void clk_mon_write_of_64_bits_uses_the_last_word(void)
{
    uint16_t w[4];
    normal();
    w[0] = P(L9966_INSTR(A10, 1u, 1u, L9966_REG_CURR_SRC_CTRL(1)));
    w[1] = D(0x0101u); w[2] = D(0x0202u); w[3] = D(0x0303u);
    burst(w, 4u, NULL);                             /* 16 + 16 x 3 bits (13.5 note) */
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0303u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(2)), 0x0030u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 0u);
    burst(w, 3u, NULL);                             /* 48 bits: invalid */
    EXPECT_EQ(x0(RD(A10, L9966_REG_DEV_ID)) >> 24 & 1u, 1u);
}

/* ---------------------------------------------------------------- soft reset (5.6.1) */
static void soft_reset_takes_three_codes(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x9u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x6u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x1234u);
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x3u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0030u);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
}

static void an_access_between_the_codes_restarts_the_sequence(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(1), 0x1234u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x9u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x6u));
    (void)x0(RD(A10, L9966_REG_DEV_ID));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x3u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x1234u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, no_answer_before_rst_rises),
    TLIB_CASE(0, rst_rising_goes_through_init_to_normal),
    TLIB_CASE(0, rst_low_loses_the_configuration),
    TLIB_CASE(0, rst_released_with_cs_low_sets_trans_f),
    TLIB_CASE(0, identification_registers),
    TLIB_CASE(0, gen_status_wake_flag_clears_on_read),
    TLIB_CASE(0, write_returns_the_previous_content),
    TLIB_CASE(0, read_only_bits_are_not_written),
    TLIB_CASE(0, sequencer_conf_fields_read_back_zero),
    TLIB_CASE(0, unknown_address_reads_ffff_and_sets_trans_f),
    TLIB_CASE(0, instruction_parity_error_writes_nothing),
    TLIB_CASE(0, data_parity_error_writes_nothing),
    TLIB_CASE(0, a_read_checks_data_parity_too),
    TLIB_CASE(0, thirty_one_and_thirty_three_bits_are_rejected),
    TLIB_CASE(0, short_cs_high_time_invalidates_the_frame),
    TLIB_CASE(0, short_trail_time_invalidates_the_frame),
    TLIB_CASE(0, two_chips_share_cs0_by_address),
    TLIB_CASE(0, another_chips_frame_leaves_trans_f),
    TLIB_CASE(0, same_address_on_one_line_contends),
    TLIB_CASE(0, third_chip_answers_on_cs1),
    TLIB_CASE(0, burst_write_then_burst_read),
    TLIB_CASE(0, burst_parity_error_rejects_the_rest),
    TLIB_CASE(0, burst_trailing_bits_are_dropped),
    TLIB_CASE(0, burst_runs_through_an_unknown_address),
    TLIB_CASE(0, clk_mon_write_of_64_bits_uses_the_last_word),
    TLIB_CASE(0, soft_reset_takes_three_codes),
    TLIB_CASE(0, an_access_between_the_codes_restarts_the_sequence),
};

const Tlib_Suite Suite_L9966 = { "L9966", setup, s_cases, TLIB_COUNT(s_cases) };
