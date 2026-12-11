/* test_qspi_aurix.c - step 0: the QSPI model (QSPI0..QSPI3) with the TCAN2451 on CS0 (SPI mode 0) and an L9966 on CS1 (mode 1).
 * the fixture bench fixes fQSPI at 100 MHz. TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
#include "spi_test.h"
#include "dev_tcan2451.h"
#include "dev_l9966.h"
#include "aurix/qspi.h"
#include <stdlib.h>
#include <string.h>

#define GLOBALCON_RUN (QSPI_GLOBALCON_EN | (4u << QSPI_GLOBALCON_TQ_SHIFT))
/* SCLK = 100 MHz / (5 x 5 x 2) = 2 MHz */
#define ECON_2MHZ     ((4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT))
#define ECON_L9966    ECON_2MHZ                       /* mode 1 (CPOL 0, CPHA 1): CPH = 0 latches on the trailing edge */
#define ECON_TCAN     (ECON_2MHZ | QSPI_ECON_CPH)     /* mode 0 */
/* TCAN2451: 16 bits, MSB first, lead and trail 2 units = 500 ns, idle 5 units = 1250 ns */
#define BACON_TCAN    ((15u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (1u << QSPI_BACON_LEAD_SHIFT) | \
                       (1u << QSPI_BACON_TRAIL_SHIFT) | (4u << QSPI_BACON_IDLE_SHIFT) | (0u << QSPI_BACON_CS_SHIFT))
/* L9966: 8-bit frames (a short window, for the baud test) and 32-bit frames, lead, trail and idle 1 unit = 250 ns */
#define BACON_L9966_8  ((7u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | (1u << QSPI_BACON_CS_SHIFT))
#define BACON_L9966_32 ((31u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (1u << QSPI_BACON_CS_SHIFT))
#define TCAN_FRAME_NS (500u + 16u * 500u + 500u)

/* TCAN2451 frames (8.3.9): ADDRESS[6:0] R/W, data; the reply is INT_GLOBAL, then the data. PWRON is set at power-up: INT_GLOBAL = 20h. */
#define RD(a)    ((uint32_t)(a) << 9)
#define WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))
#define PWRON    0x2000u

static Vmcu_QspiRegs *s_q;   /* the module under test: QSPI0, the fixture bench's, unless a case moves the bench */

/* the fixture bench has no chip on the wire: the TCAN2451 (watchdog jumper on, the lab default) goes on line 0 and the first L9966
 * (CTRL_CFG low: address 10b) on line 1, after every Vmcu_Reset. The L9966 stays in reset until l9966_normal(). */
static void attach_chips(void)
{
    SpiWire_Attach(0u, DevTcan_Init(1));
    SpiWire_Attach(1u, DevL9966_Init(0u, 0));
}

/* RST released and the blanking time PB (160 us) passed: the L9966 answers */
static void l9966_normal(void)
{
    DevL9966_SetRst(0u, 1);
    Vmcu_RunFor(200000u);
}

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(s_q->ECON[0], ECON_TCAN);
    VMCU_WRITE32(s_q->ECON[1], ECON_L9966);
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

static void setup(void)
{
    s_q = QSPI0;
    SpiTest_Fresh();
    attach_chips();
    setup_registers();
}

static void start(void) { VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN); }
static uint32_t status(void) { return VMCU_READ32(s_q->STATUS); }
static uint32_t rxlevel(void) { return (status() >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t txlevel(void) { return (status() >> QSPI_STATUS_TXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t pop(void) { return VMCU_READ32(s_q->RXEXIT); }
static void tcan(uint32_t w)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_TCAN);
    VMCU_WRITE32(s_q->DATAENTRY, w);
}
static void tcan_byte(uint32_t b, int last)   /* one 8-bit piece of a TCAN2451 window; LAST ends it */
{
    VMCU_WRITE32(s_q->BACONENTRY, (BACON_TCAN & ~(QSPI_BACON_DL_MASK << QSPI_BACON_DL_SHIFT) & ~QSPI_BACON_LAST) |
                                      (7u << QSPI_BACON_DL_SHIFT) | (last ? QSPI_BACON_LAST : 0u));
    VMCU_WRITE32(s_q->DATAENTRY, b);
}
static void l9966_byte(uint32_t b, int last)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_L9966_8 | (last ? QSPI_BACON_LAST : 0u));
    VMCU_WRITE32(s_q->DATAENTRY, b);
}

static void reset_values(void)
{
    SpiTest_Fresh();
    attach_chips();
    EXPECT_EQ(VMCU_READ32(s_q->GLOBALCON), 0u);
    EXPECT_EQ(status(), 0u);
    EXPECT_EQ(VMCU_READ32(s_q->SSOC), 0u);
}

static void disabled_unit_keeps_frames_queued(void)
{
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(rxlevel(), 0u);
}

static void tcan_reply_through_the_fifos(void)
{
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    tcan(RD(TCAN_REG_DEVICE_ID + 1u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    EXPECT_TRUE(status() & QSPI_STATUS_RXF);
    EXPECT_TRUE(status() & QSPI_STATUS_TXF);
    EXPECT_EQ(pop(), PWRON | 0x43u);             /* INT_GLOBAL, then DEVICE_ID[0] = 'C' (9.1.1) */
    EXPECT_EQ(pop(), PWRON | 0x32u);             /* DEVICE_ID[1] = '2' */
    EXPECT_EQ(rxlevel(), 0u);
}

static void frame_lasts_lead_bits_and_trail(void)
{
    start();
    tcan(0u);
    Vmcu_RunFor(TCAN_FRAME_NS - 100u);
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
    attach_chips();
    setup_registers();
    start();
    tcan(0u);
    Vmcu_RunFor(TCAN_FRAME_NS / 2u - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void baud_follows_tq_q_and_abc(void)
{
    /* A + B + C + 1 = 1 + 2 + 1 + 1 = 5: SCLK = 100 MHz / (5 x 5 x 5) = 800 kHz, 8 bits = 10 us, + 250 + 250.
     * The frame goes to the L9966 on line 1 (a window of 8 bits is no L9966 frame: the chip ignores it). */
    VMCU_WRITE32(s_q->ECON[1], (4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) |
                                 (2u << QSPI_ECON_B_SHIFT) | (1u << QSPI_ECON_C_SHIFT));
    start();
    l9966_byte(0u, 1);
    Vmcu_RunFor(10400u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void full_tx_fifo_sets_the_overflow_flag(void)
{
    uint8_t i;
    for (i = 0u; i < 5u; i++) tcan(0u);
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
    for (i = 0u; i < 4u; i++) tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(100000u);
    tcan(RD(TCAN_REG_DEVICE_ID + 1u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 4u);
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXOVF);
    EXPECT_EQ(pop(), PWRON | 0x43u);             /* the oldest reply is still there; the fifth was lost */
}

static void rxexit_on_empty_fifo_warns(void)
{
    (void)pop();
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXUDF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void last_ends_the_transfer_and_sets_pt1f(void)
{
    /* SPI_CONFIG.BYTE_CNT = 1 (two-byte mode) makes one TCAN2451 window 24 bits: three 8-bit frames, CS low in between */
    start();
    tcan(WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    Vmcu_RunFor(30000u);
    (void)pop();
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_PT1F);   /* this frame ended its transfer too */
    tcan_byte(TCAN_REG_DEVICE_ID << 1, 0);       /* the command byte: read, address 00h */
    tcan_byte(0x00u, 0);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(status() & QSPI_STATUS_PT1F, 0u);
    EXPECT_TRUE(SpiWire_Selected(0u));             /* no LAST yet: CS stays low */
    EXPECT_EQ(pop(), PWRON >> 8);                  /* INT_GLOBAL */
    EXPECT_EQ(pop(), 0x43u);                       /* DEVICE_ID[0] */
    tcan_byte(0x00u, 1);
    Vmcu_RunFor(100000u);
    EXPECT_TRUE(status() & QSPI_STATUS_PT1F);
    EXPECT_TRUE(!SpiWire_Selected(0u));
    EXPECT_EQ(pop(), 0x32u);                       /* DEVICE_ID[1] (address + 1) */
}

static void pisel_not_selecting_miso_reads_zero(void)
{
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT + 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(pop(), 0x0000u);                   /* the TCAN2451 answered 0x2043; MRIS picks another input */
}

static void oen_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(1u));
    start();
    tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame did run: only its CS never reached the chip */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
}

static void active_high_cs_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u) | QSPI_SSOC_AOL(0u));
    start();
    tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame did run: only its CS never reached the chip */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
}

static void slave_mode_sends_nothing(void)
{
    VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN | (1u << QSPI_GLOBALCON_MS_SHIFT));
    tcan(0u);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void cph_cleared_against_the_tcan_shifts_the_reply(void)
{
    /* the TCAN2451 is mode 0 (CPOL 0, CPHA 0): ECON.CPH = 1. With CPH = 0 the master is in mode 1: the classic CPH/CPHA mix-up */
    VMCU_WRITE32(s_q->ECON[0], ECON_TCAN & ~QSPI_ECON_CPH);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID + 1u));
    Vmcu_RunFor(30000u);
    /* the master presents each bit one edge late, so the chip samples its command byte 02h as 01h: it answers address 00h
     * ('C', 43h) instead of address 01h ('2', 32h) */
    EXPECT_EQ(pop(), PWRON | 0x43u);
}

static void too_short_idle_makes_the_tcan_drop_frames(void)
{
    /* delay unit = (TQ + 1)(Q + 1) = 4 clocks = 40 ns with TQ = 0, Q = 3: an idle of one unit is below the TCAN2451's 50 ns
     * (tnCSD, 6.9); SCLK = 100 MHz / (4 x 7) = 3.6 MHz, lead and trail 4 units = 160 ns */
    VMCU_WRITE32(s_q->GLOBALCON, QSPI_GLOBALCON_EN);
    VMCU_WRITE32(s_q->ECON[0], (3u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) | (2u << QSPI_ECON_B_SHIFT) |
                                 (3u << QSPI_ECON_C_SHIFT) | QSPI_ECON_CPH);
    VMCU_WRITE32(s_q->BACONENTRY, (BACON_TCAN & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_IDLE_SHIFT) &
                                   ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_LEAD_SHIFT) & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_TRAIL_SHIFT)) |
                                  (3u << QSPI_BACON_LEAD_SHIFT) | (3u << QSPI_BACON_TRAIL_SHIFT));
    VMCU_WRITE32(s_q->DATAENTRY, RD(TCAN_REG_DEVICE_ID));
    VMCU_WRITE32(s_q->BACONENTRY, (BACON_TCAN & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_IDLE_SHIFT) &
                                   ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_LEAD_SHIFT) & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_TRAIL_SHIFT)) |
                                  (3u << QSPI_BACON_LEAD_SHIFT) | (3u << QSPI_BACON_TRAIL_SHIFT));
    VMCU_WRITE32(s_q->DATAENTRY, WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);          /* the second frame came 40 ns after the first: dropped */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

/* L9966 frame parity (13.4): the instruction word carries PAR_MOSI_INSTR in bit 0, the data word PAR_MOSI_DATA in bit 15; both odd */
static int odd_parity(uint16_t w)
{
    unsigned n = 0u;
    for (; w; w >>= 1) n += w & 1u;
    return (int)(n & 1u);
}
static uint16_t instr_word(uint16_t ins) { return odd_parity(ins) ? ins : (uint16_t)(ins | 1u); }
static uint16_t data_word(uint16_t v) { v &= 0x7FFFu; return odd_parity(v) ? v : (uint16_t)(v | 0x8000u); }

static void l9966_32_bit_frame_in_mode_1(void)
{
    /* the L9966 (CPOL 0, CPHA 1, 13.3): a 32-bit window reads DEV_ID. The answer (Table 38) starts with two bits the pulled-up MISO
     * shows while the chip is silent, then 10101b, TRANS_F, the address echo and the data (5Ah, with its parity bit) */
    l9966_normal();
    start();
    VMCU_WRITE32(s_q->BACONENTRY, BACON_L9966_32);
    VMCU_WRITE32(s_q->DATAENTRY, ((uint32_t)instr_word(L9966_INSTR(0u, 0u, 1u, L9966_REG_DEV_ID)) << 16) | data_word(0u));
    Vmcu_RunFor(60000u);
    EXPECT_EQ(rxlevel(), 1u);
    EXPECT_EQ(pop(), 0xC0000000u | 0x2A000000u | ((uint32_t)L9966_REG_DEV_ID << 16) | data_word(0x5Au));
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

/* the fixture bench moved to QSPI2: same pins and ALTs, the module's registers drive the wire */
static void bench_on(uint8_t module)
{
    static Vmcu_SpiBench moved;
    moved = SpiTest_Bench;
    moved.mcu.module = module;
    Vmcu_SetSpiBench(&moved);
    Vmcu_Reset();
    attach_chips();
    s_q = QSPI(module);
    setup_registers();
}

static void write_to_an_unconnected_module_warns_once(void)
{
    VMCU_WRITE32(QSPI2->GLOBALCON, GLOBALCON_RUN);
    VMCU_WRITE32(QSPI2->SSOC, QSPI_SSOC_OEN(0u));
    VMCU_WRITE32(QSPI2->BACONENTRY, BACON_TCAN);
    VMCU_WRITE32(QSPI2->DATAENTRY, WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI2 has nothing connected on this board") != NULL);
    EXPECT_EQ(VMCU_READ32(QSPI2->STATUS), 0u);              /* no FIFO, no frame */
    EXPECT_EQ(VMCU_READ32(QSPI2->GLOBALCON), GLOBALCON_RUN);  /* the register keeps what was written */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
}

static void a_bench_on_qspi2_runs_frames_on_qspi2(void)
{
    bench_on(2u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    tcan(RD(TCAN_REG_DEVICE_ID + 1u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    (void)pop();
    EXPECT_EQ(pop(), PWRON | 0x32u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN);           /* QSPI0 is now the unconnected one */
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI0 has nothing connected on this board") != NULL);
}

static void qspi2_sclk_off_its_alt_clocks_nothing(void)
{
    bench_on(2u);
    SpiTest_PinInput(T_SCLK);
    start();
    tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame ran: no clock reached the chip */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
}

static void qspi2_pisel_not_selecting_miso_reads_zero(void)
{
    bench_on(2u);
    VMCU_WRITE32(QSPI2->PISEL, T_MISO_SELECT + 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(pop(), 0x0000u);                   /* the TCAN2451 answered 0x2043; MRIS picks another input */
}

/* a chip on wire line 12: BACON.CS = 12 is a line of its own (16 lines), and the frame uses ECON[12 & 7] = ECON[4] */
static struct { uint32_t rx, rxBits, selects; } s_probe12;
static void probe12_select(void *ctx, int selected, uint32_t flags) { (void)ctx; (void)flags; if (selected) s_probe12.selects++; }
static void probe12_rx(void *ctx, int bit) { (void)ctx; s_probe12.rx = (s_probe12.rx << 1) | (uint32_t)bit; s_probe12.rxBits++; }
static int  probe12_tx(void *ctx) { (void)ctx; return -1; }
static SpiWire_Slave s_slave12 = { "probe12", 0u, 0u, 10000000u, 50u, 50u, 100u, probe12_select, probe12_rx, probe12_tx, NULL, NULL, NULL };

static void bacon_cs_12_reaches_wire_line_12_with_econ_4(void)
{
    static Vmcu_SpiBench wide;
    wide = SpiTest_Bench;
    wide.mcu.cs[12] = T_CS12;
    wide.mcu.csAlt[12] = T_ALT1;
    Vmcu_SetSpiBench(&wide);
    Vmcu_Reset();
    attach_chips();
    s_q = QSPI0;
    setup_registers();
    SpiTest_PinFunction(T_CS12, T_ALT1);
    memset(&s_probe12, 0, sizeof s_probe12);
    SpiWire_Attach(12u, &s_slave12);
    VMCU_WRITE32(s_q->ECON[0], ECON_L9966);
    VMCU_WRITE32(s_q->ECON[4], ECON_TCAN);                       /* mode 0 */
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(12u));
    start();
    VMCU_WRITE32(s_q->BACONENTRY, (7u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (12u << QSPI_BACON_CS_SHIFT));
    VMCU_WRITE32(s_q->DATAENTRY, 0xB4u);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_probe12.selects, 1u);
    EXPECT_EQ(s_probe12.rxBits, 8u);
    EXPECT_EQ(s_probe12.rx, 0xB4u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

/* ---- the snapshot's view: the wire measurement follows the registers, and the decoder follows regs.h ---- */
static void measured_frame_follows_econ_and_bacon(void)
{
    Vmcu_SpiFrameInfo i;
    uint32_t bacon;
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(100000u);
    VMCU_WRITE32(s_q->BACONENTRY, BACON_TCAN & ~(uint32_t)QSPI_BACON_MSB);   /* LSB first */
    VMCU_WRITE32(s_q->DATAENTRY, RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(Vmcu_SpiLastFrame(0u, &i), 1);
    EXPECT_EQ(i.cpha, 0u);                  /* ECON0.CPH = 1: latch on the leading edge = SPI CPHA 0 */
    EXPECT_EQ(i.cpol, 0u);
    EXPECT_EQ(i.lsbFirst, 1u);              /* BACON.MSB = 0 */
    EXPECT_EQ(i.sclkHz, 2000000u);
    EXPECT_EQ(i.bits, 16u);
    EXPECT_EQ(i.leadNs, 500u);              /* LEAD = 1: (1 + 1) units of 250 ns */
    EXPECT_EQ(i.trailNs, 500u);
    EXPECT_EQ(i.idleValid, 1u);
    EXPECT_TRUE(i.idleNs >= 1250u);         /* BACON.IDLE = 4: 5 units */
    EXPECT_EQ(Vmcu_SpiLastFrame(1u, &i), 0);
    l9966_byte(0x12u, 1);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(Vmcu_SpiLastFrame(1u, &i), 1);
    EXPECT_EQ(i.cpha, 1u);                  /* ECON1.CPH = 0: latch on the trailing edge = CPHA 1 */
    EXPECT_EQ(i.lsbFirst, 0u);
    EXPECT_EQ(Qspi_LastBacon(1u, &bacon), 1);
    EXPECT_EQ(bacon, BACON_L9966_8 | QSPI_BACON_LAST);
    EXPECT_EQ(Qspi_LastBacon(2u, &bacon), 0);
}

/* the value of a field in the decoder's JSON, -1 if absent */
static long field_of(const char *reg, uint32_t value, const char *name)
{
    char buf[512], key[32];
    const char *p;
    EXPECT_EQ(Qspi_DecodeJson(reg, value, buf, sizeof buf), 1);
    sprintf(key, "\"%s\":", name);
    p = strstr(buf, key);
    return p != NULL ? atol(p + strlen(key)) : -1;
}

#define FIELD(reg, name, shift, mask) \
    do { EXPECT_EQ(field_of(reg, (uint32_t)(mask) << (shift), name), (long)(mask)); \
         EXPECT_EQ(field_of(reg, (uint32_t)(mask) << (shift), name) + field_of(reg, 0u, name), (long)(mask)); } while (0)

static void decoder_fields_sit_where_regs_h_puts_them(void)
{
    FIELD("GLOBALCON", "TQ", QSPI_GLOBALCON_TQ_SHIFT, QSPI_GLOBALCON_TQ_MASK);
    FIELD("GLOBALCON", "EN", 24, 1);
    EXPECT_EQ(field_of("GLOBALCON", QSPI_GLOBALCON_EN, "EN"), 1);
    FIELD("GLOBALCON", "MS", QSPI_GLOBALCON_MS_SHIFT, QSPI_GLOBALCON_MS_MASK);
    FIELD("ECON", "Q", QSPI_ECON_Q_SHIFT, QSPI_ECON_Q_MASK);
    FIELD("ECON", "A", QSPI_ECON_A_SHIFT, QSPI_ECON_ABC_MASK);
    FIELD("ECON", "B", QSPI_ECON_B_SHIFT, QSPI_ECON_ABC_MASK);
    FIELD("ECON", "C", QSPI_ECON_C_SHIFT, QSPI_ECON_ABC_MASK);
    EXPECT_EQ(field_of("ECON", QSPI_ECON_CPH, "CPH"), 1);
    EXPECT_EQ(field_of("ECON", QSPI_ECON_CPOL, "CPOL"), 1);
    EXPECT_EQ(field_of("ECON", QSPI_ECON_CPH | QSPI_ECON_CPOL, "BE"), 0);
    EXPECT_EQ(field_of("ECON", 3u << QSPI_ECON_BE_SHIFT, "BE"), 3);
    EXPECT_EQ(field_of("SSOC", QSPI_SSOC_AOL(3u), "AOL"), 8);
    EXPECT_EQ(field_of("SSOC", QSPI_SSOC_OEN(3u), "OEN"), 8);
    EXPECT_EQ(field_of("SSOC", QSPI_SSOC_OEN(3u), "AOL"), 0);
    FIELD("PISEL", "MRIS", 0, QSPI_PISEL_MRIS_MASK);
    EXPECT_EQ(field_of("BACONENTRY", QSPI_BACON_LAST, "LAST"), 1);
    FIELD("BACONENTRY", "IDLE", QSPI_BACON_IDLE_SHIFT, QSPI_BACON_DELAY_MASK);
    FIELD("BACONENTRY", "LEAD", QSPI_BACON_LEAD_SHIFT, QSPI_BACON_DELAY_MASK);
    FIELD("BACONENTRY", "TRAIL", QSPI_BACON_TRAIL_SHIFT, QSPI_BACON_DELAY_MASK);
    EXPECT_EQ(field_of("BACONENTRY", QSPI_BACON_MSB, "MSB"), 1);
    EXPECT_EQ(field_of("BACONENTRY", QSPI_BACON_BYTE, "BYTE"), 1);
    FIELD("BACONENTRY", "DL", QSPI_BACON_DL_SHIFT, QSPI_BACON_DL_MASK);
    FIELD("BACONENTRY", "CS", QSPI_BACON_CS_SHIFT, QSPI_BACON_CS_MASK);
    FIELD("STATUS", "RXFIFOLEVEL", QSPI_STATUS_RXFIFOLEVEL_SHIFT, QSPI_STATUS_LEVEL_MASK);
    FIELD("STATUS", "TXFIFOLEVEL", QSPI_STATUS_TXFIFOLEVEL_SHIFT, QSPI_STATUS_LEVEL_MASK);
    FIELD("STATUS", "ERRORFLAGS", 0, QSPI_STATUS_ERRORFLAGS);
    EXPECT_EQ(field_of("STATUS", QSPI_STATUS_TXF, "TXF"), 1);
    EXPECT_EQ(field_of("STATUS", QSPI_STATUS_RXF, "RXF"), 1);
    EXPECT_EQ(field_of("STATUS", QSPI_STATUS_PT1F, "PT1F"), 1);
}

/* ---- M3a: the four service requests (SRC_QSPInTX, RX, PT, ERR) ---- */
#define N_SRC(mod, kind)  (SRC->QSPISR[(mod)][(kind)])
#define EN_ALL (QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN | QSPI_GLOBALCON1_PT1EN | QSPI_GLOBALCON1_ERREN)

static int s_n[4];                 /* ISR runs per kind */
static int s_seq[16], s_seqN;      /* the kinds in the order the ISRs ran */
static void irq_note(int kind) { s_n[kind]++; if (s_seqN < 16) s_seq[s_seqN++] = kind; }
static void isr_tx(void)  { irq_note(QSPI_SR_TX); }
static void isr_rx(void)  { irq_note(QSPI_SR_RX); }
static void isr_pt(void)  { irq_note(QSPI_SR_PT); }
static void isr_err(void) { irq_note(QSPI_SR_ERR); }

/* the module's four nodes enabled for CPU0 with the given SRPN each, ISRs installed, GLOBALCON1 = en */
static void watch_module(unsigned mod, uint32_t en, uint32_t pTx, uint32_t pRx, uint32_t pPt, uint32_t pErr)
{
    static void (*const isrs[4])(void) = { isr_tx, isr_rx, isr_pt, isr_err };
    const uint32_t prio[4] = { pTx, pRx, pPt, pErr };
    unsigned k;
    memset(s_n, 0, sizeof s_n);
    s_seqN = 0;
    for (k = 0u; k < 4u; k++) {
        Irq_Install((Irq_SourceType)(IRQ_QSPI0_TX + 4u * mod + k), isrs[k]);
        VMCU_WRITE32(N_SRC(mod, k), SRC_SRE | prio[k]);
    }
    VMCU_WRITE32(QSPI(mod)->GLOBALCON1, en);
}

static void globalcon1_resets_to_0_and_keeps_its_bits(void)
{
    EXPECT_EQ(VMCU_READ32(s_q->GLOBALCON1), 0u);
    VMCU_WRITE32(s_q->GLOBALCON1, EN_ALL);
    EXPECT_EQ(VMCU_READ32(s_q->GLOBALCON1), EN_ALL);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void rx_request_when_a_reply_enters_the_fifo(void)
{
    watch_module(0u, QSPI_GLOBALCON1_RXEN, 1u, 1u, 1u, 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_n[QSPI_SR_RX], 1);
    EXPECT_EQ(s_n[QSPI_SR_TX] + s_n[QSPI_SR_PT] + s_n[QSPI_SR_ERR], 0);
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_n[QSPI_SR_RX], 2);               /* one request per frame */
}

static void pt_request_when_a_last_frame_ends(void)
{
    watch_module(0u, QSPI_GLOBALCON1_PT1EN, 1u, 1u, 1u, 1u);
    start();
    tcan_byte(TCAN_REG_DEVICE_ID << 1, 0);       /* not LAST: no request */
    tcan_byte(0x00u, 0);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(s_n[QSPI_SR_PT], 0);
    tcan_byte(0x00u, 1);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(s_n[QSPI_SR_PT], 1);
    EXPECT_EQ(s_n[QSPI_SR_TX] + s_n[QSPI_SR_RX] + s_n[QSPI_SR_ERR], 0);
}

static void tx_request_when_the_tx_fifo_has_run_empty(void)
{
    watch_module(0u, QSPI_GLOBALCON1_TXEN, 1u, 1u, 1u, 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    tcan(RD(TCAN_REG_DEVICE_ID + 1u));
    Vmcu_RunFor(TCAN_FRAME_NS + 1000u);          /* the first frame is done, the second is on the wire */
    EXPECT_EQ(s_n[QSPI_SR_TX], 0);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_n[QSPI_SR_TX], 1);               /* once: after the second frame, nothing left */
    EXPECT_EQ(s_n[QSPI_SR_RX] + s_n[QSPI_SR_PT] + s_n[QSPI_SR_ERR], 0);
}

static void err_request_when_an_errorflags_bit_becomes_set(void)
{
    uint8_t i;
    watch_module(0u, QSPI_GLOBALCON1_ERREN, 1u, 1u, 1u, 1u);
    for (i = 0u; i < 5u; i++) tcan(0u);          /* the fifth overflows the TX FIFO */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_n[QSPI_SR_ERR], 1);
    tcan(0u);                                    /* the flag is still set: it does not become set again */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_n[QSPI_SR_ERR], 1);
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_ERR_TXOVF);
    tcan(0u);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_n[QSPI_SR_ERR], 2);
    (void)pop();                                 /* RX FIFO empty: RXUDF */
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_n[QSPI_SR_ERR], 3);
}

static void rx_overflow_raises_err_not_rx(void)
{
    uint8_t i;
    start();
    for (i = 0u; i < 4u; i++) tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(100000u);
    watch_module(0u, QSPI_GLOBALCON1_ERREN | QSPI_GLOBALCON1_RXEN, 1u, 1u, 1u, 1u);
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_n[QSPI_SR_ERR], 1);
    EXPECT_EQ(s_n[QSPI_SR_RX], 0);               /* the reply was lost: nothing entered the FIFO */
}

static void a_request_needs_its_own_enable(void)
{
    uint8_t i;
    unsigned k;
    watch_module(0u, 0u, 1u, 1u, 1u, 1u);        /* all four nodes ready, no GLOBALCON1 enable */
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    for (i = 0u; i < 5u; i++) tcan(0u);          /* a TX overflow too */
    (void)pop();                                 /* and a read of the empty RX FIFO */
    Vmcu_RunFor(100000u);
    for (k = 0u; k < 4u; k++) {
        EXPECT_EQ(s_n[k], 0);
        EXPECT_EQ(N_SRC(0u, k) & SRC_SRR, 0u);   /* never even raised */
    }
}

static void one_frame_with_all_enables_raises_tx_rx_and_pt(void)
{
    watch_module(0u, EN_ALL, 1u, 1u, 1u, 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_seqN, 3);                        /* equal SRPN: source order TX, RX, PT */
    EXPECT_EQ(s_seq[0], QSPI_SR_TX);
    EXPECT_EQ(s_seq[1], QSPI_SR_RX);
    EXPECT_EQ(s_seq[2], QSPI_SR_PT);
}

static void qspi_requests_run_by_srpn_not_by_kind(void)
{
    watch_module(0u, EN_ALL, 3u, 9u, 20u, 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_seqN, 3);
    EXPECT_EQ(s_seq[0], QSPI_SR_PT);
    EXPECT_EQ(s_seq[1], QSPI_SR_RX);
    EXPECT_EQ(s_seq[2], QSPI_SR_TX);
}

static void a_request_without_sre_sets_srr_and_never_runs(void)
{
    watch_module(0u, QSPI_GLOBALCON1_RXEN, 1u, 5u, 1u, 1u);
    VMCU_WRITE32(N_SRC(0u, QSPI_SR_RX), 5u);     /* SRE off */
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_n[QSPI_SR_RX], 0);
    EXPECT_EQ(N_SRC(0u, QSPI_SR_RX) & SRC_SRR, SRC_SRR);
    VMCU_WRITE32(N_SRC(0u, QSPI_SR_RX), SRC_CLRR | 5u);
    EXPECT_EQ(N_SRC(0u, QSPI_SR_RX) & SRC_SRR, 0u);
}

static void tos_not_zero_on_a_qspi_node_goes_nowhere(void)
{
    watch_module(0u, QSPI_GLOBALCON1_RXEN, 1u, 5u, 1u, 1u);
    VMCU_WRITE32(N_SRC(0u, QSPI_SR_RX), SRC_SRE | (1u << SRC_TOS_SHIFT) | 5u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(60000u);
    EXPECT_EQ(s_n[QSPI_SR_RX], 0);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);             /* one warning for the source */
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "TOS selects no CPU0") != NULL);
}

static void the_requests_follow_the_bench_module(void)
{
    bench_on(2u);
    watch_module(0u, EN_ALL, 1u, 1u, 1u, 1u);    /* QSPI0 is not on the wire: its enables do nothing */
    watch_module(2u, EN_ALL, 1u, 1u, 1u, 1u);
    start();
    tcan(RD(TCAN_REG_DEVICE_ID));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(s_seqN, 3);
    EXPECT_EQ(N_SRC(0u, QSPI_SR_RX) & SRC_SRR, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reset_values),
    TLIB_CASE(0, measured_frame_follows_econ_and_bacon),
    TLIB_CASE(0, decoder_fields_sit_where_regs_h_puts_them),
    TLIB_CASE(0, disabled_unit_keeps_frames_queued),
    TLIB_CASE(0, tcan_reply_through_the_fifos),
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
    TLIB_CASE(0, cph_cleared_against_the_tcan_shifts_the_reply),
    TLIB_CASE(0, too_short_idle_makes_the_tcan_drop_frames),
    TLIB_CASE(0, l9966_32_bit_frame_in_mode_1),
    TLIB_CASE(0, write_to_an_unconnected_module_warns_once),
    TLIB_CASE(0, a_bench_on_qspi2_runs_frames_on_qspi2),
    TLIB_CASE(0, qspi2_sclk_off_its_alt_clocks_nothing),
    TLIB_CASE(0, qspi2_pisel_not_selecting_miso_reads_zero),
    TLIB_CASE(0, bacon_cs_12_reaches_wire_line_12_with_econ_4),
    TLIB_CASE(0, globalcon1_resets_to_0_and_keeps_its_bits),
    TLIB_CASE(0, rx_request_when_a_reply_enters_the_fifo),
    TLIB_CASE(0, pt_request_when_a_last_frame_ends),
    TLIB_CASE(0, tx_request_when_the_tx_fifo_has_run_empty),
    TLIB_CASE(0, err_request_when_an_errorflags_bit_becomes_set),
    TLIB_CASE(0, rx_overflow_raises_err_not_rx),
    TLIB_CASE(0, a_request_needs_its_own_enable),
    TLIB_CASE(0, one_frame_with_all_enables_raises_tx_rx_and_pt),
    TLIB_CASE(0, qspi_requests_run_by_srpn_not_by_kind),
    TLIB_CASE(0, a_request_without_sre_sets_srr_and_never_runs),
    TLIB_CASE(0, tos_not_zero_on_a_qspi_node_goes_nowhere),
    TLIB_CASE(0, the_requests_follow_the_bench_module),
};

const Tlib_Suite Suite_Qspi = { "Qspi", setup, s_cases, TLIB_COUNT(s_cases) };
