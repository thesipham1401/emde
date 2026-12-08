/* test_dev_eeprom.c - step 0: the LEE25 EEPROM on CS1, driven straight through the wire */
#include "spi_test.h"
#include <string.h>

static uint8_t s_cpol, s_cpha, s_holdCs;   /* s_holdCs: the last frame of xfer keeps CS asserted */

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    s_cpol = 0u;
    s_cpha = 0u;
    s_holdCs = 0u;
}

/* one CS window on CS1: n bytes at 1 MHz, CS held between them; rx gets MISO as the master read it */
static void xfer(const uint8_t *tx, uint8_t *rx, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n; i++) {
        SpiWire_Frame f;
        uint32_t w;
        memset(&f, 0, sizeof f);
        f.cs = 1u;
        f.cpol = s_cpol;
        f.cpha = s_cpha;
        f.bits = 8u;
        f.cont = (i + 1u < n || s_holdCs) ? 1u : 0u;
        f.csDriven = 1u;
        f.csIdleHigh = 1u;
        f.misoRouted = 1u;
        f.halfPeriodNs = 500u;
        f.leadNs = 200u;
        f.trailNs = 200u;
        f.startNs = Vmcu_Now();
        f.mosi = tx[i];
        Vmcu_RunFor(SpiWire_Duration(&f));
        w = SpiWire_Transfer(&f);
        if (rx) rx[i] = (uint8_t)w;
    }
    Vmcu_RunFor(1000u);   /* CS high longer than tCSH */
}

static void cmd(uint8_t c) { xfer(&c, NULL, 1u); }

static uint8_t rdsr(void)
{
    uint8_t tx[2] = { EE_CMD_RDSR, 0u }, rx[2];
    xfer(tx, rx, 2u);
    return rx[1];
}

static void read_bytes(uint16_t addr, uint8_t *out, uint32_t n)
{
    uint8_t tx[16] = { EE_CMD_READ, (uint8_t)(addr >> 8), (uint8_t)addr }, rx[16];
    xfer(tx, rx, 3u + n);
    memcpy(out, &rx[3], n);
}

static void write_bytes(uint16_t addr, const uint8_t *data, uint32_t n)
{
    uint8_t tx[16] = { EE_CMD_WRITE, (uint8_t)(addr >> 8), (uint8_t)addr };
    memcpy(&tx[3], data, n);
    xfer(tx, NULL, 3u + n);
}

static void read_returns_the_array(void)
{
    uint8_t got[2];
    DevEeprom_Poke(0x0100u, 0x5Au);
    read_bytes(0x0100u, got, 2u);
    EXPECT_EQ(got[0], 0x5Au);
    EXPECT_EQ(got[1], 0xFFu);   /* erased */
}

static void so_is_not_driven_during_command_and_address(void)
{
    uint8_t tx[4] = { EE_CMD_READ, 0x00u, 0x00u, 0x00u }, rx[4];
    DevEeprom_Poke(0u, 0x00u);
    xfer(tx, rx, 4u);
    EXPECT_EQ(rx[0], 0xFFu);    /* the board pull-up */
    EXPECT_EQ(rx[2], 0xFFu);
    EXPECT_EQ(rx[3], 0x00u);
}

static void write_without_wren_is_ignored(void)
{
    uint8_t d = 0x11u;
    write_bytes(0x0010u, &d, 1u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xFFu);
    EXPECT_EQ(rdsr(), 0u);
}

static void wren_sets_wel(void)
{
    cmd(EE_CMD_WREN);
    EXPECT_EQ(rdsr(), EE_ST_WEL);
    cmd(EE_CMD_WRDI);
    EXPECT_EQ(rdsr(), 0u);
}

static void write_commits_at_cs_rise_and_stays_busy_for_twc(void)
{
    uint8_t d[2] = { 0xAAu, 0xBBu };
    cmd(EE_CMD_WREN);
    write_bytes(0x0010u, d, 2u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xAAu);
    EXPECT_EQ(DevEeprom_Peek(0x0011u), 0xBBu);
    EXPECT_EQ(rdsr(), EE_ST_WIP);            /* WEL cleared, busy */
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(rdsr(), 0u);
}

static void busy_part_answers_only_rdsr(void)
{
    uint8_t d = 0x22u, got;
    DevEeprom_Poke(0x0040u, 0x33u);
    cmd(EE_CMD_WREN);
    write_bytes(0x0010u, &d, 1u);
    read_bytes(0x0040u, &got, 1u);
    EXPECT_EQ(got, 0xFFu);                   /* ignored: SO floats to the pull-up */
    Vmcu_RunFor(5000000u);
    read_bytes(0x0040u, &got, 1u);
    EXPECT_EQ(got, 0x33u);
}

static void write_wraps_inside_the_page(void)
{
    uint8_t d[2] = { 0x01u, 0x02u };
    cmd(EE_CMD_WREN);
    write_bytes(0x001Fu, d, 2u);             /* 32-byte pages: 0x1F then back to 0x00 */
    EXPECT_EQ(DevEeprom_Peek(0x001Fu), 0x01u);
    EXPECT_EQ(DevEeprom_Peek(0x0000u), 0x02u);
    EXPECT_EQ(DevEeprom_Peek(0x0020u), 0xFFu);
}

static void write_ending_off_a_byte_boundary_is_aborted(void)
{
    uint8_t tx[4] = { EE_CMD_WRITE, 0x00u, 0x10u, 0x44u };
    SpiWire_Frame f;
    cmd(EE_CMD_WREN);
    /* the whole write, then 4 extra bits before CS rises */
    {
        uint32_t i;
        for (i = 0u; i < 5u; i++) {
            memset(&f, 0, sizeof f);
            f.cs = 1u;
            f.bits = (i == 4u) ? 4u : 8u;
            f.cont = (i < 4u) ? 1u : 0u;
            f.csDriven = 1u;
            f.csIdleHigh = 1u;
            f.misoRouted = 1u;
            f.halfPeriodNs = 500u;
            f.leadNs = 200u;
            f.trailNs = 200u;
            f.startNs = Vmcu_Now();
            f.mosi = (i < 4u) ? tx[i] : 0u;
            Vmcu_RunFor(SpiWire_Duration(&f));
            (void)SpiWire_Transfer(&f);
        }
    }
    Vmcu_RunFor(1000u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xFFu);
    EXPECT_EQ(rdsr(), EE_ST_WEL);            /* nothing programmed, WEL still set */
}

static void block_protect_all_blocks_every_write(void)
{
    uint8_t tx[2] = { EE_CMD_WRSR, 0x0Cu }, d = 0x55u;
    cmd(EE_CMD_WREN);
    xfer(tx, NULL, 2u);
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(rdsr(), 0x0Cu);
    cmd(EE_CMD_WREN);
    write_bytes(0x0000u, &d, 1u);
    EXPECT_EQ(DevEeprom_Peek(0x0000u), 0xFFu);
}

static void switching_chip_select_closes_the_open_window(void)
{
    uint8_t tx[4] = { EE_CMD_WRITE, 0x00u, 0x20u, 0x66u };
    SpiWire_Frame f;
    cmd(EE_CMD_WREN);
    s_holdCs = 1u;
    xfer(tx, NULL, 4u);                      /* CONT on the last frame: CS1 stays low */
    s_holdCs = 0u;
    EXPECT_EQ(SpiWire_Selected(1u), 1);
    memset(&f, 0, sizeof f);                 /* the unit now talks to CS0: it drives CS1 high */
    f.cs = 0u;
    f.bits = 8u;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 200u;
    f.trailNs = 200u;
    f.startNs = Vmcu_Now();
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
    EXPECT_EQ(SpiWire_Selected(1u), 0);
    EXPECT_EQ(SpiWire_Selected(0u), 0);
    EXPECT_EQ(DevEeprom_Peek(0x0020u), 0x66u);   /* the write committed when CS1 rose */
}

static void switching_chip_select_leaves_a_gpio_held_line_alone(void)
{
    uint8_t tx[4] = { EE_CMD_WRITE, 0x00u, 0x20u, 0x66u };
    SpiWire_Frame f;
    cmd(EE_CMD_WREN);
    SpiTest_PinGpioOut(T_CS1, 0);                /* CS1 is held low by the pad, not driven by the unit */
    s_holdCs = 1u;
    xfer(tx, NULL, 4u);                      /* CONT on the last frame: CS1 stays low (pad) */
    s_holdCs = 0u;
    EXPECT_EQ(SpiWire_Selected(1u), 1);
    memset(&f, 0, sizeof f);                 /* the unit now talks to CS0: it must not touch the pad-held CS1 */
    f.cs = 0u;
    f.bits = 8u;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 200u;
    f.trailNs = 200u;
    f.startNs = Vmcu_Now();
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
    EXPECT_EQ(SpiWire_Selected(1u), 1);          /* the unit does not drive CS1: it stays selected */
    EXPECT_EQ(SpiWire_Selected(0u), 0);
    EXPECT_EQ(DevEeprom_Peek(0x0020u), 0xFFu);   /* CS1 never rose: nothing programmed */
}

static void zero_chip_parameters_are_clamped_with_warnings(void)
{
    static Vmcu_SpiBench bad;
    uint8_t got;
    bad = SpiTest_Bench;
    bad.eeprom.sizeBytes = 0u;
    bad.eeprom.pageSize = 0u;
    bad.eeprom.addrBytes = 0u;
    Vmcu_SetSpiBench(&bad);
    Vmcu_Reset();
    SpiTest_RoutePins();
    EXPECT_EQ(Vmcu_WarnCount(), 3u);             /* one warning per parameter, no crash, no hang */
    read_bytes(0x0010u, &got, 1u);
    EXPECT_EQ(got, 0xFFu);
    cmd(EE_CMD_WREN);
    got = 0x77u;
    write_bytes(0x0010u, &got, 1u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0x77u);
}

static void mode3_works_too(void)
{
    uint8_t got;
    s_cpol = 1u;
    s_cpha = 1u;
    DevEeprom_Poke(0x0200u, 0xC3u);
    read_bytes(0x0200u, &got, 1u);
    EXPECT_EQ(got, 0xC3u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, read_returns_the_array),
    TLIB_CASE(0, so_is_not_driven_during_command_and_address),
    TLIB_CASE(0, write_without_wren_is_ignored),
    TLIB_CASE(0, wren_sets_wel),
    TLIB_CASE(0, write_commits_at_cs_rise_and_stays_busy_for_twc),
    TLIB_CASE(0, busy_part_answers_only_rdsr),
    TLIB_CASE(0, write_wraps_inside_the_page),
    TLIB_CASE(0, write_ending_off_a_byte_boundary_is_aborted),
    TLIB_CASE(0, block_protect_all_blocks_every_write),
    TLIB_CASE(0, switching_chip_select_closes_the_open_window),
    TLIB_CASE(0, switching_chip_select_leaves_a_gpio_held_line_alone),
    TLIB_CASE(0, zero_chip_parameters_are_clamped_with_warnings),
    TLIB_CASE(0, mode3_works_too),
};

const Tlib_Suite Suite_Eeprom = { "Eeprom", setup, s_cases, TLIB_COUNT(s_cases) };
