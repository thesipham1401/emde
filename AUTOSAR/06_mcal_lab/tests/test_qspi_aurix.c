/* test_qspi_aurix.c - step 0: the QSPI model (QSPI0..QSPI3) with the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fQSPI at 100 MHz. TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
#include "spi_test.h"
#include <string.h>

#define GLOBALCON_RUN (QSPI_GLOBALCON_EN | (4u << QSPI_GLOBALCON_TQ_SHIFT))
/* SCLK = 100 MHz / (5 x 5 x 2) = 2 MHz */
#define ECON_2MHZ     ((4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT))
#define ECON_SBC      ECON_2MHZ                       /* mode 1: CPH = 0 latches on the trailing edge */
#define ECON_EE       (ECON_2MHZ | QSPI_ECON_CPH)     /* mode 0 */
/* SBC: 16 bits, MSB first, lead and trail 2 units = 500 ns, idle 5 units = 1250 ns */
#define BACON_SBC     ((15u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (1u << QSPI_BACON_LEAD_SHIFT) | \
                       (1u << QSPI_BACON_TRAIL_SHIFT) | (4u << QSPI_BACON_IDLE_SHIFT) | (0u << QSPI_BACON_CS_SHIFT))
/* EEPROM: 8 bits, lead, trail and idle 1 unit = 250 ns */
#define BACON_EE      ((7u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | (1u << QSPI_BACON_CS_SHIFT))
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static Vmcu_QspiRegs *s_q;   /* the module under test: QSPI0, the fixture bench's, unless a case moves the bench */

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(s_q->ECON[0], ECON_SBC);
    VMCU_WRITE32(s_q->ECON[1], ECON_EE);
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

static void setup(void)
{
    s_q = QSPI0;
    SpiTest_Fresh();
    setup_registers();
}

static void start(void) { VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN); }
static uint32_t status(void) { return VMCU_READ32(s_q->STATUS); }
static uint32_t rxlevel(void) { return (status() >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t txlevel(void) { return (status() >> QSPI_STATUS_TXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t pop(void) { return VMCU_READ32(s_q->RXEXIT); }
static void sbc(uint32_t w)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_SBC);
    VMCU_WRITE32(s_q->DATAENTRY, w);
}
static void ee(uint32_t b, int last)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_EE | (last ? QSPI_BACON_LAST : 0u));
    VMCU_WRITE32(s_q->DATAENTRY, b);
}

static void reset_values(void)
{
    SpiTest_Fresh();
    EXPECT_EQ(VMCU_READ32(s_q->GLOBALCON), 0u);
    EXPECT_EQ(status(), 0u);
    EXPECT_EQ(VMCU_READ32(s_q->SSOC), 0u);
}

static void disabled_unit_keeps_frames_queued(void)
{
    sbc(0u);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(rxlevel(), 0u);
}

static void sbc_reply_through_the_fifos(void)
{
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    EXPECT_TRUE(status() & QSPI_STATUS_RXF);
    EXPECT_TRUE(status() & QSPI_STATUS_TXF);
    EXPECT_EQ(pop(), 0x0000u);
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(rxlevel(), 0u);
}

static void frame_lasts_lead_bits_and_trail(void)
{
    start();
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void module_clock_comes_from_the_variant(void)
{
    /* the same registers with fQSPI = 200 MHz: every time halves */
    static Vmcu_SpiBench fast;
    fast = SpiTest_Bench;
    fast.mcu.clockHz = 200000000u;
    Vmcu_SetSpiBench(&fast);
    Vmcu_Reset();
    setup_registers();
    start();
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS / 2u - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void baud_follows_tq_q_and_abc(void)
{
    /* A + B + C + 1 = 1 + 2 + 1 + 1 = 5: SCLK = 100 MHz / (5 x 5 x 5) = 800 kHz, 8 bits = 10 us, + 250 + 250 */
    VMCU_WRITE32(s_q->ECON[1], QSPI_ECON_CPH | (4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) |
                                 (2u << QSPI_ECON_B_SHIFT) | (1u << QSPI_ECON_C_SHIFT));
    start();
    ee(0u, 1);
    Vmcu_RunFor(10400u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void full_tx_fifo_sets_the_overflow_flag(void)
{
    uint8_t i;
    for (i = 0u; i < 5u; i++) sbc(0u);
    EXPECT_EQ(txlevel(), 4u);
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(status() & QSPI_STATUS_ERR_TXOVF, 0u);
}

static void full_rx_fifo_sets_the_overflow_flag(void)
{
    uint8_t i;
    start();
    for (i = 0u; i < 4u; i++) sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(100000u);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 4u);
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXOVF);
    EXPECT_EQ(pop(), 0x0000u);
}

static void rxexit_on_empty_fifo_warns(void)
{
    (void)pop();
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXUDF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void last_ends_the_transfer_and_sets_pt1f(void)
{
    DevEeprom_Poke(0x0123u, 0x6Bu);
    start();
    ee(EE_CMD_READ, 0);
    ee(0x01u, 0);
    ee(0x23u, 0);
    ee(0x00u, 0);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(status() & QSPI_STATUS_PT1F, 0u);
    EXPECT_TRUE(SpiWire_Selected(1u));             /* no LAST yet: CS stays low */
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x6Bu);
    ee(0x00u, 1);
    Vmcu_RunFor(100000u);
    EXPECT_TRUE(status() & QSPI_STATUS_PT1F);
    EXPECT_EQ(pop(), DevEeprom_Peek(0x0124u));
}

static void pisel_not_selecting_miso_reads_zero(void)
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT + 1u);
    start();
    ee(EE_CMD_READ, 0);
    ee(0x00u, 0);
    ee(0x00u, 0);
    ee(0x00u, 1);
    Vmcu_RunFor(100000u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x00u);
}

static void oen_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(1u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame did run: only its CS never reached the chip */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void active_high_cs_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u) | QSPI_SSOC_AOL(0u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame did run: only its CS never reached the chip */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void slave_mode_sends_nothing(void)
{
    VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN | (1u << QSPI_GLOBALCON_MS_SHIFT));
    sbc(0u);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void cph_set_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(s_q->ECON[0], ECON_SBC | QSPI_ECON_CPH);   /* mode 0: the classic CPH/CPHA mix-up */
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x8050u);   /* 0x00A1 one bit late: the first bit is undriven (pull-up, 1) = 0x8000, then 0x00A1 >> 1 = 0x0050 */
}

static void too_short_idle_makes_the_sbc_drop_frames(void)
{
    start();
    VMCU_WRITE32(s_q->BACONENTRY, BACON_SBC & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_IDLE_SHIFT));   /* 250 ns */
    VMCU_WRITE32(s_q->DATAENTRY, SBC_REG_DEV_ID << 8);
    VMCU_WRITE32(s_q->DATAENTRY, 0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

/* the fixture bench moved to QSPI2: same pins and ALTs, the module's registers drive the wire */
static void bench_on(uint8_t module)
{
    static Vmcu_SpiBench moved;
    moved = SpiTest_Bench;
    moved.mcu.module = module;
    Vmcu_SetSpiBench(&moved);
    Vmcu_Reset();
    s_q = QSPI(module);
    setup_registers();
}

static void write_to_an_unconnected_module_warns_once(void)
{
    VMCU_WRITE32(QSPI2->GLOBALCON, GLOBALCON_RUN);
    VMCU_WRITE32(QSPI2->SSOC, QSPI_SSOC_OEN(0u));
    VMCU_WRITE32(QSPI2->BACONENTRY, BACON_SBC);
    VMCU_WRITE32(QSPI2->DATAENTRY, 0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI2 has nothing connected on this board") != NULL);
    EXPECT_EQ(VMCU_READ32(QSPI2->STATUS), 0u);              /* no FIFO, no frame */
    EXPECT_EQ(VMCU_READ32(QSPI2->GLOBALCON), GLOBALCON_RUN);  /* the register keeps what was written */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void a_bench_on_qspi2_runs_frames_on_qspi2(void)
{
    bench_on(2u);
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    (void)pop();
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN);           /* QSPI0 is now the unconnected one */
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI0 has nothing connected on this board") != NULL);
}

static void qspi2_sclk_off_its_alt_clocks_nothing(void)
{
    bench_on(2u);
    SpiTest_PinInput(T_SCLK);
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame ran: no clock reached the chip */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void qspi2_pisel_not_selecting_miso_reads_zero(void)
{
    bench_on(2u);
    VMCU_WRITE32(QSPI2->PISEL, T_MISO_SELECT + 1u);
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x0000u);                   /* the SBC answered 0x00A1; MRIS picks another input */
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reset_values),
    TLIB_CASE(0, disabled_unit_keeps_frames_queued),
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, module_clock_comes_from_the_variant),
    TLIB_CASE(0, baud_follows_tq_q_and_abc),
    TLIB_CASE(0, full_tx_fifo_sets_the_overflow_flag),
    TLIB_CASE(0, full_rx_fifo_sets_the_overflow_flag),
    TLIB_CASE(0, rxexit_on_empty_fifo_warns),
    TLIB_CASE(0, last_ends_the_transfer_and_sets_pt1f),
    TLIB_CASE(0, pisel_not_selecting_miso_reads_zero),
    TLIB_CASE(0, oen_zero_never_selects_the_chip),
    TLIB_CASE(0, active_high_cs_never_selects_the_chip),
    TLIB_CASE(0, slave_mode_sends_nothing),
    TLIB_CASE(0, cph_set_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, too_short_idle_makes_the_sbc_drop_frames),
    TLIB_CASE(0, write_to_an_unconnected_module_warns_once),
    TLIB_CASE(0, a_bench_on_qspi2_runs_frames_on_qspi2),
    TLIB_CASE(0, qspi2_sclk_off_its_alt_clocks_nothing),
    TLIB_CASE(0, qspi2_pisel_not_selecting_miso_reads_zero),
};

const Tlib_Suite Suite_Qspi = { "Qspi", setup, s_cases, TLIB_COUNT(s_cases) };
