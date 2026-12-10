/* test_board_aurix.c - step 0: the chips beside the SPI bench (vmcu/board.c). Three L9966 wired to P33 pins:
 * RST_AB on P33.0 (L9966 0 and 1), RST_C on P33.1, SYNC on P33.2 (all three), INT on P33.3, P33.5, P33.6;
 * a switch to BAT on L9966 0 IO3, an NTC (10 kOhm, B 3435 K) on L9966 1 IO4, a pot on L9966 2 IO5.
 * The chips are off the SPI wire (Vmcu_ChipBoard.cs NONE) unless a case calls wire_up(): then the pair is on wire line 1
 * (SLSO1) and chip C on line 0 (SLSO0), the TCAN is not there. */
#include "spi_test.h"
#include "board.h"
#include "dev_l9966.h"
#include "dev_tcan2451.h"
#include "dev_tja1463.h"
#include "can_bus.h"
#include "App.h"
#include "Port.h"
#include "Mcu.h"
#include "Gpt.h"
#include "Spi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define US 1000ull
#define RST_AB VMCU_PIN_ID(33u, 0u)
#define RST_C  VMCU_PIN_ID(33u, 1u)
#define SYNC   VMCU_PIN_ID(33u, 2u)
#define INT_A  VMCU_PIN_ID(33u, 3u)
#define INT_B  VMCU_PIN_ID(33u, 5u)

static const Vmcu_BoardNet s_nets[] = {
    { RST_AB, VMCU_NET_L9966_RST, 0x3u, "L9966_RST_AB" },
    { RST_C, VMCU_NET_L9966_RST, 0x4u, "L9966_RST_C" },
    { SYNC, VMCU_NET_L9966_SYNC, 0x7u, "L9966_SYNC" },
    { INT_A, VMCU_NET_L9966_INT, 0x1u, "L9966_INT_A" },
    { INT_B, VMCU_NET_L9966_INT, 0x2u, "L9966_INT_B" },
    { VMCU_PIN_ID(33u, 6u), VMCU_NET_L9966_INT, 0x4u, "L9966_INT_C" },
};
static const Vmcu_BoardSensor s_sensors[] = {
    { "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0, 0u, 0u },
    { "CoolantTemp", 1u, 4u, VMCU_SENSOR_NTC, 0u, 25, 10000u, 3435u },
    { "PedalPos", 2u, 5u, VMCU_SENSOR_POT, 0u, 2500, 0u, 0u },
};
static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u, { VMCU_CS_NONE, VMCU_CS_NONE, VMCU_CS_NONE }, 0u, 0u, 0u };
static const Vmcu_ChipBoard s_wired = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u, { VMCU_CS_NONE, 1u, 0u }, 0u, 0u, 0u };
static Vmcu_SpiBench s_bench;

/* the "chip" and "sensor" lines the board emits, through the vmcu's event hook */
static char   s_events[8192];
static size_t s_eventsLen;

static void collect(const char *line)
{
    size_t n = strlen(line);
    if (strstr(line, "\"type\":\"chip") == NULL && strstr(line, "\"type\":\"sensor\"") == NULL) return;
    if (s_eventsLen + n + 2u >= sizeof s_events) return;
    memcpy(s_events + s_eventsLen, line, n);
    s_eventsLen += n;
    s_events[s_eventsLen++] = '\n';
    s_events[s_eventsLen] = '\0';
}

static void setup(void)
{
    Vmcu_SetEventHook(NULL);
    s_eventsLen = 0u;
    s_events[0] = '\0';
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_chips;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
}

/* the chips on real wire lines, nothing else on the bench */
static void wire_up(void)
{
    Vmcu_SetEventHook(NULL);
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_wired;
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
}

static void set_pc(Vmcu_PortRegs *p, unsigned pin, uint32_t code)
{
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(pin)], PORT_IOCR_PC_MASK(pin), code << PORT_IOCR_PC_SHIFT(pin));
}

static void drive(unsigned pin, int level)
{
    VMCU_WRITE32(P33->OMR, level ? PORT_OMR_PS(pin) : PORT_OMR_PCL(pin));
    set_pc(P33, pin, PORT_PC_OUTPUT);
}

static void chips_wait_in_wake_with_rst_pulled_down(void)
{
    EXPECT_EQ(Vmcu_PinState(RST_AB), 0);             /* input, no pull: the board's 10 kOhm pull-down */
    EXPECT_EQ(Vmcu_PinState(SYNC), 0);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_WAKE);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_WAKE);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_shared_rst_releases_both_chips(void)
{
    drive(0u, 1);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_INIT);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_WAKE);   /* RST_C is still low */
    Vmcu_RunFor(200u * US);                          /* PB time 160 us at reset (WAK_CONFIG) */
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_NORMAL);
    drive(0u, 0);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_RST_ACTIVE);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_RST_ACTIVE);
}

static void a_released_rst_pin_falls_back_to_the_pull_down(void)
{
    drive(1u, 1);
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_NORMAL);
    set_pc(P33, 1u, PORT_PC_INPUT_PULLUP);           /* the board's 10 kOhm wins over the pad's weak pull-up */
    EXPECT_EQ(Vmcu_PinState(RST_C), 0);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_RST_ACTIVE);
}

static void int_lines_idle_high_through_the_pull_up(void)
{
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
    EXPECT_EQ(Vmcu_PinLevel(INT_B), 1);
    EXPECT_EQ((int)((VMCU_READ32(P33->IN) >> 3) & 1u), 1);
}

/* L9966 frames (13.4): odd parity over the instruction word (bit 0) and the data word (bit 15) */
static int odd16(uint32_t w)
{
    unsigned n = 0u;
    for (w &= 0xFFFFu; w; w >>= 1) n += w & 1u;
    return (int)(n & 1u);
}
static uint32_t instr_word(uint8_t addr, int write, uint8_t reg)
{
    uint16_t ins = L9966_INSTR(addr, write, 1u, reg);
    return odd16(ins) ? ins : (uint32_t)(ins | 1u);
}
static uint32_t data_word(uint16_t v)
{
    v &= 0x7FFFu;
    return odd16(v) ? v : (uint32_t)(v | 0x8000u);
}

/* one 32-bit frame on a wire line, run to its end; returns what the master read */
static uint32_t xfer(uint8_t line, uint32_t mosi)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = line; f.cpha = 1u; f.bits = 32u; f.csDriven = 1u; f.csIdleHigh = 1u; f.misoRouted = 1u;
    f.halfPeriodNs = 100u; f.leadNs = 300u; f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    f.mosi = mosi;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(1000u);                               /* CS stays high long enough for the next frame (idle time) */
    return w;
}

/* L9966 0 on the pair's line: one frame starts a single conversion, which ends 41.5 us later with an INT pulse of 16 us (14.3) */
static void start_a_conversion_on_chip_0(void)
{
    uint16_t d = (uint16_t)(L9966_SC_ADC_RUN | (1u << L9966_SC_MUX_SHIFT) | 1u);
    (void)xfer(1u, (instr_word(0u, 1, L9966_REG_SC_CONF) << 16) | data_word(d));
}

static void an_int_pulse_shows_on_the_mcu_pin_while_it_lasts(void)
{
    wire_up();
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    start_a_conversion_on_chip_0();
    Vmcu_RunFor(45u * US);                           /* the conversion takes 41.5 us */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
    EXPECT_EQ((int)((VMCU_READ32(P33->IN) >> 3) & 1u), 0);
    EXPECT_EQ(Vmcu_PinState(INT_B), 1);
    Vmcu_RunFor(15u * US);
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
}

static void sync_reaches_every_chip(void)
{
    uint8_t i;
    drive(0u, 1);
    drive(1u, 1);
    Vmcu_RunFor(200u * US);
    for (i = 0u; i < 3u; i++) {
        EXPECT_EQ(DevL9966_Mode(i), L9966_MODE_NORMAL);
        EXPECT_EQ(DevL9966_Reg(i, L9966_REG_SQNCR_CTRL) & L9966_EU1_EN, 0u);   /* reset: EU1 off, EU1_SYNC_EN set */
    }
    drive(2u, 1);
    Vmcu_RunFor(2u * US);                            /* inside the 4.7 us glitch filter: no chip acted yet */
    for (i = 0u; i < 3u; i++) EXPECT_EQ(DevL9966_Reg(i, L9966_REG_SQNCR_CTRL) & L9966_EU1_EN, 0u);
    Vmcu_RunFor(8u * US);                            /* past the filter: each chip's SYNC edge starts EU1 */
    EXPECT_EQ(Vmcu_PinState(SYNC), 1);
    for (i = 0u; i < 3u; i++) EXPECT_TRUE((DevL9966_Reg(i, L9966_REG_SQNCR_CTRL) & L9966_EU1_EN) != 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_switch_sensor_drives_its_io_pin(void)
{
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);         /* open at reset */
    EXPECT_EQ(Board_SetSensor("BrakeSw", 1), 1);
    EXPECT_EQ(DevL9966_IoMv(0u, 3u), 12000u);        /* closed to BAT */
    EXPECT_EQ(Board_SetSensor("BrakeSw", 0), 1);
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);
    EXPECT_EQ(Board_SetSensor("NoSuchSensor", 1), 0);
}

/* what the board wired to an L9966 IO pin: the hook kind and its value */
static uint32_t load(uint8_t chip, uint8_t io, uint8_t *kind) { return DevL9966_IoLoad(chip, io, kind); }

static void an_ntc_is_a_resistor_that_follows_the_temperature(void)
{
    uint8_t kind;
    /* R = 10000 * exp(3435 * (1/T - 1/298.15 K)), worked out by hand: 25 C -> 10000, 85 C -> 1451.35, -40 C -> 248276.5 */
    EXPECT_EQ(load(1u, 4u, &kind), 10000u);
    EXPECT_EQ(kind, L9966_IO_RESISTOR);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", 85), 1);
    EXPECT_EQ(load(1u, 4u, &kind), 1451u);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", -40), 1);
    EXPECT_EQ(load(1u, 4u, &kind), 248277u);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", 150), 1);
    EXPECT_EQ(load(1u, 4u, &kind), 333u);   /* 10000 * exp(3435 * (1/423.15 - 1/298.15)) = 332.6 */
}

static void a_pot_drives_its_wiper_voltage(void)
{
    uint8_t kind;
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 2500u);
    EXPECT_EQ(Board_SetSensor("PedalPos", 4100), 1);
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 4100u);
    EXPECT_EQ(load(2u, 5u, &kind), 4100u);
    EXPECT_EQ(kind, L9966_IO_VOLTAGE);
}

static void values_outside_the_range_change_nothing(void)
{
    uint8_t kind;
    EXPECT_EQ(Board_SetSensor("CoolantTemp", 151), 0);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", -41), 0);
    EXPECT_EQ(load(1u, 4u, &kind), 10000u);
    EXPECT_EQ(Board_SetSensor("PedalPos", 5001), 0);
    EXPECT_EQ(Board_SetSensor("PedalPos", -1), 0);
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 2500u);
    EXPECT_EQ(Board_SetSensor("BrakeSw", 2), 0);
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);
}

static void chip_events_follow_mode_rst_and_int(void)
{
    const char *wake, *init, *normal, *low, *high;
    wire_up();
    Vmcu_SetEventHook(collect);
    Board_EmitInfo();                                /* what Vmcu_Start emits after meta */
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    start_a_conversion_on_chip_0();
    Vmcu_RunFor(70u * US);                           /* conversion 41.5 us, then the 16 us pulse */
    Vmcu_SetEventHook(NULL);
    wake = strstr(s_events, "\"idx\":0,\"mode\":\"WAKE\",\"rst\":0,\"sync\":0,\"int\":1}");
    init = strstr(s_events, "\"idx\":0,\"mode\":\"INIT\",\"rst\":1,\"sync\":0,\"int\":1}");
    normal = strstr(s_events, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":1}");
    low = strstr(s_events, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":0}");
    high = low != NULL ? strstr(low, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":1}") : NULL;
    EXPECT_TRUE(wake != NULL && init > wake && normal > init && low > normal && high > low);
    EXPECT_TRUE(strstr(s_events, "\"idx\":2,\"mode\":\"WAKE\",\"rst\":0,\"sync\":0,\"int\":1}") != NULL);
    EXPECT_TRUE(strstr(s_events, "\"idx\":2,\"mode\":\"INIT\"") == NULL);   /* RST_C stayed low */
}

static void sensor_events_at_start_and_on_each_change(void)
{
    Vmcu_SetEventHook(collect);
    Board_EmitInfo();
    EXPECT_TRUE(strstr(s_events, "\"name\":\"CoolantTemp\",\"value\":25}") != NULL);
    EXPECT_EQ(Board_SetSensor("PedalPos", 1200), 1);
    EXPECT_TRUE(strstr(s_events, "\"name\":\"PedalPos\",\"value\":1200}") != NULL);
    EXPECT_EQ(Board_SetSensor("PedalPos", 9000), 0);
    EXPECT_TRUE(strstr(s_events, "\"value\":9000") == NULL);
    Vmcu_SetEventHook(NULL);
}

static void sensor_ranges_by_kind(void)
{
    int32_t lo, hi;
    EXPECT_EQ(Board_SensorRange("BrakeSw", &lo, &hi), 1);
    EXPECT_TRUE(lo == 0 && hi == 1);
    EXPECT_EQ(Board_SensorRange("CoolantTemp", &lo, &hi), 1);
    EXPECT_TRUE(lo == -40 && hi == 150);
    EXPECT_EQ(Board_SensorRange("PedalPos", &lo, &hi), 1);
    EXPECT_TRUE(lo == 0 && hi == 5000);
    EXPECT_EQ(Board_SensorRange("NoSuchSensor", &lo, &hi), 0);
}

static void a_bench_without_chips_has_no_board(void)
{
    Vmcu_SetSpiBench(&SpiTest_Bench);
    Vmcu_Reset();
    EXPECT_TRUE(Board_Chip(0u) == NULL);
    EXPECT_EQ(Board_SetSensor("BrakeSw", 1), 0);
    EXPECT_EQ(Board_NextEvent(), UINT64_MAX);
}

/* ---------------------------------------------------------------- the chips on the wire (R3b-1 section 2) */
static char   s_pinEvents[2048];
static size_t s_pinLen;

static void collect_int_a(const char *line)
{
    size_t n = strlen(line);
    if (strstr(line, "\"type\":\"pin\"") == NULL || strstr(line, "\"pin\":\"P33.3\"") == NULL) return;
    if (s_pinLen + n + 2u >= sizeof s_pinEvents) return;
    memcpy(s_pinEvents + s_pinLen, line, n);
    s_pinLen += n;
    s_pinEvents[s_pinLen++] = '\n';
    s_pinEvents[s_pinLen] = '\0';
}

static uint32_t reply_of(uint8_t reg, uint16_t v)   /* Table 38: undriven 11b, 10101b, TRANS_F 0, address echo, data */
{
    return 0xC0000000u | 0x2A000000u | ((uint32_t)reg << 16) | data_word(v);
}

static void the_pair_on_one_line_answers_by_chip_address(void)
{
    wire_up();
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    (void)xfer(1u, (instr_word(0u, 1, L9966_REG_CURR_SRC_CTRL(1)) << 16) | data_word(0x0111u));
    (void)xfer(1u, (instr_word(1u, 1, L9966_REG_CURR_SRC_CTRL(1)) << 16) | data_word(0x0222u));
    EXPECT_EQ(DevL9966_Reg(0u, L9966_REG_CURR_SRC_CTRL(1)), 0x0111u);
    EXPECT_EQ(DevL9966_Reg(1u, L9966_REG_CURR_SRC_CTRL(1)), 0x0222u);
    EXPECT_EQ(xfer(1u, (instr_word(0u, 0, L9966_REG_CURR_SRC_CTRL(1)) << 16) | data_word(0u)), reply_of(L9966_REG_CURR_SRC_CTRL(1), 0x0111u));
    EXPECT_EQ(xfer(1u, (instr_word(1u, 0, L9966_REG_CURR_SRC_CTRL(1)) << 16) | data_word(0u)), reply_of(L9966_REG_CURR_SRC_CTRL(1), 0x0222u));
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void chip_c_answers_on_its_own_line(void)
{
    wire_up();
    drive(1u, 1);
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(xfer(0u, (instr_word(1u, 0, L9966_REG_DEV_ID) << 16) | data_word(0u)), reply_of(L9966_REG_DEV_ID, 0x5Au));
    EXPECT_EQ(xfer(0u, (instr_word(0u, 0, L9966_REG_DEV_ID) << 16) | data_word(0u)), 0xFFFFFFFFu);   /* no chip 10b on this line */
    EXPECT_EQ(xfer(1u, (instr_word(1u, 0, L9966_REG_DEV_ID) << 16) | data_word(0u)), 0xFFFFFFFFu);   /* the pair is in reset: nobody answers */
}

/* t of the first collected pin event after `from` (NULL: from the start) whose level is `level`; 0 if there is none */
static unsigned long long t_of_level(const char *from, int level, const char **next)
{
    const char *p = from != NULL ? from : s_pinEvents;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        char want[16];
        const char *t;
        (void)snprintf(want, sizeof want, "\"level\":%d", level);
        t = strstr(p, "\"t\":");
        if (eol != NULL && t != NULL && t < eol && strstr(p, want) != NULL && strstr(p, want) < eol) {
            *next = eol + 1;
            return strtoull(t + 4, NULL, 10);
        }
        if (eol == NULL) break;
        p = eol + 1;
    }
    *next = NULL;
    return 0u;
}

static void an_on_wire_conversion_emits_the_int_pin_events(void)
{
    const char *next;
    unsigned long long tLow, tHigh;
    wire_up();
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    s_pinLen = 0u;
    s_pinEvents[0] = '\0';
    Vmcu_SetEventHook(collect_int_a);
    start_a_conversion_on_chip_0();
    Vmcu_RunFor(70u * US);
    Vmcu_SetEventHook(NULL);
    tLow = t_of_level(NULL, 0, &next);                /* INT falls when the conversion ends... */
    EXPECT_TRUE(next != NULL);
    tHigh = t_of_level(next, 1, &next);               /* ...and rises again after the 16 us pulse */
    EXPECT_TRUE(next != NULL);
    EXPECT_EQ(tHigh - tLow, 16u * US);
}

static void with_cs_none_the_chips_still_run_off_the_wire(void)
{
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
    EXPECT_TRUE(Board_NextEvent() == UINT64_MAX || Board_NextEvent() > Vmcu_Now());
    EXPECT_EQ(SpiWire_NextEvent(), UINT64_MAX);      /* none of the chips is on the wire */
    DevL9966_SetRst(0u, 0);
    DevL9966_SetRst(0u, 1);
    EXPECT_TRUE(Board_NextEvent() != UINT64_MAX);    /* the board schedules the chip's event itself */
}

/* ---------------------------------------------------------------- the TCAN2451: nINT and ESR0 (R3b-1 section 3) */
static const Vmcu_BoardNet s_tcanNets[] = {
    { INT_A, VMCU_NET_TCAN_NINT, 0u, "TCAN_NINT" },
    { VMCU_PIN_NONE, VMCU_NET_TCAN_ESR0, 0u, "TCAN_ESR0" },
};
static const Vmcu_ChipBoard s_tcanOnWire = { 0u, { 0u, 0u, 0u }, s_tcanNets, 2u, NULL, 0u, { 1u, VMCU_CS_NONE, VMCU_CS_NONE }, 0u, 0u, 0u };
static const Vmcu_ChipBoard s_tcanOff = { 0u, { 0u, 0u, 0u }, s_tcanNets, 2u, NULL, 0u, { VMCU_CS_NONE, VMCU_CS_NONE, VMCU_CS_NONE }, 0u, 0u, 0u };
static const Vmcu_ChipBoard s_tcanJumper = { 0u, { 0u, 0u, 0u }, s_tcanNets, 2u, NULL, 0u, { 1u, VMCU_CS_NONE, VMCU_CS_NONE }, 1u, 0u, 0u };
#define TCAN_WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))

static void tcan_up(const Vmcu_ChipBoard *cb)
{
    Vmcu_SetEventHook(NULL);
    s_bench = SpiTest_Bench;
    s_bench.chips = cb;
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
    s_pinLen = 0u;
    s_pinEvents[0] = '\0';
}

/* one 16-bit TCAN frame (mode 0) on wire line 1, then CS stays high for gapNs */
static uint32_t tcan_frame(uint32_t word, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = 1u; f.bits = 16u; f.csDriven = 1u; f.csIdleHigh = 1u; f.misoRouted = 1u;
    f.halfPeriodNs = 250u; f.leadNs = 300u; f.trailNs = 300u;
    f.startNs = Vmcu_Now();
    f.mosi = word;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(gapNs);
    return w;
}

static char s_resetLine[512];
static void collect_reset(const char *line)
{
    if (strstr(line, "\"type\":\"reset\"") != NULL) (void)snprintf(s_resetLine, sizeof s_resetLine, "%s", line);
}

static void nint_low_on_an_enabled_flag_and_high_after_the_w1c_write(void)
{
    const char *next;
    unsigned long long tHigh;
    tcan_up(&s_tcanOnWire);
    EXPECT_TRUE(Board_Chip(0u) == NULL);
    EXPECT_EQ(DevTcan_Nint(), 0);                    /* PWRON is set and enabled at power-up */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
    Vmcu_RunFor(1u * US);
    Vmcu_SetEventHook(collect_int_a);
    (void)tcan_frame(TCAN_WR(TCAN_REG_INT_2, TCAN_INT2_PWRON), 0u);   /* W1C: nINT rises with the frame, not at the next timeline event */
    Vmcu_SetEventHook(NULL);
    tHigh = t_of_level(NULL, 1, &next);
    EXPECT_TRUE(next != NULL);
    EXPECT_EQ(tHigh, (unsigned long long)Vmcu_Now());
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
    (void)tcan_frame(0x1u, 2000u);                   /* a one-bit frame: SPIERR, enabled in INT_EN_3 */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
    EXPECT_EQ((int)((VMCU_READ32(P33->IN) >> 3) & 1u), 0);
}

static void nrst_falls_at_600_ms_and_resets_the_ecu_through_esr0(void)
{
    tcan_up(&s_tcanOnWire);
    s_resetLine[0] = '\0';
    Vmcu_SetEventHook(collect_reset);
    Vmcu_RunFor(599u * 1000u * US);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(2u * 1000u * US);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(DevTcan_Nrst(), 0);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_TRUE(strstr(s_resetLine, "\"source\":\"TCAN2451\"") != NULL);
}

/* Sleep with VCC1 kept on (as sleep_keeps_vcc1_when_vcc1_cfg_says_so), so the ECU stays powered and nRST can be seen */
static void tcan_sleep_with_vcc1_on(void)
{
    (void)tcan_frame(TCAN_WR(TCAN_REG_VREG_CONFIG1, TCAN_VCC1_ON_IN_SLEEP | 0x20u), 2000u);
    (void)tcan_frame(TCAN_WR(TCAN_REG_SBC_CONFIG, 0x82u | (TCAN_MODE_SEL_SLEEP << TCAN_MODE_SEL_SHIFT)), 2000u);
}

static void a_wake_after_sleep_drops_nrst_but_does_not_reset_the_ecu(void)
{
    tcan_up(&s_tcanOnWire);
    tcan_sleep_with_vcc1_on();
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    DevTja_Init();                                   /* the partner node's wake-up pattern reaches the TCAN through the board's bus */
    DevTja_SendWup(Vmcu_Now() + 10u * US);
    Vmcu_RunFor(100u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_CANINT);
    EXPECT_EQ(DevTcan_Nrst(), 0);                    /* nRST falls in Restart... */
    EXPECT_TRUE(DevTcan_NrstCause() == NULL);
    Vmcu_RunFor(2u * 1000u * US);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);                /* ...but a wake gives ESR0 no reset cause: the ECU is not reset */
    EXPECT_EQ(DevTcan_Nrst(), 1);
}

static void the_restart_counter_past_its_limit_resets_the_ecu_through_esr0_then_the_chip_sleeps(void)
{
    tcan_up(&s_tcanOnWire);
    (void)tcan_frame(TCAN_WR(TCAN_REG_RSRT_CNTR, 0x10u), 2000u);      /* RSRT_CNTR_SEL 1, as in test_dev_tcan2451 */
    Vmcu_RunFor(601u * 1000u * US);                  /* long window missed: restart 1 (within the limit): ESR0 resets the ECU once */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    /* The second miss is restart 2 > limit 1. enter_restart raises RSRT_CNT and drops nRST with the cause first, so ESR0
       resets the ECU once more (ResetCount 2); then the chip goes to Sleep, and with VCC1 off in Sleep it powers the ECU off. */
    Vmcu_RunFor(603u * 1000u * US);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_RSRT_CNT, TCAN_INT3_RSRT_CNT);
    EXPECT_EQ(Vmcu_ResetCount(), 2u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
}

static void with_cs_none_there_is_no_tcan(void)
{
    tcan_up(&s_tcanOff);
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);              /* the pull-up alone */
    EXPECT_EQ(SpiWire_NextEvent(), UINT64_MAX);
    Vmcu_RunFor(700u * 1000u * US);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
}

/* the lab's development-board jumper holds the watchdog off (not a TCAN2451 feature): no 600 ms reset */
static void jumper_on_the_watchdog_never_resets_the_ecu(void)
{
    tcan_up(&s_tcanJumper);
    Vmcu_RunFor(2000u * 1000u * US);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1) >> TCAN_WD_CONFIG_SHIFT, 0u);   /* the chip reads as watchdog off */
}

static void jumper_off_the_same_bench_resets_at_600_ms(void)
{
    tcan_up(&s_tcanOnWire);
    Vmcu_RunFor(599u * 1000u * US);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(2u * 1000u * US);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
}

/* ---------------------------------------------------------------- R4: power cycle and reboot (the app's loop, in the test) */
/* a partner TJA1463 sends one wake-up pattern at 20 ms; the watchdog jumper is on, so nothing else happens by itself */
static const Vmcu_ChipBoard s_tcanPartner = { 0u, { 0u, 0u, 0u }, s_tcanNets, 2u, NULL, 0u, { 1u, VMCU_CS_NONE, VMCU_CS_NONE }, 1u, 1u, 20u };
#define PAD7 VMCU_PIN_ID(33u, 7u)                    /* an MCU pin no net touches: only the MCU can drive it */

static unsigned s_boots;
static uint64_t s_bootAt[4];
static uint64_t s_limitNs;                           /* the test's own end of the run */
static void   (*s_init)(unsigned boot);

/* what app/main.c does: Init, idle until the loop ends, reboot; plus a time limit for the tests that would reboot for ever */
static void app_loop(void (*init)(unsigned boot))
{
    s_boots = 0u;
    s_limitNs = UINT64_MAX;
    s_init = init;
    do {
        s_boots++;
        if (s_boots < 4u) s_bootAt[s_boots] = Vmcu_Now();
        s_init(s_boots);
        while (Vmcu_Running() && Vmcu_Now() < s_limitNs) Vmcu_WaitForInterrupt();
    } while (Vmcu_Now() < s_limitNs && Vmcu_Reboot());
}

/* Sleep with VCC1 off (the reset value): the SBC takes the MCU supply away */
static void tcan_sleep(void)
{
    (void)tcan_frame(TCAN_WR(TCAN_REG_SBC_CONFIG, 0x82u | (TCAN_MODE_SEL_SLEEP << TCAN_MODE_SEL_SHIFT)), 2000u);
}

static void init_sleep_once(unsigned boot)
{
    SpiTest_RoutePins();
    if (boot != 1u) return;
    drive(7u, 1);
    (void)tcan_frame(TCAN_WR(TCAN_REG_SCRATCH_PAD, 0x5Au), 2000u);
    tcan_sleep();
}

static void sleep_with_vcc1_off_powers_the_mcu_off_and_the_pads_float(void)
{
    tcan_up(&s_tcanJumper);
    SpiTest_RoutePins();
    drive(7u, 1);
    EXPECT_EQ(Vmcu_PinState(PAD7), 1);
    EXPECT_TRUE(Vmcu_Running());
    tcan_sleep();
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(Vmcu_Running(), 0);                    /* the app's loop ends... */
    EXPECT_EQ(Vmcu_PinState(PAD7), -1);              /* ...the output is released, nothing pulls the pin */
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);              /* the board's pull-up still acts on nINT */
    EXPECT_EQ(Vmcu_BootCount(), 1u);
    Vmcu_RunFor(10u * 1000u * US);                   /* time goes on without the MCU */
    EXPECT_TRUE(Vmcu_Now() > 10u * 1000u * US);
    EXPECT_EQ(Vmcu_Running(), 0);
}

static void a_partner_wup_powers_the_mcu_on_again_and_keeps_time_and_the_board(void)
{
    tcan_up(&s_tcanPartner);
    app_loop(init_sleep_once);
    EXPECT_EQ(s_boots, 2u);
    EXPECT_EQ(Vmcu_BootCount(), 2u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);                /* a wake gives ESR0 no reset cause */
    EXPECT_TRUE(s_bootAt[2] > 20u * 1000u * US);     /* the pattern is at 20 ms... */
    EXPECT_TRUE(s_bootAt[2] >= 22u * 1000u * US);    /* ...and the MCU boots when nRST rises, 2 ms (Restart) later */
    EXPECT_TRUE(s_bootAt[2] < 23u * 1000u * US);
    EXPECT_TRUE(Vmcu_Now() >= s_bootAt[2]);          /* simulated time was kept, not restarted */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x5Au);   /* the chip kept its state */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    EXPECT_TRUE(CanBus_LastEdge() > 20u * 1000u * US);     /* the bus kept its history */
    EXPECT_EQ(Vmcu_PinState(PAD7), -1);              /* the registers were reset: the pin is an input again, nothing drives it */
}

static void init_after_wake_stops_at_once(unsigned boot)
{
    SpiTest_RoutePins();
    if (boot == 2u) s_limitNs = Vmcu_Now();          /* the second boot is all the test wants to see */
}

static void an_esr0_watchdog_reset_reboots_the_mcu(void)
{
    tcan_up(&s_tcanOnWire);                          /* no jumper: the long window runs out at 600 ms */
    app_loop(init_after_wake_stops_at_once);
    EXPECT_EQ(s_boots, 2u);
    EXPECT_EQ(Vmcu_BootCount(), 2u);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
    EXPECT_TRUE(s_bootAt[2] >= 602u * 1000u * US);   /* at nRST release, 2 ms after it fell */
    EXPECT_TRUE(s_bootAt[2] < 604u * 1000u * US);
    EXPECT_EQ(DevTcan_Nrst(), 1);
}

static void the_mcu_is_held_in_reset_until_nrst_rises(void)
{
    tcan_up(&s_tcanOnWire);
    SpiTest_RoutePins();
    drive(7u, 1);
    Vmcu_RunFor(601u * 1000u * US);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(DevTcan_Nrst(), 0);
    EXPECT_EQ(Vmcu_Running(), 0);
    EXPECT_EQ(Vmcu_PinState(PAD7), -1);              /* held in reset: the pad is released */
    EXPECT_EQ(Vmcu_BootCount(), 1u);
    EXPECT_EQ(Vmcu_Reboot(), 1);
    EXPECT_EQ(Vmcu_BootCount(), 2u);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    EXPECT_TRUE(Vmcu_Now() >= 602u * 1000u * US);
    EXPECT_EQ(Vmcu_Running(), 1);
    EXPECT_EQ(Vmcu_Reboot(), 0);                     /* nothing is pending now */
}

static void an_mcu_off_with_no_wake_planned_ends_the_run(void)
{
    tcan_up(&s_tcanJumper);                          /* no partner */
    app_loop(init_sleep_once);
    EXPECT_EQ(s_boots, 1u);
    EXPECT_EQ(Vmcu_BootCount(), 1u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_Running(), 0);
    EXPECT_EQ(Vmcu_Reboot(), 0);
    EXPECT_EQ(Vmcu_PinState(PAD7), -1);
}

static void a_partner_without_a_tcan_on_the_wire_changes_nothing(void)
{
    static const Vmcu_ChipBoard noTcan = { 0u, { 0u, 0u, 0u }, s_tcanNets, 2u, NULL, 0u, { VMCU_CS_NONE, VMCU_CS_NONE, VMCU_CS_NONE }, 0u, 1u, 20u };
    tcan_up(&noTcan);
    Vmcu_RunFor(50u * 1000u * US);
    EXPECT_EQ(CanBus_EdgeCount(), 0u);
    EXPECT_EQ(Vmcu_Running(), 1);
}

/* what app/main.c does before App_Init: the start-up code's RAM init, as the drivers' static data sees it */
static void ram_init(void)
{
    Port_Lab_Reset();
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
    Spi_Lab_Reset();
}

static unsigned s_irqsAfterBoot2;
static void count_irqs(const char *line)
{
    if (s_boots >= 2u && strstr(line, "\"type\":\"irq\"") != NULL) s_irqsAfterBoot2++;
}

static void init_app(unsigned boot)
{
    ram_init();
    App_Init();                                      /* the real app: Mcu, Port, Gpt, the 10 ms task */
    SpiTest_RoutePins();                             /* the test's own TCAN wiring on top of the app's pins */
    if (boot == 1u) tcan_sleep();
    if (boot == 2u) s_limitNs = Vmcu_Now() + 55u * 1000u * US;
}

static void the_apps_10_ms_task_comes_back_after_a_wake_reboot(void)
{
    tcan_up(&s_tcanPartner);
    s_irqsAfterBoot2 = 0u;
    Vmcu_SetEventHook(count_irqs);
    app_loop(init_app);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_boots, 2u);
    EXPECT_TRUE(s_irqsAfterBoot2 >= 4u);             /* the Gpt tick fires again: Gpt_Init ran on a clean driver */
}

static void max_ms_ends_the_run_while_the_mcu_is_off(void)
{
    char a0[] = "tests", a1[] = "--max-ms", a2[] = "15";
    char *argv[] = { a0, a1, a2 };
    char *argv0[] = { a0 };
    Vmcu_SetEventHook(NULL);
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_tcanJumper;                   /* no partner: nothing wakes the MCU */
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Start(3, argv);
    SpiTest_RoutePins();
    tcan_sleep();
    EXPECT_EQ(Vmcu_Running(), 0);
    EXPECT_EQ(Vmcu_Reboot(), 0);                     /* the run is over at --max-ms, the MCU never booted */
    EXPECT_EQ(Vmcu_BootCount(), 1u);
    EXPECT_TRUE(Vmcu_Now() >= 15u * 1000u * US);
    EXPECT_TRUE(Vmcu_Now() < 16u * 1000u * US);
    Vmcu_Start(1, argv0);                            /* back to no limit for the cases that follow */
}

static void quit_ends_the_run_while_the_mcu_is_off(void)
{
    tcan_up(&s_tcanPartner);                         /* a wake is planned: without quit the MCU would boot again */
    tcan_sleep();
    EXPECT_EQ(Vmcu_Running(), 0);
    (void)Vmcu_ApplyCommand("{\"cmd\":\"quit\"}");
    EXPECT_EQ(Vmcu_Reboot(), 0);                     /* quit wins over the planned wake */
    EXPECT_EQ(Vmcu_BootCount(), 1u);
}

static void no_isr_runs_once_the_mcu_has_lost_power(void)
{
    tcan_up(&s_tcanJumper);
    Vmcu_RunFor(1u * US);
    tcan_sleep();
    EXPECT_EQ(Vmcu_Running(), 0);
    Vmcu_WaitForInterrupt();                         /* the idle step may pass events; no ISR is dispatched */
    EXPECT_EQ(Vmcu_LedOn(PAD7), 0);
    EXPECT_EQ(Vmcu_Running(), 0);
}

/* ---------------------------------------------------------------- the dashboard's wup command, through the stdin path (Vmcu_ApplyCommand) */
/* a refused command warns once and plans nothing */
static void wup_refused(const char *body)
{
    uint32_t before = Vmcu_WarnCount();
    (void)Vmcu_ApplyCommand(body);
    EXPECT_EQ(Vmcu_WarnCount(), before + 1u);
    EXPECT_EQ(CanBus_FreeSlots(), CANBUS_MAX_PLANNED);
    EXPECT_TRUE(CanBus_NextEvent() == UINT64_MAX);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "nothing sent") != NULL);
}

static void wup_accepted(const char *body)
{
    uint32_t before = Vmcu_WarnCount();
    (void)Vmcu_ApplyCommand(body);
    EXPECT_EQ(Vmcu_WarnCount(), before);
    EXPECT_EQ(CanBus_FreeSlots(), CANBUS_MAX_PLANNED - TJA_PATTERN_EDGES);
}

static void the_wup_command_takes_none_or_all_three_phases_as_whole_numbers_of_ns(void)
{
    static const char *const bad[] = {
        "{\"cmd\":\"wup\",\"dom1\":300}",                                        /* a partial list */
        "{\"cmd\":\"wup\",\"dom1\":300,\"rec\":7000}",
        "{\"cmd\":\"wup\",\"rec\":7000,\"dom2\":900}",
        "{\"cmd\":\"wup\",\"dom1\":-1,\"rec\":5000,\"dom2\":5000}",           /* negative: strtoul would wrap it */
        "{\"cmd\":\"wup\",\"dom1\":5000,\"rec\":-5000,\"dom2\":5000}",
        "{\"cmd\":\"wup\",\"dom1\":5000,\"rec\":5000,\"dom2\":-0}",
        "{\"cmd\":\"wup\",\"dom1\":\"x\",\"rec\":5000,\"dom2\":5000}",         /* not a number */
        "{\"cmd\":\"wup\",\"dom1\":abc,\"rec\":5000,\"dom2\":5000}",
        "{\"cmd\":\"wup\",\"dom1\":,\"rec\":5000,\"dom2\":5000}",
        "{\"cmd\":\"wup\",\"dom1\":1.5,\"rec\":5000,\"dom2\":5000}",         /* not whole */
        "{\"cmd\":\"wup\",\"dom1\":1e3,\"rec\":5000,\"dom2\":5000}",
        "{\"cmd\":\"wup\",\"dom1\":5000x,\"rec\":5000,\"dom2\":5000}",         /* trailing junk */
        "{\"cmd\":\"wup\",\"dom1\":+5,\"rec\":5000,\"dom2\":5000}",
        "{\"cmd\":\"wup\",\"dom1\":0,\"rec\":5000,\"dom2\":5000}",            /* a phase of no length */
        "{\"cmd\":\"wup\",\"dom1\":5000,\"rec\":100000001,\"dom2\":5000}",    /* one past the bound */
        "{\"cmd\":\"wup\",\"dom1\":99999999999999999999,\"rec\":5,\"dom2\":5}",   /* out of range for the type */
    };
    size_t i;
    tcan_up(&s_tcanOnWire);
    for (i = 0u; i < sizeof bad / sizeof bad[0]; i++) wup_refused(bad[i]);
    EXPECT_EQ(Vmcu_WarnCount(), (uint32_t)(sizeof bad / sizeof bad[0]));
}

static void the_wup_command_plans_a_whole_pattern_when_the_phases_are_good(void)
{
    tcan_up(&s_tcanOnWire);
    wup_accepted("{\"cmd\":\"wup\"}");                                              /* the valid pattern */
    tcan_up(&s_tcanOnWire);
    wup_accepted("{\"cmd\":\"wup\",\"dom1\":300,\"rec\":7000,\"dom2\":900}");     /* a test pattern */
    tcan_up(&s_tcanOnWire);
    wup_accepted("{\"cmd\":\"wup\",\"dom1\":1,\"rec\":100000000,\"dom2\":100000000}");   /* both ends of the range */
    tcan_up(&s_tcanOnWire);
    wup_accepted("{\"cmd\":\"wup\",\"dom1\":5000 , \"rec\":5000,\"dom2\":5000}");
}

static void a_board_without_a_tcan_has_no_can_bus_for_the_wup_command(void)
{
    tcan_up(&s_tcanOff);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    (void)Vmcu_ApplyCommand("{\"cmd\":\"wup\"}");
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "the board has no CAN bus") != NULL);
}

static void a_wup_command_that_does_not_fit_whole_is_refused_and_leaves_the_bus_alone(void)
{
    unsigned i;
    tcan_up(&s_tcanOnWire);
    for (i = 0u; i < CANBUS_MAX_PLANNED / TJA_PATTERN_EDGES; i++) (void)Vmcu_ApplyCommand("{\"cmd\":\"wup\"}");   /* time stands still: they all wait */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_EQ(CanBus_FreeSlots(), 0u);
    (void)Vmcu_ApplyCommand("{\"cmd\":\"wup\"}");
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "no room for the whole pattern") != NULL);
    EXPECT_EQ(CanBus_FreeSlots(), 0u);                                                 /* nothing was dropped or added */
    Vmcu_RunFor(1000u * US);                                                           /* the waiting patterns run out: the bus ends recessive */
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);
    EXPECT_EQ(CanBus_FreeSlots(), CANBUS_MAX_PLANNED);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, chips_wait_in_wake_with_rst_pulled_down),
    TLIB_CASE(0, a_shared_rst_releases_both_chips),
    TLIB_CASE(0, a_released_rst_pin_falls_back_to_the_pull_down),
    TLIB_CASE(0, int_lines_idle_high_through_the_pull_up),
    TLIB_CASE(0, an_int_pulse_shows_on_the_mcu_pin_while_it_lasts),
    TLIB_CASE(0, sync_reaches_every_chip),
    TLIB_CASE(0, a_switch_sensor_drives_its_io_pin),
    TLIB_CASE(0, an_ntc_is_a_resistor_that_follows_the_temperature),
    TLIB_CASE(0, a_pot_drives_its_wiper_voltage),
    TLIB_CASE(0, values_outside_the_range_change_nothing),
    TLIB_CASE(0, chip_events_follow_mode_rst_and_int),
    TLIB_CASE(0, sensor_events_at_start_and_on_each_change),
    TLIB_CASE(0, sensor_ranges_by_kind),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
    TLIB_CASE(0, the_pair_on_one_line_answers_by_chip_address),
    TLIB_CASE(0, chip_c_answers_on_its_own_line),
    TLIB_CASE(0, an_on_wire_conversion_emits_the_int_pin_events),
    TLIB_CASE(0, with_cs_none_the_chips_still_run_off_the_wire),
    TLIB_CASE(0, nint_low_on_an_enabled_flag_and_high_after_the_w1c_write),
    TLIB_CASE(0, nrst_falls_at_600_ms_and_resets_the_ecu_through_esr0),
    TLIB_CASE(0, a_wake_after_sleep_drops_nrst_but_does_not_reset_the_ecu),
    TLIB_CASE(0, the_restart_counter_past_its_limit_resets_the_ecu_through_esr0_then_the_chip_sleeps),
    TLIB_CASE(0, with_cs_none_there_is_no_tcan),
    TLIB_CASE(0, jumper_on_the_watchdog_never_resets_the_ecu),
    TLIB_CASE(0, jumper_off_the_same_bench_resets_at_600_ms),
    TLIB_CASE(0, sleep_with_vcc1_off_powers_the_mcu_off_and_the_pads_float),
    TLIB_CASE(0, a_partner_wup_powers_the_mcu_on_again_and_keeps_time_and_the_board),
    TLIB_CASE(0, an_esr0_watchdog_reset_reboots_the_mcu),
    TLIB_CASE(0, the_mcu_is_held_in_reset_until_nrst_rises),
    TLIB_CASE(0, an_mcu_off_with_no_wake_planned_ends_the_run),
    TLIB_CASE(0, a_partner_without_a_tcan_on_the_wire_changes_nothing),
    TLIB_CASE(0, the_apps_10_ms_task_comes_back_after_a_wake_reboot),
    TLIB_CASE(0, max_ms_ends_the_run_while_the_mcu_is_off),
    TLIB_CASE(0, quit_ends_the_run_while_the_mcu_is_off),
    TLIB_CASE(0, no_isr_runs_once_the_mcu_has_lost_power),
    TLIB_CASE(0, the_wup_command_takes_none_or_all_three_phases_as_whole_numbers_of_ns),
    TLIB_CASE(0, the_wup_command_plans_a_whole_pattern_when_the_phases_are_good),
    TLIB_CASE(0, a_board_without_a_tcan_has_no_can_bus_for_the_wup_command),
    TLIB_CASE(0, a_wup_command_that_does_not_fit_whole_is_refused_and_leaves_the_bus_alone),
};

const Tlib_Suite Suite_Board = { "Board", setup, s_cases, TLIB_COUNT(s_cases) };
