/* test_spiwire.c - step 0: the SPI wire (no SPI unit, no MCAL code: frames go straight to the wire) */
#include "spi_test.h"
#include <stdlib.h>
#include <string.h>

/* a probe chip on CS0: records what it samples, drives a fixed byte */
static struct {
    uint32_t rx, rxBits, selects, deselects, flags;
    uint8_t  txByte;
    uint32_t txBits;
} s_probe;

static void probe_select(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) { s_probe.selects++; s_probe.flags |= flags; s_probe.txBits = 0u; }
    else s_probe.deselects++;
}
static void probe_rx(void *ctx, int bit) { (void)ctx; s_probe.rx = (s_probe.rx << 1) | (uint32_t)bit; s_probe.rxBits++; }
static int probe_tx(void *ctx)
{
    uint32_t n = s_probe.txBits++;
    (void)ctx;
    return n < 8u ? (s_probe.txByte >> (7u - n)) & 1u : 0;
}

static SpiWire_Slave s_probeSlave = {
    "probe", 0u, 0u, 10000000u, 50u, 50u, 100u, probe_select, probe_rx, probe_tx, NULL, NULL, NULL
};

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    memset(&s_probe, 0, sizeof s_probe);
    s_probe.txByte = 0x2Du;
    s_probeSlave.cpol = 0u;
    s_probeSlave.cpha = 0u;
    SpiWire_Attach(0u, &s_probeSlave);
}

/* an 8-bit frame on CS0 at 1 MHz, mode 0, starting now */
static SpiWire_Frame frame(uint32_t mosi)
{
    SpiWire_Frame f;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.bits = 8u;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 100u;
    f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    f.mosi = mosi;
    return f;
}

static uint32_t run(SpiWire_Frame *f)
{
    uint32_t w;
    Vmcu_RunFor(SpiWire_Duration(f));
    w = SpiWire_Transfer(f);
    Vmcu_RunFor(1000u);
    return w;
}

static void matching_modes_carry_both_directions(void)
{
    uint8_t m;
    for (m = 0u; m < 4u; m++) {
        SpiWire_Frame f = frame(0xB4u);
        f.cpol = m >> 1;
        f.cpha = m & 1u;
        s_probeSlave.cpol = f.cpol;
        s_probeSlave.cpha = f.cpha;
        s_probe.rx = s_probe.rxBits = 0u;
        EXPECT_EQ(run(&f), 0x2Du);
        EXPECT_EQ(s_probe.rx, 0xB4u);
        EXPECT_EQ(s_probe.rxBits, 8u);
    }
    EXPECT_EQ(s_probe.selects, 4u);
    EXPECT_EQ(s_probe.deselects, 4u);
}

/* all 16 master/chip mode pairs: MOSI 0xB4, the chip drives 0x2D, undriven MISO reads the pull-up (1).
 * Cell = what the master read / what the chip received. */
static void all_sixteen_mode_pairs(void)
{
    static const uint8_t master[4][4] = { { 0x2Du, 0x96u, 0x2Du, 0x96u }, { 0x2Du, 0x2Du, 0x5Au, 0x96u },
                                          { 0x2Du, 0x96u, 0x2Du, 0x96u }, { 0x5Au, 0x96u, 0x2Du, 0x2Du } };
    static const uint8_t chip[4][4] = { { 0xB4u, 0xB4u, 0xB4u, 0xB4u }, { 0x5Au, 0xB4u, 0xB4u, 0x5Au },
                                        { 0xB4u, 0xB4u, 0xB4u, 0xB4u }, { 0xB4u, 0x5Au, 0x5Au, 0xB4u } };
    uint8_t m, c;
    for (m = 0u; m < 4u; m++) {
        for (c = 0u; c < 4u; c++) {
            SpiWire_Frame f = frame(0xB4u);
            uint32_t got;
            f.cpol = m >> 1;
            f.cpha = m & 1u;
            s_probeSlave.cpol = c >> 1;
            s_probeSlave.cpha = c & 1u;
            s_probe.rx = s_probe.rxBits = 0u;
            got = run(&f);
            if (got != master[m][c] || (s_probe.rx & 0xFFu) != chip[m][c])
                Tlib_Fail(__FILE__, __LINE__, "master mode %u, chip mode %u: master read 0x%02X (expected 0x%02X), chip received 0x%02X (expected 0x%02X)",
                          (unsigned)m, (unsigned)c, (unsigned)got, (unsigned)master[m][c], (unsigned)s_probe.rx, (unsigned)chip[m][c]);
        }
    }
}

static void master_mode0_chip_mode1_shifts_the_read(void)
{
    SpiWire_Frame f = frame(0xB4u);
    s_probeSlave.cpha = 1u;   /* the chip shifts on rising edges, after the master sampled them */
    EXPECT_EQ(run(&f), 0x80u | (0x2Du >> 1));   /* first bit: nobody drives, the pull-up reads 1 */
    EXPECT_EQ(s_probe.rx, 0xB4u);               /* MOSI still arrives: the chip samples on falling edges */
}

static void master_mode1_chip_mode0_shifts_the_write(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.cpha = 1u;              /* the master puts bit 0 out only on the first edge, after the chip sampled */
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_probe.rx, 0xB4u >> 1);
}

static void lsb_first_master_reverses_the_byte(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.lsbFirst = 1u;
    EXPECT_EQ(run(&f), 0xB4u);                  /* 0x2D bit-reversed, as the master assembles it */
    EXPECT_EQ(s_probe.rx, 0x2Du);               /* 0xB4 bit-reversed */
}

static void cs_pin_not_in_function_selects_nothing(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinInput(T_CS0);   /* no pull, no driver: a 1 MHz frame sees whatever the pad floats to... */
    SpiTest_PinGpioOut(T_CS0, 1);   /* ...so hold it high as a GPIO */
    EXPECT_EQ(run(&f), 0xFFu);                  /* MISO undriven: the board pull-up */
    EXPECT_EQ(s_probe.selects, 0u);
    EXPECT_EQ(s_probe.rxBits, 0u);
}

static void cs_held_low_by_gpio_selects_the_chip(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinGpioOut(T_CS0, 0);
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_probe.rx, 0xB4u);
    EXPECT_EQ(s_probe.deselects, 0u);           /* the window stays open: CS never rises */
}

static void sclk_not_in_function_clocks_nothing(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinInput(T_SCLK);
    EXPECT_EQ(run(&f), 0u);
    EXPECT_EQ(s_probe.selects, 1u);
    EXPECT_EQ(s_probe.rxBits, 0u);
}

static void miso_not_routed_reads_zero(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.misoRouted = 0u;
    EXPECT_EQ(run(&f), 0u);
    EXPECT_EQ(s_probe.rx, 0xB4u);
}

static void cs_idle_level_low_never_selects_the_chip(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.csIdleHigh = 0u;        /* the line idles low */
    EXPECT_EQ(run(&f), 0xFFu);   /* the unit drives the line HIGH during the frame: nobody answers */
    EXPECT_EQ(s_probe.selects, 0u);
}

static void continuous_frames_share_one_window(void)
{
    SpiWire_Frame a = frame(0x12u), b;
    a.cont = 1u;
    (void)run(&a);
    b = frame(0x34u);
    EXPECT_EQ(SpiWire_Duration(&b), 16u * 500u + 100u);   /* no lead: CS is already low */
    (void)run(&b);
    EXPECT_EQ(s_probe.selects, 1u);
    EXPECT_EQ(s_probe.deselects, 1u);
    EXPECT_EQ(s_probe.rx, 0x1234u);
    EXPECT_EQ(s_probe.rxBits, 16u);
}

static void duration_counts_lead_bits_and_trail(void)
{
    SpiWire_Frame f = frame(0u);
    EXPECT_EQ(SpiWire_Duration(&f), 100u + 16u * 500u + 100u);
    f.cont = 1u;
    EXPECT_EQ(SpiWire_Duration(&f), 100u + 16u * 500u);
}

static void short_lead_loses_the_first_bit(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.leadNs = 20u;           /* the probe needs 50 ns */
    (void)run(&f);
    EXPECT_EQ(s_probe.rxBits, 7u);
    EXPECT_EQ(s_probe.rx, 0xB4u & 0x7Fu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void short_trail_loses_the_last_bit(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.trailNs = 20u;
    (void)run(&f);
    EXPECT_EQ(s_probe.rxBits, 7u);
    EXPECT_EQ(s_probe.rx, 0xB4u >> 1);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void short_idle_is_flagged_to_the_chip(void)
{
    SpiWire_Frame f = frame(0xB4u), g;
    (void)SpiWire_Transfer(&f);               /* CS rises at the frame's end */
    g = frame(0xB4u);
    g.startNs = f.startNs + SpiWire_Duration(&f) + 50u;   /* 50 ns later; the probe needs 100 ns */
    (void)SpiWire_Transfer(&g);
    EXPECT_EQ(s_probe.flags, SPIWIRE_SEL_IDLE_SHORT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void overclocking_corrupts_bits_the_same_way_each_run(void)
{
    SpiWire_Frame f = frame(0xFFFFu);
    uint32_t first;
    f.bits = 16u;
    f.halfPeriodNs = 25u;     /* 20 MHz, the probe allows 10 MHz */
    (void)run(&f);
    first = s_probe.rx;
    EXPECT_TRUE(first != 0xFFFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    setup();
    f = frame(0xFFFFu);
    f.bits = 16u;
    f.halfPeriodNs = 25u;
    (void)run(&f);
    EXPECT_EQ(s_probe.rx, first);
}

/* ---------------------------------------------------------------- the viol mask of the spi event (M3d) */
static long s_viol[8];
static unsigned s_violN;
static void viol_hook(const char *line)
{
    const char *p = strstr(line, "\"viol\":");
    if (strstr(line, "\"type\":\"spi\"") != NULL && p != NULL && s_violN < 8u) s_viol[s_violN++] = strtol(p + 7, NULL, 10);
}
static void watch_viol(void) { s_violN = 0u; Vmcu_SetEventHook(viol_hook); }

static void event_viol_is_zero_on_a_clean_frame(void)
{
    SpiWire_Frame f = frame(0xB4u);
    watch_viol();
    (void)run(&f);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_violN, 1u);
    EXPECT_EQ(s_viol[0], 0L);
}

static void event_viol_names_each_timing_problem(void)
{
    SpiWire_Frame f = frame(0xB4u), g;
    watch_viol();
    f.leadNs = 20u;                                     /* lead short */
    (void)run(&f);
    f = frame(0xB4u);
    f.trailNs = 20u;                                    /* trail short */
    (void)run(&f);
    f = frame(0xB4u);
    f.halfPeriodNs = 25u;                               /* 20 MHz: overclock */
    (void)run(&f);
    f = frame(0xB4u);
    (void)SpiWire_Transfer(&f);
    g = frame(0xB4u);
    g.startNs = f.startNs + SpiWire_Duration(&f) + 50u;  /* idle 50 ns, the probe needs 100 */
    (void)SpiWire_Transfer(&g);
    Vmcu_RunFor(1000u);
    f = frame(0xB4u);
    f.cpha = 1u;                                        /* the probe samples in mode 0 */
    (void)run(&f);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_violN, 6u);
    EXPECT_EQ(s_viol[0], (long)SPIWIRE_VIOL_LEAD_SHORT);
    EXPECT_EQ(s_viol[1], (long)SPIWIRE_VIOL_TRAIL_SHORT);
    EXPECT_EQ(s_viol[2], (long)SPIWIRE_VIOL_OVERCLOCK);
    EXPECT_EQ(s_viol[3], 0L);
    EXPECT_EQ(s_viol[4], (long)SPIWIRE_SEL_IDLE_SHORT);
    EXPECT_EQ(s_viol[5], (long)SPIWIRE_FRAME_MODE);
}

static void event_viol_lead_only_on_the_first_frame_of_a_window(void)
{
    SpiWire_Frame a = frame(0x12u), b;
    watch_viol();
    a.cont = 1u;
    a.leadNs = 20u;
    (void)run(&a);
    b = frame(0x34u);
    b.leadNs = 20u;                                     /* inside the window: no lead */
    b.trailNs = 20u;
    (void)run(&b);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_violN, 2u);
    EXPECT_EQ(s_viol[0], (long)SPIWIRE_VIOL_LEAD_SHORT);
    EXPECT_EQ(s_viol[1], (long)SPIWIRE_VIOL_TRAIL_SHORT);
}

/* ---------------------------------------------------------------- several chips on one line */
/* a second chip, mode 0: records what it samples, drives `byte` (or nothing when drives = 0) */
static struct { uint32_t rx, rxBits, selects, n; uint8_t byte, drives; } s_two;

static void two_select(void *ctx, int selected, uint32_t flags) { (void)ctx; (void)flags; if (selected) { s_two.selects++; s_two.n = 0u; } }
static void two_rx(void *ctx, int bit) { (void)ctx; s_two.rx = (s_two.rx << 1) | (uint32_t)bit; s_two.rxBits++; }
static int two_tx(void *ctx)
{
    uint32_t n = s_two.n++;
    (void)ctx;
    if (!s_two.drives || n >= 8u) return -1;
    return (s_two.byte >> (7u - n)) & 1u;
}

static SpiWire_Slave s_twoSlave = {
    "second", 0u, 0u, 10000000u, 50u, 50u, 100u, two_select, two_rx, two_tx, NULL, NULL, NULL
};

static void add_second(uint8_t byte, uint8_t drives)
{
    memset(&s_two, 0, sizeof s_two);
    s_two.byte = byte;
    s_two.drives = drives;
    s_twoSlave.leadMinNs = 50u;
    SpiWire_Add(0u, &s_twoSlave);
}

static void two_chips_on_one_line_both_receive(void)
{
    SpiWire_Frame f = frame(0xB4u);
    add_second(0x00u, 0u);                      /* the second chip listens only */
    EXPECT_EQ(run(&f), 0x2Du);                  /* the probe alone drives MISO */
    EXPECT_EQ(s_probe.rx, 0xB4u);
    EXPECT_EQ(s_two.rx, 0xB4u);
    EXPECT_EQ(s_two.selects, 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void two_drivers_read_as_wired_and_with_a_warning(void)
{
    SpiWire_Frame f = frame(0xB4u);
    add_second(0xF0u, 1u);
    EXPECT_EQ(run(&f), 0x2Du & 0xF0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);            /* once per window, not once per bit */
}

static void detach_leaves_the_other_chip(void)
{
    SpiWire_Frame f = frame(0xB4u);
    add_second(0xF0u, 1u);
    SpiWire_Detach(0u, &s_probeSlave);
    EXPECT_EQ(run(&f), 0xF0u);
    EXPECT_EQ(s_probe.selects, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void attach_replaces_every_chip_on_the_line(void)
{
    SpiWire_Frame f = frame(0xB4u);
    add_second(0xF0u, 1u);
    SpiWire_Attach(0u, &s_probeSlave);
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_two.selects, 0u);
}

static void each_chip_checks_its_own_limits(void)
{
    SpiWire_Frame f = frame(0xB4u);
    add_second(0x00u, 0u);
    s_twoSlave.leadMinNs = 200u;                /* the frame's 100 ns lead suits the probe only */
    (void)run(&f);
    EXPECT_EQ(s_probe.rxBits, 8u);
    EXPECT_EQ(s_two.rxBits, 7u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void an_unwired_line_with_pin_none_selects_nothing(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.cs = 5u;                                  /* the fixture leaves line 5 at VMCU_PIN_NONE */
    EXPECT_EQ(SpiTest_Bench.mcu.cs[5], VMCU_PIN_NONE);
    SpiWire_Attach(5u, &s_probeSlave);          /* even a chip attached to it never sees CS */
    (void)run(&f);
    EXPECT_EQ(s_probe.selects, 0u);
    EXPECT_EQ(s_probe.rxBits, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_line_above_7_is_wired_like_any_other(void)
{
    static Vmcu_SpiBench wide;
    SpiWire_Frame f = frame(0xB4u);
    wide = SpiTest_Bench;
    wide.mcu.cs[12] = T_CS12;
    wide.mcu.csAlt[12] = T_ALT1;
    Vmcu_SetSpiBench(&wide);
    Vmcu_Reset();
    SpiTest_RoutePins();
    SpiTest_PinFunction(T_CS12, T_ALT1);
    memset(&s_probe, 0, sizeof s_probe);
    s_probe.txByte = 0x2Du;
    SpiWire_Attach(12u, &s_probeSlave);
    f.cs = 12u;
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_probe.selects, 1u);
    EXPECT_EQ(s_probe.rx, 0xB4u);
}

/* ---- what Vmcu_SpiLastFrame reports (the register snapshot reads it) ---- */
static Vmcu_SpiFrameInfo last(uint8_t cs)
{
    Vmcu_SpiFrameInfo i;
    memset(&i, 0xAA, sizeof i);
    EXPECT_EQ(Vmcu_SpiLastFrame(cs, &i), 1);
    return i;
}

static void last_frame_one_window_has_no_idle_time(void)
{
    SpiWire_Frame f = frame(0xB4u);
    Vmcu_SpiFrameInfo i;
    EXPECT_EQ(Vmcu_SpiLastFrame(0u, &i), 0);   /* nothing seen yet */
    (void)run(&f);
    i = last(0u);
    EXPECT_EQ(i.sclkHz, 1000000u);             /* half period 500 ns */
    EXPECT_EQ(i.leadNs, 100u);
    EXPECT_EQ(i.trailNs, 100u);
    EXPECT_EQ(i.trailValid, 1u);
    EXPECT_EQ(i.idleValid, 0u);                /* one window: no gap to measure */
    EXPECT_EQ(i.cpol, 0u);
    EXPECT_EQ(i.cpha, 0u);
    EXPECT_EQ(i.lsbFirst, 0u);
    EXPECT_EQ(i.bits, 8u);
    EXPECT_EQ(i.windowBits, 8u);
    EXPECT_EQ(i.windows, 1u);
    EXPECT_EQ(i.csInFunction, 1u);
    EXPECT_EQ(Vmcu_SpiLastFrame(1u, &i), 0);   /* another line: still nothing */
    EXPECT_EQ(Vmcu_SpiLastFrame(16u, &i), 0);  /* no such line */
}

static void last_frame_idle_is_the_shortest_gap(void)
{
    SpiWire_Frame f = frame(1u);
    (void)run(&f);                             /* run() waits 1000 ns after each frame */
    Vmcu_RunFor(2000u);
    f = frame(2u);
    (void)run(&f);
    EXPECT_EQ(last(0u).idleNs, 3000u);
    f = frame(3u);                             /* gap 1000 ns */
    (void)run(&f);
    Vmcu_RunFor(5000u);
    f = frame(4u);                             /* gap 6000 ns */
    (void)run(&f);
    EXPECT_EQ(last(0u).idleValid, 1u);
    EXPECT_EQ(last(0u).idleNs, 1000u);
    EXPECT_EQ(last(0u).windows, 4u);
    EXPECT_EQ(last(0u).windowBits, 8u);        /* the last window only */
}

static void last_frame_another_line_takes_over_the_open_line(void)
{
    SpiWire_Frame a = frame(0x12u), b, c;
    uint64_t durB;
    a.cont = 1u;                               /* line 0 stays low */
    (void)run(&a);
    EXPECT_EQ(last(0u).trailValid, 0u);        /* its window is still open */
    b = frame(0x34u);
    b.cs = 1u;
    durB = SpiWire_Duration(&b);
    (void)run(&b);                             /* line 1 takes the unit: line 0 rises at b's start */
    c = frame(0x56u);
    (void)run(&c);
    EXPECT_EQ(last(0u).windows, 2u);
    EXPECT_EQ(last(0u).idleValid, 1u);
    EXPECT_EQ(last(0u).idleNs, (uint32_t)(durB + 1000u));
    EXPECT_EQ(last(1u).windows, 1u);
    EXPECT_EQ(last(1u).idleValid, 0u);
    EXPECT_EQ(last(1u).leadNs, 100u);
}

static void last_frame_reports_bit_order_and_mode_of_the_master(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.lsbFirst = 1u;
    f.cpol = 1u;
    f.cpha = 1u;
    f.bits = 16u;
    f.halfPeriodNs = 250u;
    s_probeSlave.cpol = 1u;
    s_probeSlave.cpha = 1u;
    (void)run(&f);
    EXPECT_EQ(last(0u).lsbFirst, 1u);
    EXPECT_EQ(last(0u).cpol, 1u);
    EXPECT_EQ(last(0u).cpha, 1u);              /* SPI numbering, as the frame carries it */
    EXPECT_EQ(last(0u).bits, 16u);
    EXPECT_EQ(last(0u).sclkHz, 2000000u);
    f = frame(0xB4u);
    (void)run(&f);                             /* the next frame: the format follows it */
    EXPECT_EQ(last(0u).lsbFirst, 0u);
    EXPECT_EQ(last(0u).cpol, 0u);
    EXPECT_EQ(last(0u).cpha, 0u);
}

static void last_frame_gpio_cs_is_not_measured(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinGpioOut(T_CS0, 0);              /* software CS held low */
    (void)run(&f);
    f = frame(0x11u);
    (void)run(&f);
    EXPECT_EQ(last(0u).csInFunction, 0u);
    EXPECT_EQ(last(0u).trailValid, 0u);        /* the window never closes */
    EXPECT_EQ(last(0u).idleValid, 0u);
    EXPECT_EQ(last(0u).windows, 1u);
    EXPECT_EQ(last(0u).windowBits, 16u);
    EXPECT_EQ(last(0u).sclkHz, 1000000u);      /* SCLK itself is still measured */
}

static void last_frame_sclk_not_in_function_reads_zero(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinInput(T_SCLK);
    (void)run(&f);
    EXPECT_EQ(last(0u).sclkHz, 0u);
}

static void last_frame_is_cleared_by_a_reset(void)
{
    SpiWire_Frame f = frame(0xB4u);
    Vmcu_SpiFrameInfo i;
    (void)run(&f);
    f = frame(0xB4u);
    (void)run(&f);
    EXPECT_EQ(last(0u).idleValid, 1u);
    SpiTest_Fresh();
    SpiTest_RoutePins();
    EXPECT_EQ(Vmcu_SpiLastFrame(0u, &i), 0);
    f = frame(0xB4u);
    (void)run(&f);
    EXPECT_EQ(last(0u).idleValid, 0u);         /* the gap before the reset does not count */
    EXPECT_EQ(last(0u).windows, 1u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, matching_modes_carry_both_directions),
    TLIB_CASE(0, all_sixteen_mode_pairs),
    TLIB_CASE(0, master_mode0_chip_mode1_shifts_the_read),
    TLIB_CASE(0, master_mode1_chip_mode0_shifts_the_write),
    TLIB_CASE(0, lsb_first_master_reverses_the_byte),
    TLIB_CASE(0, cs_pin_not_in_function_selects_nothing),
    TLIB_CASE(0, cs_held_low_by_gpio_selects_the_chip),
    TLIB_CASE(0, sclk_not_in_function_clocks_nothing),
    TLIB_CASE(0, miso_not_routed_reads_zero),
    TLIB_CASE(0, cs_idle_level_low_never_selects_the_chip),
    TLIB_CASE(0, continuous_frames_share_one_window),
    TLIB_CASE(0, duration_counts_lead_bits_and_trail),
    TLIB_CASE(0, short_lead_loses_the_first_bit),
    TLIB_CASE(0, short_trail_loses_the_last_bit),
    TLIB_CASE(0, short_idle_is_flagged_to_the_chip),
    TLIB_CASE(0, overclocking_corrupts_bits_the_same_way_each_run),
    TLIB_CASE(0, event_viol_is_zero_on_a_clean_frame),
    TLIB_CASE(0, event_viol_names_each_timing_problem),
    TLIB_CASE(0, event_viol_lead_only_on_the_first_frame_of_a_window),
    TLIB_CASE(0, two_chips_on_one_line_both_receive),
    TLIB_CASE(0, two_drivers_read_as_wired_and_with_a_warning),
    TLIB_CASE(0, detach_leaves_the_other_chip),
    TLIB_CASE(0, attach_replaces_every_chip_on_the_line),
    TLIB_CASE(0, each_chip_checks_its_own_limits),
    TLIB_CASE(0, an_unwired_line_with_pin_none_selects_nothing),
    TLIB_CASE(0, a_line_above_7_is_wired_like_any_other),
    TLIB_CASE(0, last_frame_one_window_has_no_idle_time),
    TLIB_CASE(0, last_frame_idle_is_the_shortest_gap),
    TLIB_CASE(0, last_frame_another_line_takes_over_the_open_line),
    TLIB_CASE(0, last_frame_reports_bit_order_and_mode_of_the_master),
    TLIB_CASE(0, last_frame_gpio_cs_is_not_measured),
    TLIB_CASE(0, last_frame_sclk_not_in_function_reads_zero),
    TLIB_CASE(0, last_frame_is_cleared_by_a_reset),
};

const Tlib_Suite Suite_SpiWire = { "SpiWire", setup, s_cases, TLIB_COUNT(s_cases) };
