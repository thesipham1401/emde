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

/* ---------------------------------------------------------------- inputs (6, 12) */
/* CURR_SRC_CTRL_x value: CIS, CTR, CV, SEL, MODE_INV; CV_DW keeps its reset 11b */
static uint16_t CSRC(uint8_t cis, uint8_t ctr, uint8_t cv, uint8_t sel, uint8_t inv)
{
    return (uint16_t)(((uint16_t)cis << L9966_CS_CIS_SHIFT) | ((uint16_t)ctr << L9966_CS_CTR_SHIFT) | ((uint16_t)cv << L9966_CS_CV_SHIFT) |
                      (3u << L9966_CS_CV_DW_SHIFT) | ((uint16_t)sel << L9966_CS_SEL_SHIFT) | inv);
}
static void src0(uint8_t io, uint16_t v) { (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(io), v)); }
static uint16_t dig0(void) { return (uint16_t)(x0(RD(A10, L9966_REG_DIG_IN_STAT)) & 0x7FFFu); }

static void pull_up_and_a_switch_to_ground(void)
{
    normal();
    src0(1u, CSRC(0u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 1u));   /* 250 uA to 5V_REF, always on */
    DevL9966_SetIo(0u, 1u, L9966_IO_RESISTOR, 0u);                /* switch closed */
    EXPECT_EQ(DevL9966_IoMv(0u, 1u), 0u);
    EXPECT_EQ(dig0() & 1u, 0u);
    DevL9966_SetIo(0u, 1u, L9966_IO_OPEN, 0u);                    /* switch open */
    EXPECT_EQ(DevL9966_IoMv(0u, 1u), 5000u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_DIG_IN_STAT)), reply(0u, L9966_REG_DIG_IN_STAT, 0x0001u));
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void current_source_stays_off_until_mode_inv(void)
{
    normal();
    src0(1u, CSRC(0u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 0u));   /* CIS 0000b: control signal 0 = high-Z */
    DevL9966_SetIo(0u, 1u, L9966_IO_OPEN, 0u);
    EXPECT_EQ(dig0() & 1u, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                              /* IO1 floats */
    (void)dig0();
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                              /* once */
    src0(1u, CSRC(0u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 1u));
    EXPECT_EQ(dig0() & 1u, 1u);
}

static void unwired_pins_do_not_warn(void)
{
    normal();
    EXPECT_EQ(dig0(), 0u);                                        /* every pin floats, none is connected */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pull_up_current_into_a_resistor(void)
{
    normal();
    DevL9966_SetIo(0u, 2u, L9966_IO_RESISTOR, 10000u);
    src0(2u, CSRC(0u, L9966_CTR_UTH1, 1u, L9966_SEL_PU_VPRE, 1u));   /* 20 uA */
    EXPECT_EQ(DevL9966_IoMv(0u, 2u), 200u);
    src0(2u, CSRC(0u, L9966_CTR_UTH1, 2u, L9966_SEL_PU_VPRE, 1u));   /* 250 uA */
    EXPECT_EQ(DevL9966_IoMv(0u, 2u), 2500u);
    src0(2u, CSRC(0u, L9966_CTR_UTH1, 5u, L9966_SEL_PU_VPRE, 1u));   /* 5 mA: limited by VPRE */
    EXPECT_EQ(DevL9966_IoMv(0u, 2u), 11800u);
}

static void absolute_thresholds_have_hysteresis(void)
{
    normal();
    src0(3u, CSRC(0u, L9966_CTR_UTH1, 0u, L9966_SEL_HIGHZ, 0u));
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 3100u);
    EXPECT_EQ(dig0() >> 2 & 1u, 0u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 3150u);              /* Vth1_L2H */
    EXPECT_EQ(dig0() >> 2 & 1u, 1u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 2700u);              /* above Vth1_H2L: stays high */
    EXPECT_EQ(dig0() >> 2 & 1u, 1u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 2600u);
    EXPECT_EQ(dig0() >> 2 & 1u, 0u);
    src0(3u, CSRC(0u, L9966_CTR_UTH3, 0u, L9966_SEL_HIGHZ, 0u));
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 5329u);
    EXPECT_EQ(dig0() >> 2 & 1u, 0u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 5330u);              /* Vth3_L2H */
    EXPECT_EQ(dig0() >> 2 & 1u, 1u);
}

static void ratiometric_threshold_follows_vpre(void)
{
    normal();
    src0(3u, CSRC(0u, L9966_CTR_RATIO, 0u, L9966_SEL_HIGHZ, 0u));
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 7787u);              /* 66 % of 11.8 V = 7788 mV */
    EXPECT_EQ(dig0() >> 2 & 1u, 0u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 7788u);
    EXPECT_EQ(dig0() >> 2 & 1u, 1u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 3894u);              /* 33 %: still high */
    EXPECT_EQ(dig0() >> 2 & 1u, 1u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 3893u);
    EXPECT_EQ(dig0() >> 2 & 1u, 0u);
}

static void pull_down_when_the_control_signal_is_low(void)
{
    normal();
    DevL9966_SetIo(0u, 4u, L9966_IO_OPEN, 0u);
    src0(4u, CSRC(0u, L9966_CTR_UTH2, 0u, L9966_SEL_PU_VPRE_PD, 0u));   /* control 0: pull-down */
    EXPECT_EQ(DevL9966_IoMv(0u, 4u), 0u);
    EXPECT_EQ(dig0() >> 3 & 1u, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);                              /* defined, not floating */
    src0(4u, CSRC(0u, L9966_CTR_UTH2, 0u, L9966_SEL_PU_VPRE_PD, 1u));   /* control 1: pull-up to VPRE */
    EXPECT_EQ(DevL9966_IoMv(0u, 4u), 11800u);
}

static void cis_takes_another_channels_comparator(void)
{
    normal();
    src0(1u, CSRC(0u, L9966_CTR_UTH2, 0u, L9966_SEL_HIGHZ, 0u));
    src0(4u, CSRC(1u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 0u));      /* IO4's source follows IO1 */
    DevL9966_SetIo(0u, 1u, L9966_IO_VOLTAGE, 5000u);
    EXPECT_EQ(DevL9966_IoMv(0u, 4u), 5000u);
    DevL9966_SetIo(0u, 1u, L9966_IO_VOLTAGE, 0u);
    EXPECT_EQ(DevL9966_IoMv(0u, 4u), 0u);
}

static void cis_on_its_own_channel_takes_ctrl_cfg(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_CURR_SRC_CTRL(2), CSRC(2u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 0u)));
    (void)x0(WR(A11, L9966_REG_CURR_SRC_CTRL(2), CSRC(2u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 0u)));
    EXPECT_EQ(DevL9966_IoMv(0u, 2u), 0u);                         /* chip 0: CTRL_CFG low */
    EXPECT_EQ(DevL9966_IoMv(1u, 2u), 5000u);                      /* chip 1: CTRL_CFG high (AUX_EVENCH = 1) */
}

static void io13_to_15_pull_up_to_vpre_only(void)
{
    normal();
    src0(13u, CSRC(0u, L9966_CTR_UTH2, 2u, L9966_SEL_PU_5V, 1u));
    EXPECT_EQ(DevL9966_IoMv(0u, 13u), 11800u);
}

static void vvar_follows_var_v(void)
{
    normal();
    src0(5u, CSRC(0u, L9966_CTR_UTH2, 1u, L9966_SEL_PU_VVAR, 1u));
    EXPECT_EQ(DevL9966_IoMv(0u, 5u), 800u);                       /* VAR_V reset 00000b */
    (void)x0(WR(A10, L9966_REG_DWT_VOLT_SRC, 10u));
    EXPECT_EQ(DevL9966_IoMv(0u, 5u), 1300u);
    src0(5u, CSRC(0u, L9966_CTR_UTH2, 0u, L9966_SEL_PU_VVAR, 1u));   /* 1 uA to VVAR */
    DevL9966_SetIo(0u, 5u, L9966_IO_RESISTOR, 1000000u);
    EXPECT_EQ(DevL9966_IoMv(0u, 5u), 1000u);
}

/* ---------------------------------------------------------------- single conversion (9.1) */
/* start a single conversion on chip 0: ADC_MUX code, PUP_DIV, 1 = voltage (ADC1) / 0 = resistance (ADC2) */
static void sc0(uint8_t mux, uint8_t pup, uint8_t volt)
{
    (void)x0(WR(A10, L9966_REG_SC_CONF, (uint16_t)(L9966_SC_ADC_RUN | ((uint16_t)mux << L9966_SC_MUX_SHIFT) |
                                                    ((uint16_t)pup << L9966_PUP_DIV_SHIFT) | volt)));
}
/* a conversion run to its end; the result as DevL9966_Reg shows it */
static uint16_t conv0(uint8_t mux, uint8_t pup, uint8_t volt)
{
    sc0(mux, pup, volt);
    Vmcu_RunFor(500u * US);
    return DevL9966_Reg(0u, L9966_REG_SC_RESULT);
}

static void adc1_code_follows_the_full_scale(void)
{
    normal();
    DevL9966_SetIo(0u, 1u, L9966_IO_VOLTAGE, 2500u);
    EXPECT_EQ(conv0(1u, 0u, 1u), L9966_NEW_RESULT | 2048u);   /* 5 V */
    EXPECT_EQ(conv0(1u, 1u, 1u), L9966_NEW_RESULT | 512u);    /* 20 V */
    EXPECT_EQ(conv0(1u, 2u, 1u), L9966_NEW_RESULT | 256u);    /* 40 V */
    EXPECT_EQ(conv0(1u, 3u, 1u), L9966_NEW_RESULT | 4095u);   /* 1.25 V: clamped */
}

static void adc_run_reads_one_until_the_end_of_the_conversion(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_ADC_TIMING, 2u << L9966_CT_AD_SHIFT));   /* 16 us */
    sc0(1u, 1u, 1u);                                 /* 16 + 15 (settling at 20 V) + 40 = 71 us; 1 us gone */
    Vmcu_RunFor(68u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF) & L9966_SC_ADC_RUN, L9966_SC_ADC_RUN);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0u);
    Vmcu_RunFor(3u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF) & L9966_SC_ADC_RUN, 0u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), L9966_NEW_RESULT | 0u);
}

static void internal_channels_ignore_pup_div(void)
{
    normal();
    EXPECT_EQ(conv0(L9966_MUX_UBSW, 1u, 1u) & 0xFFFu, 1191u);   /* 12 V / 33 on 1.25 V (Table 29) */
    EXPECT_EQ(conv0(L9966_MUX_VI5V, 2u, 1u) & 0xFFFu, 3996u);   /* 5 V / 4.1 */
    EXPECT_EQ(conv0(L9966_MUX_VIX, 0u, 1u) & 0xFFFu, 0u);
    EXPECT_EQ(conv0(L9966_MUX_DEBUG, 1u, 1u) & 0xFFFu, 3244u);  /* 0.99 V */
    EXPECT_EQ(conv0(L9966_MUX_BG, 1u, 1u) & 0xFFFu, 2057u);     /* 1.24 V / 1.975 */
    EXPECT_EQ(conv0(L9966_MUX_TJ, 1u, 1u) & 0xFFFu, 2151u);     /* 25 C */
    EXPECT_EQ(conv0(21u, 0u, 1u) & 0xFFFu, 0u);                 /* invalid code */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void new_result_flag_clears_on_read(void)
{
    normal();
    DevL9966_SetIo(0u, 1u, L9966_IO_VOLTAGE, 2500u);
    (void)conv0(1u, 0u, 1u);
    EXPECT_EQ(x0(RD(A10, L9966_REG_SC_RESULT)), reply(0u, L9966_REG_SC_RESULT, L9966_NEW_RESULT | 2048u));
    EXPECT_EQ(x0(RD(A10, L9966_REG_SC_RESULT)), reply(0u, L9966_REG_SC_RESULT, 2048u));   /* the result stays */
}

static void adc2_measures_a_resistance(void)
{
    normal();
    DevL9966_SetIo(0u, 2u, L9966_IO_RESISTOR, 4700u);
    EXPECT_EQ(conv0(2u, 1u, 0u), 0x5000u);           /* 4700 / 470 (RR1) x 2048 */
    EXPECT_EQ(x0(RD(A10, L9966_REG_SC_RESULT)), reply(0u, L9966_REG_SC_RESULT, 0x5000u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0u);   /* the whole register clears on read */
    EXPECT_EQ(conv0(2u, 2u, 0u), 1069u);             /* RR2 9 kohm */
    DevL9966_SetIo(0u, 2u, L9966_IO_OPEN, 0u);
    EXPECT_EQ(conv0(2u, 3u, 0u), 0x7FFFu);           /* open: full scale */
    EXPECT_EQ(conv0(L9966_MUX_UBSW, 1u, 0u), 0u);    /* ADC2 measures IO1-12 only */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void adc2_time_follows_ct_pu(void)
{
    normal();
    DevL9966_SetIo(0u, 2u, L9966_IO_RESISTOR, 4700u);
    (void)x0(WR(A10, L9966_REG_ADC_TIMING, 1u << L9966_CT_PU1_SHIFT));   /* 200 us for RR1 */
    sc0(2u, 1u, 0u);                                 /* 200 + 40 us; 1 us gone */
    Vmcu_RunFor(236u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0u);
    Vmcu_RunFor(5u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0x5000u);
}

static void adc2_warns_without_pull_up_or_on_a_voltage(void)
{
    normal();
    DevL9966_SetIo(0u, 2u, L9966_IO_RESISTOR, 4700u);
    EXPECT_EQ(conv0(2u, 0u, 0u), 0u);                /* PUP_DIV 00b: no pull-up */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    DevL9966_SetIo(0u, 2u, L9966_IO_VOLTAGE, 3000u);
    EXPECT_EQ(conv0(2u, 1u, 0u), 0x7FFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);
}

static void io13_on_adc1_needs_uth2_or_ratiometric(void)
{
    normal();
    DevL9966_SetIo(0u, 13u, L9966_IO_VOLTAGE, 1000u);
    EXPECT_EQ(conv0(L9966_MUX_IO13, 0u, 1u) & 0xFFFu, 3276u);   /* 1.25 V full scale; CTR = UTh1 */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    src0(13u, CSRC(0u, L9966_CTR_UTH2, 0u, L9966_SEL_HIGHZ, 0u));
    EXPECT_EQ(conv0(L9966_MUX_IO13, 0u, 1u) & 0xFFFu, 3276u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void converting_a_floating_pin_warns_once(void)
{
    normal();
    DevL9966_SetIo(0u, 6u, L9966_IO_OPEN, 0u);
    EXPECT_EQ(conv0(6u, 0u, 1u) & 0xFFFu, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    (void)conv0(6u, 0u, 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void int_sc_sets_the_flag_and_pulses_int(void)
{
    normal();
    EXPECT_EQ(DevL9966_Int(0u), 1);
    sc0(1u, 0u, 1u);                                 /* 41.5 us; 1 us gone */
    Vmcu_RunFor(45u * US);
    EXPECT_EQ(DevL9966_Int(0u), 0);                  /* 16 us pulse (14.3) */
    EXPECT_EQ(DevL9966_Int(1u), 1);
    Vmcu_RunFor(15u * US);
    EXPECT_EQ(DevL9966_Int(0u), 1);
    EXPECT_EQ(x0(RD(A10, L9966_REG_SQNCR_INT_MSK_FLG)), reply(0u, L9966_REG_SQNCR_INT_MSK_FLG, L9966_INT_SC));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SQNCR_INT_MSK_FLG), 0u);   /* clear on read */
}

static void masked_int_sc_sets_only_the_flag(void)
{
    normal();
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, L9966_CFG_SC));
    sc0(1u, 0u, 1u);
    Vmcu_RunFor(45u * US);
    EXPECT_EQ(DevL9966_Int(0u), 1);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SQNCR_INT_MSK_FLG), L9966_CFG_SC | L9966_INT_SC);
}

static void rst_low_drops_a_conversion(void)
{
    normal();
    sc0(1u, 0u, 1u);
    DevL9966_SetRst(0u, 0);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF), 0u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SQNCR_INT_MSK_FLG), 0u);
    EXPECT_EQ(DevL9966_Int(0u), 1);
}

/* ---------------------------------------------------------------- sequencer (9.2) */
/* SQNCR_CMD_line on chip 0: next line, PUP_DIV, 1 = voltage / 0 = resistance */
static void cmd0(uint8_t line, uint8_t nxt, uint8_t pup, uint8_t volt)
{
    (void)x0(WR(A10, L9966_REG_SQNCR_CMD(line), (uint16_t)(((uint16_t)nxt << L9966_NXT_PC_SHIFT) | ((uint16_t)pup << L9966_PUP_DIV_SHIFT) | volt)));
}
static void ctrl0(uint16_t v) { (void)x0(WR(A10, L9966_REG_SQNCR_CTRL, v)); }
static uint16_t ctrlNow(void) { return DevL9966_Reg(0u, L9966_REG_SQNCR_CTRL); }
static void copy0(void) { (void)x0(RD(A10, L9966_REG_SQNCR_RSLT_COPY)); }
static uint16_t res0(uint8_t line) { return DevL9966_Reg(0u, L9966_REG_SQNCR_RESULT(line)); }
static uint16_t flags0(void) { return DevL9966_Reg(0u, L9966_REG_SQNCR_INT_MSK_FLG); }
#define EU1(pc) ((uint16_t)(((uint16_t)(pc) << L9966_INIT_PC_EU1_SHIFT) | L9966_EU1_EN))
#define EU2(pc) ((uint16_t)(((uint16_t)(pc) << L9966_INIT_PC_EU2_SHIFT) | L9966_EU2_EN))

/* IO1 1.0 V, IO2 2.0 V, IO3 3.0 V on chip 0 */
static void inputs0(void)
{
    normal();
    DevL9966_SetIo(0u, 1u, L9966_IO_VOLTAGE, 1000u);
    DevL9966_SetIo(0u, 2u, L9966_IO_VOLTAGE, 2000u);
    DevL9966_SetIo(0u, 3u, L9966_IO_VOLTAGE, 3000u);
}

static void open_loop_runs_once_and_clears_eu_en(void)
{
    inputs0();
    cmd0(1u, 2u, 0u, 1u);
    cmd0(2u, 0u, 0u, 1u);                            /* ENDLOOP */
    ctrl0(EU1(1u));
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
    EXPECT_EQ(flags0() & L9966_INT_EU1, L9966_INT_EU1);
    EXPECT_EQ(res0(1u), 0u);                         /* in the internal buffer until a copy */
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);
    EXPECT_EQ(res0(2u), L9966_NEW_RESULT | 1638u);
}

static void closed_loop_runs_until_stopped(void)
{
    inputs0();
    cmd0(1u, 2u, 0u, 1u);
    cmd0(2u, 1u, 0u, 1u);                            /* back to line 1 */
    ctrl0(EU1(1u));
    Vmcu_RunFor(500u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, L9966_EU1_EN);
    EXPECT_EQ(flags0() & L9966_INT_EU1, 0u);         /* INT_EU1_CONF = 0000b: no interrupt in a closed loop */
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, 1u << L9966_INT_EU1_CONF_SHIFT));
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(flags0() & L9966_INT_EU1, L9966_INT_EU1);   /* line 2 points back to line 1 */
    ctrl0(0u);
    EXPECT_EQ(ctrlNow(), 1u << L9966_INIT_PC_EU1_SHIFT);   /* a write while running only clears EUx_EN, EUx_SYNC_EN */
    Vmcu_RunFor(100u * US);
    copy0();
    (void)x0(RD(A10, L9966_REG_SQNCR_RESULT(1)));
    Vmcu_RunFor(200u * US);
    copy0();
    EXPECT_EQ(res0(1u), 819u);                       /* nothing new since the stop */
}

static void init_pc_zero_blocks_and_writes_are_ignored_while_running(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0(L9966_EU1_EN);                             /* INIT_PC_EU1 = 0000b */
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(ctrlNow(), L9966_EU1_EN);              /* blocked: EU1_EN stays 1, nothing runs */
    EXPECT_EQ(flags0(), 0u);
    ctrl0(EU1(1u) | L9966_EU1_SYNC_EN);              /* ignored while EU1_EN = 1 (9.2.1) */
    EXPECT_EQ(ctrlNow(), L9966_EU1_EN);
    ctrl0(0u);                                       /* stopping is allowed */
    EXPECT_EQ(ctrlNow(), 0u);
    ctrl0(EU1(1u));
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
    EXPECT_EQ(flags0() & L9966_INT_EU1, L9966_INT_EU1);
}

static void copy_command_follows_table_25(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0(EU1(1u));
    Vmcu_RunFor(100u * US);
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);    /* new measurement */
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);    /* no readout, no new measurement: flag stays */
    EXPECT_EQ(x0(RD(A10, L9966_REG_SQNCR_RESULT(1))), reply(0u, L9966_REG_SQNCR_RESULT(1), L9966_NEW_RESULT | 819u));
    EXPECT_EQ(res0(1u), 819u);
    copy0();
    EXPECT_EQ(res0(1u), 819u);                       /* readout, no new measurement: no flag */
    copy0();
    EXPECT_EQ(res0(1u), 819u);                       /* read once, copied twice: still no flag (model, Table 25) */
    ctrl0(EU1(1u));
    Vmcu_RunFor(100u * US);
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);    /* readout, new measurement */
}

static void adc2_sequencer_result_clears_on_read(void)
{
    normal();
    DevL9966_SetIo(0u, 2u, L9966_IO_RESISTOR, 4700u);
    cmd0(2u, 0u, 1u, 0u);                            /* RR1, resistance */
    ctrl0(EU1(2u));
    Vmcu_RunFor(100u * US);
    copy0();
    EXPECT_EQ(x0(RD(A10, L9966_REG_SQNCR_RESULT(2))), reply(0u, L9966_REG_SQNCR_RESULT(2), 0x5000u));
    EXPECT_EQ(res0(2u), 0u);
    copy0();
    EXPECT_EQ(res0(2u), 0u);                         /* already read, nothing new */
}

static void eu_interrupt_pulses_unless_masked(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0(EU1(1u));                                  /* 41.5 us; 1 us gone */
    Vmcu_RunFor(45u * US);
    EXPECT_EQ(DevL9966_Int(0u), 0);
    Vmcu_RunFor(20u * US);
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, L9966_CFG_EU1));
    ctrl0(EU1(1u));
    Vmcu_RunFor(45u * US);
    EXPECT_EQ(DevL9966_Int(0u), 1);
    EXPECT_EQ(flags0(), L9966_CFG_EU1 | L9966_INT_EU1);
}

static void single_conversion_goes_before_eu1(void)
{
    inputs0();
    cmd0(1u, 1u, 0u, 1u);                            /* EU1: line 1 forever on ADC1 */
    ctrl0(EU1(1u));
    Vmcu_RunFor(10u * US);
    sc0(3u, 0u, 1u);                                 /* waits for the conversion in progress only */
    Vmcu_RunFor(80u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), L9966_NEW_RESULT | 2457u);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, L9966_EU1_EN);
}

static void eu1_keeps_adc1_until_its_loop_end(void)
{
    inputs0();
    DevL9966_SetIo(0u, 4u, L9966_IO_VOLTAGE, 4000u);
    cmd0(1u, 2u, 0u, 1u);
    cmd0(2u, 1u, 0u, 1u);                            /* EU1: lines 1, 2 forever */
    cmd0(3u, 4u, 0u, 1u);
    cmd0(4u, 3u, 0u, 1u);                            /* EU2: lines 3, 4 forever; all on ADC1 */
    ctrl0(EU1(1u) | EU2(3u));                        /* a conflict on the first lines: EU2 first (Figure 23) */
    Vmcu_RunFor(45u * US);
    copy0();
    EXPECT_EQ(res0(3u), L9966_NEW_RESULT | 2457u);
    EXPECT_EQ(res0(1u), 0u);
    Vmcu_RunFor(500u * US);
    copy0();
    EXPECT_EQ(res0(4u), 0u);                         /* EU1 goes first and never ends a loop (INT_EU1_CONF = 0000b) */
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, 1u << L9966_INT_EU1_CONF_SHIFT));
    Vmcu_RunFor(200u * US);
    copy0();
    EXPECT_EQ(res0(4u), L9966_NEW_RESULT | 3276u);   /* EU1 yields once per loop (9.2.3) */
}

static void eus_on_different_adcs_run_together(void)
{
    inputs0();
    DevL9966_SetIo(0u, 4u, L9966_IO_RESISTOR, 4700u);
    cmd0(1u, 0u, 0u, 1u);                            /* EU1: ADC1, 41.5 us */
    cmd0(4u, 0u, 1u, 0u);                            /* EU2: ADC2, 40 us */
    ctrl0(EU1(1u) | EU2(4u));
    Vmcu_RunFor(45u * US);
    EXPECT_EQ(ctrlNow() & (L9966_EU1_EN | L9966_EU2_EN), 0u);
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);
    EXPECT_EQ(res0(4u), 0x5000u);
}

static void stopping_finishes_the_conversion_without_an_interrupt(void)
{
    inputs0();
    cmd0(1u, 1u, 0u, 1u);
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, 1u << L9966_INT_EU1_CONF_SHIFT));
    ctrl0(EU1(1u));
    Vmcu_RunFor(10u * US);
    ctrl0(0u);                                       /* during the first conversion */
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(flags0() & L9966_INT_EU1, 0u);
    EXPECT_EQ(DevL9966_Int(0u), 1);
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);
}

static void stop_start_stop_leaves_the_unit_stopped(void)
{
    inputs0();
    cmd0(1u, 1u, 0u, 1u);                            /* closed loop on line 1 */
    ctrl0(EU1(1u));
    Vmcu_RunFor(10u * US);
    ctrl0(0u);                                       /* stop, start, stop during the first conversion */
    ctrl0(EU1(1u));
    ctrl0(0u);
    Vmcu_RunFor(15u * US);                           /* the first conversion has ended, a stale restart would run another */
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
    copy0();
    (void)x0(RD(A10, L9966_REG_SQNCR_RESULT(1)));
    Vmcu_RunFor(200u * US);
    copy0();
    EXPECT_EQ(res0(1u), 819u);                       /* no new measurement followed the stop */
}

static void stop_then_start_starts_over_and_keeps_running(void)
{
    inputs0();
    cmd0(1u, 2u, 0u, 1u);                            /* loop 1 -> 2 -> 1; NXT_PC of line 1 is 2, INIT_PC_EU1 is 1 */
    cmd0(2u, 1u, 0u, 1u);
    ctrl0(EU1(1u));
    Vmcu_RunFor(10u * US);
    ctrl0(0u);                                       /* stop, then start before the first conversion ends */
    ctrl0(EU1(1u));
    Vmcu_RunFor(15u * US);                           /* line 1 has ended */
    copy0();
    (void)x0(RD(A10, L9966_REG_SQNCR_RESULT(1)));
    Vmcu_RunFor(40u * US);                           /* the next conversion has ended, the one after has not */
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, L9966_EU1_EN);
    copy0();
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);    /* back at INIT_PC_EU1 (line 1), not on at NXT_PC */
    EXPECT_EQ(res0(2u), 0u);
    Vmcu_RunFor(100u * US);
    copy0();
    EXPECT_EQ(res0(2u), L9966_NEW_RESULT | 1638u);   /* and it keeps running */
}

static void sc_conf_is_frozen_while_adc_run_is_one(void)
{
    inputs0();
    cmd0(1u, 1u, 0u, 1u);                            /* EU1 holds ADC1 */
    ctrl0(EU1(1u));
    Vmcu_RunFor(10u * US);
    sc0(3u, 0u, 1u);                                 /* pending behind the conversion in progress */
    sc0(2u, 0u, 1u);                                 /* ignored: ADC_RUN = 1 */
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF) >> L9966_SC_MUX_SHIFT & 0x1Fu, 3u);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), L9966_NEW_RESULT | 2457u);   /* IO3, not IO2 */
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF) & L9966_SC_ADC_RUN, 0u);
    EXPECT_EQ(flags0() & L9966_INT_SC, L9966_INT_SC);
}

/* an EU2 closed loop with INT_EU2_CONF = 0011b: did INT go low within 300 us? */
static int eu2_loop_pulses(uint16_t mskFlg)
{
    unsigned i;
    int low = 0;
    inputs0();
    cmd0(3u, 4u, 0u, 1u);
    cmd0(4u, 3u, 0u, 1u);
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, (uint16_t)(mskFlg | (3u << L9966_INT_EU2_CONF_SHIFT))));
    ctrl0(EU2(3u));
    for (i = 0u; i < 300u; i++) {
        Vmcu_RunFor(1u * US);
        if (DevL9966_Int(0u) == 0) low = 1;
    }
    return low;
}

static void eu2_closed_loop_raises_int_eu2(void)
{
    EXPECT_EQ(eu2_loop_pulses(0u), 1);
    EXPECT_EQ(flags0() & L9966_INT_EU2, L9966_INT_EU2);
}

static void masked_int_eu2_sets_only_the_flag(void)
{
    EXPECT_EQ(eu2_loop_pulses(L9966_CFG_EU2), 0);
    EXPECT_EQ(flags0() & L9966_INT_EU2, L9966_INT_EU2);
}

static void soft_reset_drops_a_conversion(void)
{
    normal();
    sc0(1u, 0u, 1u);
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x9u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x6u));
    (void)x0(WR(A10, L9966_REG_SOFT_RST_CMD, 0x3u));
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_CONF) & L9966_SC_ADC_RUN, 0u);
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_SC_RESULT), 0u);
    EXPECT_EQ(flags0() & L9966_INT_SC, 0u);
}

static void a_second_interrupt_during_a_pulse_changes_nothing(void)
{
    inputs0();
    DevL9966_SetIo(0u, 4u, L9966_IO_RESISTOR, 4700u);
    cmd0(1u, 0u, 0u, 1u);                            /* EU1: ADC1, ends 1.5 us after EU2 */
    cmd0(4u, 0u, 1u, 0u);                            /* EU2: ADC2 */
    ctrl0(EU1(1u) | EU2(4u));
    Vmcu_RunFor(38u * US);
    EXPECT_EQ(DevL9966_Int(0u), 1);
    Vmcu_RunFor(7u * US);                            /* first interrupt at about 39 us */
    EXPECT_EQ(DevL9966_Int(0u), 0);
    EXPECT_EQ(flags0() & (L9966_INT_EU1 | L9966_INT_EU2), L9966_INT_EU1 | L9966_INT_EU2);
    Vmcu_RunFor(10800u);                             /* 55.8 us: 16 us after the first, before an extended pulse ends */
    EXPECT_EQ(DevL9966_Int(0u), 1);
}

/* ---------------------------------------------------------------- SYNC (9.2.2, Table 26) */
static void sync_starts_a_unit_after_the_glitch_filter(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0((uint16_t)((1u << L9966_INIT_PC_EU1_SHIFT) | L9966_EU1_SYNC_EN));
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(4u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
    Vmcu_RunFor(1u * US);                            /* tSYNC-glitch 4.7 us */
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, L9966_EU1_EN);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
    EXPECT_EQ(flags0() & L9966_INT_EU1, L9966_INT_EU1);
}

static void a_short_sync_pulse_is_filtered(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0((uint16_t)((1u << L9966_INIT_PC_EU1_SHIFT) | L9966_EU1_SYNC_EN));
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(3u * US);
    DevL9966_SetSync(0u, 0);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
}

static void sync_copies_the_results_when_enabled(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0(EU1(1u));                                  /* SYNC_COPY_CMD_EN = 0 */
    Vmcu_RunFor(100u * US);
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(res0(1u), 0u);
    DevL9966_SetSync(0u, 0);
    ctrl0(L9966_SYNC_COPY_EN);
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(res0(1u), L9966_NEW_RESULT | 819u);
}

static void a_running_unit_ignores_sync(void)
{
    inputs0();
    cmd0(1u, 0u, 0u, 1u);
    ctrl0((uint16_t)((1u << L9966_INIT_PC_EU1_SHIFT) | L9966_EU1_SYNC_EN));
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(10u * US);
    DevL9966_SetSync(0u, 0);
    Vmcu_RunFor(5u * US);
    DevL9966_SetSync(0u, 1);                         /* during the conversion */
    Vmcu_RunFor(50u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);         /* one run only */
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(ctrlNow() & L9966_EU1_EN, 0u);
}

static void sync_starts_eu2_while_eu1_runs(void)
{
    inputs0();
    cmd0(1u, 1u, 0u, 1u);                            /* EU1: line 1 forever */
    cmd0(3u, 0u, 0u, 1u);                            /* EU2: line 3 once */
    (void)x0(WR(A10, L9966_REG_SQNCR_INT_MSK_FLG, 1u << L9966_INT_EU1_CONF_SHIFT));
    ctrl0((uint16_t)(EU1(1u) | L9966_EU2_SYNC_EN | (3u << L9966_INIT_PC_EU2_SHIFT)));
    Vmcu_RunFor(10u * US);
    DevL9966_SetSync(0u, 1);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(ctrlNow() & (L9966_EU1_EN | L9966_EU2_EN), L9966_EU1_EN);   /* EU2 ran once at EU1's loop end */
    EXPECT_EQ(flags0() & L9966_INT_EU2, L9966_INT_EU2);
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
    TLIB_CASE(0, pull_up_and_a_switch_to_ground),
    TLIB_CASE(0, current_source_stays_off_until_mode_inv),
    TLIB_CASE(0, unwired_pins_do_not_warn),
    TLIB_CASE(0, pull_up_current_into_a_resistor),
    TLIB_CASE(0, absolute_thresholds_have_hysteresis),
    TLIB_CASE(0, ratiometric_threshold_follows_vpre),
    TLIB_CASE(0, pull_down_when_the_control_signal_is_low),
    TLIB_CASE(0, cis_takes_another_channels_comparator),
    TLIB_CASE(0, cis_on_its_own_channel_takes_ctrl_cfg),
    TLIB_CASE(0, io13_to_15_pull_up_to_vpre_only),
    TLIB_CASE(0, vvar_follows_var_v),
    TLIB_CASE(0, adc1_code_follows_the_full_scale),
    TLIB_CASE(0, adc_run_reads_one_until_the_end_of_the_conversion),
    TLIB_CASE(0, internal_channels_ignore_pup_div),
    TLIB_CASE(0, new_result_flag_clears_on_read),
    TLIB_CASE(0, adc2_measures_a_resistance),
    TLIB_CASE(0, adc2_time_follows_ct_pu),
    TLIB_CASE(0, adc2_warns_without_pull_up_or_on_a_voltage),
    TLIB_CASE(0, io13_on_adc1_needs_uth2_or_ratiometric),
    TLIB_CASE(0, converting_a_floating_pin_warns_once),
    TLIB_CASE(0, int_sc_sets_the_flag_and_pulses_int),
    TLIB_CASE(0, masked_int_sc_sets_only_the_flag),
    TLIB_CASE(0, rst_low_drops_a_conversion),
    TLIB_CASE(0, open_loop_runs_once_and_clears_eu_en),
    TLIB_CASE(0, closed_loop_runs_until_stopped),
    TLIB_CASE(0, init_pc_zero_blocks_and_writes_are_ignored_while_running),
    TLIB_CASE(0, copy_command_follows_table_25),
    TLIB_CASE(0, adc2_sequencer_result_clears_on_read),
    TLIB_CASE(0, eu_interrupt_pulses_unless_masked),
    TLIB_CASE(0, single_conversion_goes_before_eu1),
    TLIB_CASE(0, eu1_keeps_adc1_until_its_loop_end),
    TLIB_CASE(0, eus_on_different_adcs_run_together),
    TLIB_CASE(0, stopping_finishes_the_conversion_without_an_interrupt),
    TLIB_CASE(0, stop_start_stop_leaves_the_unit_stopped),
    TLIB_CASE(0, stop_then_start_starts_over_and_keeps_running),
    TLIB_CASE(0, sc_conf_is_frozen_while_adc_run_is_one),
    TLIB_CASE(0, eu2_closed_loop_raises_int_eu2),
    TLIB_CASE(0, masked_int_eu2_sets_only_the_flag),
    TLIB_CASE(0, soft_reset_drops_a_conversion),
    TLIB_CASE(0, a_second_interrupt_during_a_pulse_changes_nothing),
    TLIB_CASE(0, sync_starts_a_unit_after_the_glitch_filter),
    TLIB_CASE(0, a_short_sync_pulse_is_filtered),
    TLIB_CASE(0, sync_copies_the_results_when_enabled),
    TLIB_CASE(0, a_running_unit_ignores_sync),
    TLIB_CASE(0, sync_starts_eu2_while_eu1_runs),
};

const Tlib_Suite Suite_L9966 = { "L9966", setup, s_cases, TLIB_COUNT(s_cases) };
