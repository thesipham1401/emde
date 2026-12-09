/* test_board_aurix.c - step 0: the chips beside the SPI bench (vmcu/board.c). Three L9966 wired to P33 pins:
 * RST_AB on P33.0 (L9966 0 and 1), RST_C on P33.1, SYNC on P33.2 (all three), INT on P33.3, P33.5, P33.6;
 * a switch to BAT on L9966 0 IO3, an NTC (10 kOhm, B 3435 K) on L9966 1 IO4, a pot on L9966 2 IO5.
 * The chips are not on the SPI wire unless a test puts one there. */
#include "spi_test.h"
#include "board.h"
#include "dev_l9966.h"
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
static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u };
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

/* L9966 0 on CS1 of the wire: one frame starts a single conversion, which ends 41.5 us later with an INT pulse of 16 us (14.3) */
static void start_a_conversion_on_chip_0(void)
{
    SpiWire_Frame f;
    uint16_t ins = L9966_INSTR(0u, 1u, 1u, L9966_REG_SC_CONF), d = (uint16_t)(L9966_SC_ADC_RUN | (1u << L9966_SC_MUX_SHIFT) | 1u);
    unsigned n = 0u, b;
    SpiWire_Attach(1u, Board_Chip(0u));
    SpiTest_RoutePins();
    for (b = 0u; b < 16u; b++) n += (ins >> b) & 1u;
    if (!(n & 1u)) ins |= 1u;                        /* PAR_MOSI_INSTR: odd parity */
    for (n = 0u, b = 0u; b < 15u; b++) n += (d >> b) & 1u;
    if (!(n & 1u)) d |= 0x8000u;                     /* PAR_MOSI_DATA */
    memset(&f, 0, sizeof f);
    f.cs = 1u; f.cpha = 1u; f.bits = 32u; f.csDriven = 1u; f.csIdleHigh = 1u; f.misoRouted = 1u;
    f.halfPeriodNs = 100u; f.leadNs = 300u; f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    f.mosi = ((uint32_t)ins << 16) | d;
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
}

static void an_int_pulse_shows_on_the_mcu_pin_while_it_lasts(void)
{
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
};

const Tlib_Suite Suite_Board = { "Board", setup, s_cases, TLIB_COUNT(s_cases) };
