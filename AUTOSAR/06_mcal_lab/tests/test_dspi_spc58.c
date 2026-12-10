/* test_dspi_spc58.c - step 0: the DSPI_0 model with the legacy lab chips (legacy_chips.h): the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fPER at 16 MHz: one module clock = 62.5 ns. */
#include "spi_test.h"
#include "legacy_chips.h"
#include <string.h>

/* the SPC58 fixture's Spi notifications; no SPC58 suite counts them */
void Test_SpiSbcJobEnd(void) { }
void Test_SpiSbcSeqEnd(void) { }
void Test_SpiEeSeqEnd(void) { }

/* SBC: mode 1, 16 bits, SCK 16 MHz / 2 / 4 = 2 MHz, lead and trail 8 clocks = 500 ns, idle 32 clocks = 2000 ns */
#define CTAR_SBC  ((15u << DSPI_CTAR_FMSZ_SHIFT) | DSPI_CTAR_CPHA | (1u << DSPI_CTAR_BR_SHIFT) | \
                   (2u << DSPI_CTAR_CSSCK_SHIFT) | (2u << DSPI_CTAR_ASC_SHIFT) | (4u << DSPI_CTAR_DT_SHIFT))
/* EEPROM: mode 0, 8 bits, 2 MHz, lead, trail and idle 2 clocks = 125 ns */
#define CTAR_EE   ((7u << DSPI_CTAR_FMSZ_SHIFT) | (1u << DSPI_CTAR_BR_SHIFT))
#define SBC_FRAME_NS (500u + 16u * 500u + 500u)
#define TO_SBC(w)    (DSPI_PUSHR_PCS(0u) | (w))
#define TO_EE(b, c)  (DSPI_PUSHR_PCS(1u) | (1u << DSPI_PUSHR_CTAS_SHIFT) | ((c) ? DSPI_PUSHR_CONT : 0u) | (b))

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], T_MISO_SELECT);
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC);
    VMCU_WRITE32(DSPI_0->CTAR[1], CTAR_EE);
}

/* the fixture bench has no chip on the wire: SBC-A goes on CS0 and EE-A on CS1, after every Vmcu_Reset */
static void fresh(void)
{
    SpiTest_Fresh();
    Legacy_Attach(&Legacy_SbcA, &Legacy_EeA);
}

static void setup(void)
{
    fresh();
    setup_registers();
}

static void start(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u));
}

static uint32_t sr(void) { return VMCU_READ32(DSPI_0->SR); }
static uint32_t rxctr(void) { return (sr() >> DSPI_SR_RXCTR_SHIFT) & DSPI_SR_CTR_MASK; }
static uint32_t txctr(void) { return (sr() >> DSPI_SR_TXCTR_SHIFT) & DSPI_SR_CTR_MASK; }
static uint32_t pop(void) { return VMCU_READ32(DSPI_0->POPR); }
static void push(uint32_t v) { VMCU_WRITE32(DSPI_0->PUSHR, v); }

static void reset_values(void)
{
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_MDIS | DSPI_MCR_HALT);
    EXPECT_EQ(sr(), DSPI_SR_TFFF);
    fresh();
    EXPECT_EQ(VMCU_READ32(DSPI_0->CTAR[0]), 0x78000000u);
}

static void mdis_loses_frames_and_halt_keeps_them_queued(void)
{
    push(TO_SBC(0u));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txctr(), 0u);              /* MDIS = 1: lost */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_PCSIS(0u) | DSPI_MCR_HALT);
    push(TO_SBC(0u));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_EQ(rxctr(), 0u);
    EXPECT_EQ(sr() & DSPI_SR_TXRXS, 0u);
}

static void sbc_reply_through_the_fifos(void)
{
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 2u);
    EXPECT_TRUE(sr() & DSPI_SR_TCF);
    EXPECT_TRUE(sr() & DSPI_SR_RFDF);
    EXPECT_EQ(pop(), 0x0000u);
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(sr() & DSPI_SR_RFDF, 0u);
}

static void frame_lasts_lead_bits_and_trail(void)
{
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void module_clock_comes_from_the_variant(void)
{
    /* the same registers with fPER = 32 MHz: every time halves */
    static Vmcu_SpiBench fast;
    fast = SpiTest_Bench;
    fast.mcu.clockHz = 32000000u;
    Vmcu_SetSpiBench(&fast);
    Vmcu_Reset();
    Legacy_Attach(&Legacy_SbcA, &Legacy_EeA);
    setup_registers();
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS / 2u - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void baud_follows_pbr_br_and_dbr(void)
{
    /* PBR = 5, BR = 8: SCK = 16 MHz / 40 = 400 kHz, 8 bits = 20 us, + 125 + 125 */
    uint32_t ctar = (7u << DSPI_CTAR_FMSZ_SHIFT) | (2u << DSPI_CTAR_PBR_SHIFT) | (3u << DSPI_CTAR_BR_SHIFT);
    VMCU_WRITE32(DSPI_0->CTAR[1], ctar);
    start();
    push(TO_EE(0u, 0));
    Vmcu_RunFor(20150u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
    (void)pop();
    VMCU_WRITE32(DSPI_0->CTAR[1], ctar | DSPI_CTAR_DBR);   /* double: 800 kHz, 10 us */
    push(TO_EE(0u, 0));
    Vmcu_RunFor(10150u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void eoq_stops_the_queue_until_eoqf_is_cleared(void)
{
    start();
    push(TO_SBC(0u) | DSPI_PUSHR_EOQ);
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 1u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_TRUE(sr() & DSPI_SR_EOQF);
    EXPECT_EQ(sr() & DSPI_SR_TXRXS, 0u);
    VMCU_WRITE32(DSPI_0->SR, DSPI_SR_EOQF);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 2u);
}

static void full_tx_fifo_loses_the_entry(void)
{
    uint8_t i;
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_HALT);
    for (i = 0u; i < 5u; i++) push(TO_SBC(0u));
    EXPECT_EQ(txctr(), 4u);
    EXPECT_EQ(sr() & DSPI_SR_TFFF, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void full_rx_fifo_sets_rfof_and_drops_the_frame(void)
{
    uint8_t i;
    start();
    for (i = 0u; i < 4u; i++) push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(100000u);
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 4u);
    EXPECT_TRUE(sr() & DSPI_SR_RFOF);
    EXPECT_EQ(pop(), 0x0000u);           /* the oldest frame is kept */
}

static void popr_on_empty_fifo_warns(void)
{
    (void)pop();
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void clr_rxf_flushes_the_rx_fifo(void)
{
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 1u);
    VMCU_WRITE32(DSPI_0->MCR, VMCU_READ32(DSPI_0->MCR) | DSPI_MCR_CLR_RXF);
    EXPECT_EQ(rxctr(), 0u);
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & DSPI_MCR_CLR_RXF, 0u);   /* self-clearing */
}

static void eeprom_read_with_cont_frames(void)
{
    DevEeprom_Poke(0x0123u, 0x6Bu);
    start();
    push(TO_EE(EE_CMD_READ, 1));
    push(TO_EE(0x01u, 1));
    push(TO_EE(0x23u, 1));
    push(TO_EE(0x00u, 0));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(rxctr(), 4u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x6Bu);
}

static void imcr_not_selecting_miso_reads_zero(void)
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], 0u);
    start();
    push(TO_EE(EE_CMD_READ, 1));
    push(TO_EE(0x00u, 1));
    push(TO_EE(0x00u, 1));
    push(TO_EE(0x00u, 0));
    Vmcu_RunFor(100000u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x00u);
}

static void pcsis_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR);
    push(TO_SBC(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void mstr_zero_sends_nothing(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_PCSIS(0u));
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void mode0_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC & ~DSPI_CTAR_CPHA);
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x8050u);           /* 0x00A1 one bit late, the pull-up in front */
}

/* SBC-B: 24-bit frames with a CRC-8 (poly 0x1D, init 0xFF), sent as three 8-bit CONT frames in mode 1 */
static void sbc_crc_frame_as_three_8_bit_cont_frames(void)
{
    static Vmcu_SbcParams crcSbc;
    uint32_t frame[2][3], r[3] = { 0u, 0u, 0u }, i, k;
    crcSbc = Legacy_SbcA;
    crcSbc.crc = 1u;
    crcSbc.frameBits = 24u;
    crcSbc.crcPoly = 0x1Du;
    crcSbc.crcInit = 0xFFu;
    Vmcu_Reset();                                /* resets the DSPI registers too: set them up again */
    Legacy_Attach(&crcSbc, &Legacy_EeA);
    SpiTest_RoutePins();
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], T_MISO_SELECT);
    VMCU_WRITE32(DSPI_0->CTAR[0], (CTAR_SBC & ~(15u << DSPI_CTAR_FMSZ_SHIFT)) | (7u << DSPI_CTAR_FMSZ_SHIFT));
    start();
    frame[0][0] = SBC_REG_DEV_ID;                                           /* read DEV_ID: R/W 0, address 0 */
    frame[0][1] = 0x00u; frame[0][2] = DevSbc_Crc8(0x00u, 0x00u);
    frame[1][0] = 0x80u | SBC_REG_MODE; frame[1][1] = SBC_MODE_NORMAL;      /* write MODE = NORMAL */
    frame[1][2] = DevSbc_Crc8(0x80u | SBC_REG_MODE, SBC_MODE_NORMAL);
    for (i = 0u; i < 2u; i++) {                  /* the RX FIFO holds 4: one 24-bit frame at a time */
        for (k = 0u; k < 3u; k++) push(TO_SBC(frame[i][k]) | (k < 2u ? DSPI_PUSHR_CONT : 0u));
        Vmcu_RunFor(60000u);
        EXPECT_EQ(rxctr(), 3u);
        for (k = 0u; k < 3u; k++) r[k] = pop();
    }
    EXPECT_EQ(r[0], 0x00u);                      /* the second frame's reply, one frame late: status 0, data 0xA1 (from the DEV_ID read), CRC over both */
    EXPECT_EQ(r[1], 0xA1u);
    EXPECT_EQ(r[2], DevSbc_Crc8(0x00u, 0xA1u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_NORMAL);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void too_short_dt_makes_the_sbc_drop_frames(void)
{
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC & ~(DSPI_CTAR_S_MASK << DSPI_CTAR_DT_SHIFT));   /* 125 ns, the SBC needs 1000 */
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reset_values),
    TLIB_CASE(0, mdis_loses_frames_and_halt_keeps_them_queued),
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, module_clock_comes_from_the_variant),
    TLIB_CASE(0, baud_follows_pbr_br_and_dbr),
    TLIB_CASE(0, eoq_stops_the_queue_until_eoqf_is_cleared),
    TLIB_CASE(0, full_tx_fifo_loses_the_entry),
    TLIB_CASE(0, full_rx_fifo_sets_rfof_and_drops_the_frame),
    TLIB_CASE(0, popr_on_empty_fifo_warns),
    TLIB_CASE(0, clr_rxf_flushes_the_rx_fifo),
    TLIB_CASE(0, eeprom_read_with_cont_frames),
    TLIB_CASE(0, imcr_not_selecting_miso_reads_zero),
    TLIB_CASE(0, pcsis_zero_never_selects_the_chip),
    TLIB_CASE(0, mstr_zero_sends_nothing),
    TLIB_CASE(0, mode0_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, sbc_crc_frame_as_three_8_bit_cont_frames),
    TLIB_CASE(0, too_short_dt_makes_the_sbc_drop_frames),
};

const Tlib_Suite Suite_Dspi = { "Dspi", setup, s_cases, TLIB_COUNT(s_cases) };
