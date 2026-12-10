/* test_boardup_aurix.c - step 13: the board bring-up (mcal BoardUp.c) on the real board: a TCAN2451 and three L9966 on the SPI
 * wire, their RST, SYNC and nINT lines on Dio pins, three kinds of sensor on the L9966 IO pins. These cases run with the
 * lab board's watchdog jumper OFF (the bench copies Bench_Config.chips with tcanWdJumper = 0), so BoardUp must switch the
 * TCAN2451 watchdog off itself or the chip resets the ECU at 600 ms.
 * The application's part is done here with raw pin writes (Port's job: RST and SYNC outputs low, nINT an input, the SPI
 * pins in their function), so that the cases depend on Dio, Spi and BoardUp only. DelayUs is Vmcu_RunFor.
 * Chip facts, each from its data sheet: TCAN2451-Q1 SLLSFO8C 9.1.13 (watchdog off by WD_CONFIG = 00b, Standby only), 8.3.8
 * (nINT low while an unmasked flag is set, flags are write-1-to-clear), 8.3.13.8 (initial long window 600 ms); L9966 DS12459
 * Rev 10 5.6 and 16.17 (PB = 160 us after RST rises), 8.1 and 8.2 (ADC1 12 bits over 5 V; ADC2 = 2048 x R / RRx), 16.5
 * (digital input comparators). */
#include "lab_test.h"
#include "spi_test.h"
#include "board.h"
#include "dev_l9966.h"
#include "dev_tcan2451.h"
#include "BoardUp.h"
#include "Bench_Cfg.h"
#include <math.h>
#include <string.h>

#define US 1000ull
#define MS 1000000ull

static Vmcu_ChipBoard s_chips;
static Vmcu_SpiBench  s_bench;
static BoardUp_ConfigType s_cfg;
static uint32_t s_delayPercent, s_delayCalls, s_delayRequestedUs;
static uint8_t  s_modeAtFirstDelay[3];

/* the application's timer: waits what was asked, scaled by s_delayPercent (0 = never waits: a missing PB wait) */
static void delay_us(uint32 us)
{
    uint8_t i;
    if (s_delayCalls++ == 0u)
        for (i = 0u; i < 3u; i++) s_modeAtFirstDelay[i] = DevL9966_Mode(i);
    s_delayRequestedUs += us;
    Vmcu_RunFor((uint64_t)us * US * s_delayPercent / 100u);
}

/* the pin of the net of the given kind that holds chip (any chip for kinds without one) */
static uint16_t chip_net_pin(uint8_t kind, uint8_t chip)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    for (n = 0u; n < cb->netCount; n++)
        if (cb->nets[n].kind == kind && (chip == 0xFFu || (cb->nets[n].chips & (1u << chip)) != 0u)) return cb->nets[n].pin;
    return VMCU_PIN_NONE;
}
static uint16_t rst_pin(uint8_t chip) { return chip_net_pin(VMCU_NET_L9966_RST, chip); }
static uint16_t sync_pin(void) { return chip_net_pin(VMCU_NET_L9966_SYNC, 0u); }
static uint16_t nint_pin(void) { return chip_net_pin(VMCU_NET_TCAN_NINT, 0xFFu); }
/* aurix-1 and aurix-2 carry a switch, an NTC and a pot; a test or seed board may carry other kinds, or fewer */
static boolean shipped_board(void) { return (boolean)(strcmp(Bench_Config.name, "aurix-1") == 0 || strcmp(Bench_Config.name, "aurix-2") == 0); }
static boolean dio_channel_exists(Dio_ChannelType ch)
{
    uint16_t i;
    for (i = 0u; i < Dio_ConfiguredChannelCount; i++) if (Dio_ConfiguredChannels[i] == ch) return TRUE;
    return FALSE;
}

static void route_spi_pins(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t r;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    for (r = 0u; r < 3u; r++) SpiTest_PinFunction(m->cs[cb->cs[r]], m->csAlt[cb->cs[r]]);
    SpiTest_PinInput(m->miso);
}

/* the application's start-up before BoardUp: pins in their function, RST and SYNC outputs low, nINT an input, Spi_Init */
static void app_start(void)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    route_spi_pins();
    for (n = 0u; n < cb->netCount; n++) {
        if (cb->nets[n].kind == VMCU_NET_L9966_RST || cb->nets[n].kind == VMCU_NET_L9966_SYNC) SpiTest_PinGpioOut(cb->nets[n].pin, 0);
        else if (cb->nets[n].kind == VMCU_NET_TCAN_NINT) SpiTest_PinInput(cb->nets[n].pin);
    }
    Spi_Init(&Spi_Config);
}

static void setup(void)
{
    uint8_t i;
    Lab_Fresh();
    s_chips = *Bench_Config.chips;
    s_chips.tcanWdJumper = 0u;     /* the chip's own watchdog runs: BoardUp must deal with it */
    s_bench = Bench_Config;
    s_bench.chips = &s_chips;
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    s_delayPercent = 100u;
    s_delayCalls = s_delayRequestedUs = 0u;
    for (i = 0u; i < 3u; i++) s_cfg.Rst[i] = (Dio_ChannelType)rst_pin(i);   /* a Dio channel is its pin ID (the fixture holds one per net) */
    s_cfg.Sync = (Dio_ChannelType)sync_pin();
    s_cfg.TcanNint = (Dio_ChannelType)nint_pin();
    s_cfg.TcanChannel = SpiConf_SpiChannel_TcanFrame;
    s_cfg.TcanSeq = SpiConf_SpiSequence_TcanSeq;
    s_cfg.L9966Channel = SpiConf_SpiChannel_L9966Frame;
    s_cfg.PairSeq = SpiConf_SpiSequence_PairSeq;
    s_cfg.CSeq = SpiConf_SpiSequence_CSeq;
    for (i = 0u; i < 3u; i++) s_cfg.ChipAddr[i] = s_chips.ctrlCfgHigh[i] ? 1u : 0u;
    s_cfg.DelayUs = delay_us;
    for (i = 0u; i < 3u; i++) s_modeAtFirstDelay[i] = 0xFFu;
}

/* the app's start-up and a successful BoardUp_Init */
static void up(void)
{
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
}

static void the_fixture_fits_the_board(void)
{
    uint8_t i;
    EXPECT_EQ(s_chips.tcanWdJumper, 0u);
    for (i = 0u; i < 3u; i++) EXPECT_TRUE(dio_channel_exists(s_cfg.Rst[i]));
    EXPECT_TRUE(dio_channel_exists(s_cfg.Sync));
    EXPECT_TRUE(dio_channel_exists(s_cfg.TcanNint));
    EXPECT_EQ(Spi_Config.Devices[SpiConf_SpiExternalDevice_Tcan].CsId, s_chips.cs[0]);
    EXPECT_EQ(Spi_Config.Devices[SpiConf_SpiExternalDevice_L9966Pair].CsId, s_chips.cs[1]);
    EXPECT_EQ(Spi_Config.Devices[SpiConf_SpiExternalDevice_L9966C].CsId, s_chips.cs[2]);
    EXPECT_TRUE(!shipped_board() || s_chips.sensorCount >= 3u);
}

static void rst_is_released_and_the_chips_reach_normal(void)
{
    uint8_t i;
    app_start();
    for (i = 0u; i < 3u; i++) EXPECT_EQ(DevL9966_Mode(i), L9966_MODE_WAKE);   /* held in reset by the board's pull-down and Port */
    EXPECT_EQ(Vmcu_PinState(rst_pin(0u)), 0);
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    EXPECT_EQ(Vmcu_PinState(rst_pin(0u)), 1);
    for (i = 0u; i < 3u; i++) EXPECT_EQ(DevL9966_Mode(i), L9966_MODE_NORMAL);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_NO_DET();
}

/* the first wait starts with RST already released (the chips in INIT), lasts at least PB = 160 us and ends in NORMAL */
static void the_pb_time_is_waited_before_the_first_frame(void)
{
    uint8_t i;
    up();
    EXPECT_TRUE(s_delayCalls >= 1u);
    for (i = 0u; i < 3u; i++) EXPECT_EQ(s_modeAtFirstDelay[i], L9966_MODE_INIT);
    EXPECT_TRUE(s_delayRequestedUs >= 160u);
}

static void sync_is_driven_high_once_the_chips_are_up(void)
{
    app_start();
    EXPECT_EQ(Vmcu_PinState(sync_pin()), 0);
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    EXPECT_EQ(Vmcu_PinState(sync_pin()), 1);
    EXPECT_EQ(Dio_ReadChannel(s_cfg.Sync), STD_HIGH);
}

/* a wait that does not wait leaves the L9966 in INIT, where SPI is not processed: BoardUp_Init sees no answer */
static void a_missing_pb_wait_is_caught(void)
{
    s_delayPercent = 0u;
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_NOT_OK);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);
    EXPECT_EQ(Vmcu_PinState(sync_pin()), 0);   /* SYNC is not driven on a failed bring-up */
}

static void a_pb_wait_that_is_too_short_is_caught(void)
{
    s_delayPercent = 50u;   /* the timer waits half of what it is asked: 100 us < 160 us */
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_NOT_OK);
}

static void the_watchdog_is_off_and_the_ecu_is_not_reset_for_a_second(void)
{
    up();
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1) >> TCAN_WD_CONFIG_SHIFT, 0u);   /* WD_CONFIG = 00b: disabled */
    Vmcu_RunFor(1000u * MS);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(DevTcan_Nrst(), 1);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1) & TCAN_INT1_WD, 0u);                  /* no watchdog failure flag */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

/* the control: the same bench without BoardUp resets the ECU at the end of the initial long window (600 ms) */
static void without_boardup_the_chip_resets_the_ecu(void)
{
    app_start();
    Vmcu_RunFor(500u * MS);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(200u * MS);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
}

/* PWRON is set at power-up and enabled: nINT is low; Poll reads and clears it */
static void nint_is_handled_and_the_flags_are_cleared(void)
{
    BoardUp_TcanFlagsType f;
    up();
    EXPECT_EQ(Dio_ReadChannel(s_cfg.TcanNint), STD_LOW);
    EXPECT_EQ(BoardUp_Poll(&f), E_OK);
    EXPECT_EQ(f.Int2 & TCAN_INT2_PWRON, TCAN_INT2_PWRON);
    EXPECT_EQ(f.Int1, 0u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2), 0u);
    EXPECT_EQ(Dio_ReadChannel(s_cfg.TcanNint), STD_HIGH);
    EXPECT_EQ(BoardUp_Poll(&f), E_OK);   /* nothing pending: no flags, and no SPI traffic */
    EXPECT_EQ(f.Int1 | f.Int2 | f.Int3, 0u);
}

/* a 24-bit frame to a TCAN2451 in the 16-bit mode sets SPIERR, an enabled flag: a second interrupt for Poll */
static void a_later_interrupt_is_served_too(void)
{
    BoardUp_TcanFlagsType f;
    Spi_DataBufferType w = 0u;
    up();
    EXPECT_EQ(BoardUp_Poll(&f), E_OK);   /* PWRON */
    EXPECT_EQ(Dio_ReadChannel(s_cfg.TcanNint), STD_HIGH);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_TcanWide, &w), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_TcanWideSeq), E_OK);
    Vmcu_RunFor(5u * US);
    EXPECT_EQ(Dio_ReadChannel(s_cfg.TcanNint), STD_LOW);
    EXPECT_EQ(BoardUp_Poll(&f), E_OK);
    EXPECT_EQ(f.Int3 & TCAN_INT3_SPIERR, TCAN_INT3_SPIERR);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_SPIERR, 0u);
    EXPECT_EQ(Dio_ReadChannel(s_cfg.TcanNint), STD_HIGH);
    EXPECT_EQ(f.Int2, 0u);
}

/* ---------------------------------------------------------------- the sensors */
static const Vmcu_BoardSensor *sensor_of(uint8_t kind, uint8_t nth)
{
    uint8_t i;
    for (i = 0u; i < s_chips.sensorCount; i++)
        if (s_chips.sensors[i].kind == kind && nth-- == 0u) return &s_chips.sensors[i];
    return NULL;
}

static void a_switch_reads_closed_and_open(void)
{
    uint8_t n, i;
    uint32_t warnsAfterSetup;
    boolean closed = FALSE;
    up();
    EXPECT_TRUE(!shipped_board() || sensor_of(VMCU_SENSOR_SWITCH, 0u) != NULL);
    /* the first pass sets up every switch input (the L9966 reports a wired pin that floats once) */
    for (n = 0u; sensor_of(VMCU_SENSOR_SWITCH, n) != NULL; n++) {
        const Vmcu_BoardSensor *s = sensor_of(VMCU_SENSOR_SWITCH, n);
        EXPECT_EQ(BoardUp_ReadSwitch(s->chip, s->io, s->arg != 0u, &closed), E_OK);
    }
    warnsAfterSetup = Vmcu_WarnCount();
    for (n = 0u; sensor_of(VMCU_SENSOR_SWITCH, n) != NULL; n++) {
        const Vmcu_BoardSensor *s = sensor_of(VMCU_SENSOR_SWITCH, n);
        for (i = 0u; i < 4u; i++) {
            int32_t want = (i & 1u) ? 0 : 1;   /* closed, open, closed, open (Board_SetSensor changes are seen) */
            EXPECT_EQ(Board_SetSensor(s->name, want), 1);
            EXPECT_EQ(BoardUp_ReadSwitch(s->chip, s->io, s->arg != 0u, &closed), E_OK);
            EXPECT_EQ(closed, (boolean)want);
        }
    }
    EXPECT_EQ(Vmcu_WarnCount(), warnsAfterSetup);
}

static void an_ntc_reads_its_resistance(void)
{
    static const int32_t temps[] = { -40, 0, 25, 60, 100, 150 };
    uint8_t n;
    unsigned t;
    uint32_t ohm = 0u;
    up();
    EXPECT_TRUE(!shipped_board() || sensor_of(VMCU_SENSOR_NTC, 0u) != NULL);
    for (n = 0u; sensor_of(VMCU_SENSOR_NTC, n) != NULL; n++) {
        const Vmcu_BoardSensor *s = sensor_of(VMCU_SENSOR_NTC, n);
        for (t = 0u; t < 1u + sizeof temps / sizeof temps[0]; t++) {
            int32_t c = t == 0u ? s->value : temps[t - 1u];
            /* the model's R = r25 x exp(beta x (1 / T - 1 / 298.15 K)) in whole ohms; the ADC2 range is 50 ohm to 400 kohm */
            double r = (double)s->r25Ohm * exp((double)s->betaK * (1.0 / ((double)c + 273.15) - 1.0 / 298.15)) + 0.5;
            uint32_t want = (uint32_t)r, tol = want < 3700u ? 2u : want < 70000u ? 6u : 26u;   /* one ADC code of the RRx used */
            if (want < 50u || want > 400000u) continue;
            EXPECT_EQ(Board_SetSensor(s->name, c), 1);
            EXPECT_EQ(BoardUp_ReadNtc(s->chip, s->io, &ohm), E_OK);
            EXPECT_NEAR(ohm, want, tol);
        }
    }
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_pot_reads_its_voltage(void)
{
    static const int32_t mv[] = { 0, 1, 1234, 2500, 4999, 5000 };
    uint8_t n;
    unsigned t;
    uint16_t got = 0u;
    up();
    EXPECT_TRUE(!shipped_board() || sensor_of(VMCU_SENSOR_POT, 0u) != NULL);
    for (n = 0u; sensor_of(VMCU_SENSOR_POT, n) != NULL; n++) {
        const Vmcu_BoardSensor *s = sensor_of(VMCU_SENSOR_POT, n);
        EXPECT_EQ(BoardUp_ReadPot(s->chip, s->io, &got), E_OK);   /* the value at reset */
        EXPECT_NEAR(got, s->value, 2);
        for (t = 0u; t < sizeof mv / sizeof mv[0]; t++) {
            EXPECT_EQ(Board_SetSensor(s->name, mv[t]), 1);
            EXPECT_EQ(BoardUp_ReadPot(s->chip, s->io, &got), E_OK);
            EXPECT_NEAR(got, mv[t], 2);
        }
    }
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

/* ---------------------------------------------------------------- refusals */
static void calls_are_refused_before_init_and_with_bad_arguments(void)
{
    BoardUp_TcanFlagsType f;
    boolean closed;
    uint16_t mv;
    uint32_t ohm;
    BoardUp_ConfigType noDelay;
    EXPECT_EQ(BoardUp_Poll(&f), E_NOT_OK);   /* not initialised */
    EXPECT_EQ(BoardUp_ReadSwitch(0u, 1u, TRUE, &closed), E_NOT_OK);
    EXPECT_EQ(BoardUp_ReadPot(0u, 1u, &mv), E_NOT_OK);
    EXPECT_EQ(BoardUp_ReadNtc(0u, 1u, &ohm), E_NOT_OK);
    app_start();
    EXPECT_EQ(BoardUp_Init(NULL_PTR), E_NOT_OK);
    noDelay = s_cfg;
    noDelay.DelayUs = NULL_PTR;
    EXPECT_EQ(BoardUp_Init(&noDelay), E_NOT_OK);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_WAKE);   /* nothing was touched */
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    EXPECT_EQ(BoardUp_Poll(NULL_PTR), E_NOT_OK);
    EXPECT_EQ(BoardUp_ReadSwitch(3u, 1u, TRUE, &closed), E_NOT_OK);   /* chips 0..2 */
    EXPECT_EQ(BoardUp_ReadSwitch(0u, 0u, TRUE, &closed), E_NOT_OK);   /* IO 1..15 */
    EXPECT_EQ(BoardUp_ReadSwitch(0u, 1u, TRUE, NULL_PTR), E_NOT_OK);
    EXPECT_EQ(BoardUp_ReadPot(0u, 13u, &mv), E_NOT_OK);               /* ADC1 at 5 V and ADC2: IO 1..12 */
    EXPECT_EQ(BoardUp_ReadNtc(0u, 13u, &ohm), E_NOT_OK);
    EXPECT_EQ(BoardUp_ReadNtc(0u, 1u, NULL_PTR), E_NOT_OK);
}

/* a board whose TCAN2451 is not on the wire: the DEVICE_ID check fails and BoardUp leaves the L9966 alone */
static void a_missing_tcan_is_caught(void)
{
    s_chips.cs[0] = VMCU_CS_NONE;
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_NOT_OK);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_WAKE);
    EXPECT_EQ(Vmcu_PinState(rst_pin(0u)), 0);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(13, the_fixture_fits_the_board),
    TLIB_CASE(13, rst_is_released_and_the_chips_reach_normal),
    TLIB_CASE(13, the_pb_time_is_waited_before_the_first_frame),
    TLIB_CASE(13, sync_is_driven_high_once_the_chips_are_up),
    TLIB_CASE(13, a_missing_pb_wait_is_caught),
    TLIB_CASE(13, a_pb_wait_that_is_too_short_is_caught),
    TLIB_CASE(13, the_watchdog_is_off_and_the_ecu_is_not_reset_for_a_second),
    TLIB_CASE(13, without_boardup_the_chip_resets_the_ecu),
    TLIB_CASE(13, nint_is_handled_and_the_flags_are_cleared),
    TLIB_CASE(13, a_later_interrupt_is_served_too),
    TLIB_CASE(13, a_switch_reads_closed_and_open),
    TLIB_CASE(13, an_ntc_reads_its_resistance),
    TLIB_CASE(13, a_pot_reads_its_voltage),
    TLIB_CASE(13, calls_are_refused_before_init_and_with_bad_arguments),
    TLIB_CASE(13, a_missing_tcan_is_caught),
};

const Tlib_Suite Suite_BoardUp = { "BoardUp", setup, s_cases, TLIB_COUNT(s_cases) };
