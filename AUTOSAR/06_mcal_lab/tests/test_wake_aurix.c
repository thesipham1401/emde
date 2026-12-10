/* test_wake_aurix.c - step 14: sleep and wake reason (mcal BoardUp.c, BoardUp_Sleep and BoardUp_WakeReason) on the real board.
 * The bench is the one of test_boardup_aurix.c (a TCAN2451 and three L9966 on the SPI wire, the lab board's watchdog jumper OFF),
 * plus the partner ECU's TJA1463 on the CAN bus, and the application's loop of app/main.c: init, idle until the MCU is off or in
 * reset, reboot. A reboot loses the MCU registers, so each boot repeats the application's start-up (the drivers' RAM, the pins,
 * Spi_Init) and BoardUp_Init, as app/main.c and the application do.
 * Chip facts, each from TCAN2451-Q1 SLLSFO8C: SBC_MODE_SEL 00b = Sleep (9.1.6 Table 9-8, page 121); VCC1_CFG 10b = VCC1 off in Sleep
 * (9.1.7 Table 9-9, page 122); INT_1.CANINT_1 and LWU, INT_2.PWRON, all write-1-to-clear (9.1.64 and 9.1.65, pages 179 and 180); Sleep
 * by SPI needs the wake interrupts cleared (8.4.6, Note, page 112); a WUP is dominant, recessive, dominant, each phase of at least
 * tWK_FILTER (0.5 us min, 6.8 and 8.3.12.1, pages 21 and 52). */
#include "lab_test.h"
#include "spi_test.h"
#include "board.h"
#include "dev_tcan2451.h"
#include "dev_tja1463.h"
#include "BoardUp.h"
#include "Bench_Cfg.h"
#include <string.h>

#define US 1000ull
#define MS 1000000ull

static Vmcu_ChipBoard s_chips;
static Vmcu_SpiBench  s_bench;
static BoardUp_ConfigType s_cfg;

static void delay_us(uint32 us) { Vmcu_RunFor((uint64_t)us * US); }

static uint16_t chip_net_pin(uint8_t kind, uint8_t chip)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    for (n = 0u; n < cb->netCount; n++)
        if (cb->nets[n].kind == kind && (chip == 0xFFu || (cb->nets[n].chips & (1u << chip)) != 0u)) return cb->nets[n].pin;
    return VMCU_PIN_NONE;
}

/* the application's start-up: pins in their function, RST and SYNC outputs low, nINT an input, Spi_Init */
static void app_start(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n, r;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    for (r = 0u; r < 3u; r++) SpiTest_PinFunction(m->cs[cb->cs[r]], m->csAlt[cb->cs[r]]);
    SpiTest_PinInput(m->miso);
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
    s_chips.tcanWdJumper = 0u;     /* the chip's own watchdog runs, unless BoardUp switches it off */
    s_bench = Bench_Config;
    s_bench.chips = &s_chips;
    Vmcu_SetEventHook(NULL);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    DevTja_Init();                 /* the partner ECU joins the bus; it sends nothing until a case asks */
    for (i = 0u; i < 3u; i++) s_cfg.Rst[i] = (Dio_ChannelType)chip_net_pin(VMCU_NET_L9966_RST, i);
    s_cfg.Sync = (Dio_ChannelType)chip_net_pin(VMCU_NET_L9966_SYNC, 0u);
    s_cfg.TcanNint = (Dio_ChannelType)chip_net_pin(VMCU_NET_TCAN_NINT, 0xFFu);
    s_cfg.TcanChannel = SpiConf_SpiChannel_TcanFrame;
    s_cfg.TcanSeq = SpiConf_SpiSequence_TcanSeq;
    s_cfg.L9966Channel = SpiConf_SpiChannel_L9966Frame;
    s_cfg.PairSeq = SpiConf_SpiSequence_PairSeq;
    s_cfg.CSeq = SpiConf_SpiSequence_CSeq;
    for (i = 0u; i < 3u; i++) s_cfg.ChipAddr[i] = s_chips.ctrlCfgHigh[i] ? 1u : 0u;
    s_cfg.DelayUs = delay_us;
}

/* what the application does at every boot, up to BoardUp_Init */
static void boot_up(void)
{
    Port_Lab_Reset();
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
    Spi_Lab_Reset();
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
}

/* ---------------------------------------------------------------- the application's loop (as app/main.c, plus a time limit) */
#define MAX_BOOTS 4u
static unsigned s_boots;
static uint64_t s_limitNs;
static void   (*s_main)(unsigned boot);
static BoardUp_WakeReasonType s_reason[MAX_BOOTS + 1u];
static Std_ReturnType s_sleepResult;

static void app_loop(void (*main_fn)(unsigned boot))
{
    s_boots = 0u;
    s_limitNs = UINT64_MAX;
    s_main = main_fn;
    do {
        s_boots++;
        s_main(s_boots);
        while (Vmcu_Running() && Vmcu_Now() < s_limitNs) Vmcu_WaitForInterrupt();
    } while (Vmcu_Now() < s_limitNs && s_boots < MAX_BOOTS && Vmcu_Reboot());
}

/* boot 1: report the reason, sleep (with VCC1 off the MCU is powered off; the partner sends `pattern` as the board lives on);
 * boot 2: report the reason and stop the test's run */
static uint64_t s_dom1, s_rec, s_dom2;
static void sleep_then_wake(unsigned boot)
{
    boot_up();
    s_reason[boot] = BoardUp_WakeReason();
    if (boot == 1u) {
        s_sleepResult = BoardUp_Sleep();
        DevTja_SendPattern(s_dom1, s_rec, s_dom2, Vmcu_Now() + 10u * US);
    } else {
        s_limitNs = Vmcu_Now();
    }
}

static void a_good_pattern(void) { s_dom1 = TJA_WUP_DOM_NS; s_rec = TJA_WUP_REC_NS; s_dom2 = TJA_WUP_DOM_NS; }

/* ---------------------------------------------------------------- cases */
static void a_cold_start_reports_power_on(void)
{
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2) & TCAN_INT2_PWRON, TCAN_INT2_PWRON);   /* the chip set it at power-up */
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_POWER_ON);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void sleep_powers_the_mcu_off(void)
{
    uint8_t cfg1, sbc;
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    cfg1 = DevTcan_Reg(TCAN_REG_VREG_CONFIG1) & (uint8_t)~TCAN_VCC1_CFG_MASK;
    sbc = DevTcan_Reg(TCAN_REG_SBC_CONFIG) & (uint8_t)~TCAN_MODE_SEL_MASK;
    EXPECT_TRUE(cfg1 != 0u);                              /* reset values with other bits set, so that a bare write would show */
    EXPECT_TRUE(sbc != 0u);
    s_sleepResult = BoardUp_Sleep();                  /* on the lab board the call returns: the test code is not the MCU */
    (void)s_sleepResult;                              /* not checked: the MCU is off at the mode read-back, so it reads the MISO pull (DOWN reads 00b, Sleep, so E_OK; UP or none gives E_NOT_OK); on a real MCU the call never returns */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_VREG_CONFIG1) & (uint8_t)~TCAN_VCC1_CFG_MASK, cfg1);   /* read-modify-write: the other bits are kept */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SBC_CONFIG) & (uint8_t)~TCAN_MODE_SEL_MASK, sbc);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_VREG_CONFIG1) & TCAN_VCC1_CFG_MASK) >> 6, 2u);   /* 10b: VCC1 off in Sleep */
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_Running(), 0);
    EXPECT_EQ(DevTcan_Vcc1On(), 0);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
}

static void a_partner_wup_reboots_the_mcu_and_the_reason_is_can(void)
{
    a_good_pattern();
    app_loop(sleep_then_wake);
    EXPECT_EQ(s_boots, 2u);
    /* s_sleepResult is not checked: see sleep_powers_the_mcu_off */
    EXPECT_EQ(Vmcu_BootCount(), 2u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(s_reason[1], BOARDUP_WAKE_POWER_ON);    /* the cold start */
    EXPECT_EQ(s_reason[2], BOARDUP_WAKE_CAN);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
}

static void a_pattern_that_is_too_short_does_not_reboot(void)
{
    s_dom1 = 300u; s_rec = TJA_WUP_REC_NS; s_dom2 = TJA_WUP_DOM_NS;   /* the first phase is below tWK_FILTER (0.5 us): not a WUP */
    app_loop(sleep_then_wake);
    Vmcu_RunFor(5u * MS);
    EXPECT_EQ(s_boots, 1u);
    EXPECT_EQ(Vmcu_BootCount(), 1u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1) & TCAN_INT1_CANINT, 0u);
    EXPECT_EQ(Vmcu_Running(), 0);
}

/* a wake event arrives while Sleep is being requested: the chip keeps its mode, and BoardUp_Sleep says so */
static unsigned s_raised;
static void raise_lwu_once(const char *line)
{
    if (s_raised == 0u && strstr(line, "\"idx\":\"TCAN2451\"") != NULL && strstr(line, "\"nint\":1") != NULL) {
        s_raised = 1u;
        DevTcan_RaiseFlag(TCAN_REG_INT_1, TCAN_INT1_LWU);
    }
}

static void sleep_is_refused_while_a_flag_is_pending(void)
{
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);            /* PWRON is pending: clearing it makes nINT rise, the chip event the hook waits for before it raises LWU */
    s_raised = 0u;
    Vmcu_SetEventHook(raise_lwu_once);
    EXPECT_EQ(BoardUp_Sleep(), E_NOT_OK);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_raised, 1u);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
    EXPECT_EQ(Vmcu_Running(), 1);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_LOCAL);   /* the flag that kept the chip awake is the reason */
}

/* several reasons pending at once: CAN, then LOCAL, then POWER_ON (a wake is the most specific reason) */
static void the_wake_reason_priority_is_can_then_local_then_power_on(void)
{
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_OK);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_POWER_ON);   /* the cold start's flag, cleared */
    DevTcan_RaiseFlag(TCAN_REG_INT_1, TCAN_INT1_CANINT | TCAN_INT1_LWU);
    DevTcan_RaiseFlag(TCAN_REG_INT_2, TCAN_INT2_PWRON);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_CAN);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0u);               /* the losers were cleared with the winner */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2) & TCAN_INT2_PWRON, 0u);
    DevTcan_RaiseFlag(TCAN_REG_INT_1, TCAN_INT1_LWU);
    DevTcan_RaiseFlag(TCAN_REG_INT_2, TCAN_INT2_PWRON);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_LOCAL);
    DevTcan_RaiseFlag(TCAN_REG_INT_2, TCAN_INT2_PWRON);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_POWER_ON);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_NONE);
}

static void the_flags_are_clear_after_they_are_read(void)
{
    a_good_pattern();
    app_loop(sleep_then_wake);
    EXPECT_EQ(s_reason[2], BOARDUP_WAKE_CAN);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2) & TCAN_INT2_PWRON, 0u);
    EXPECT_EQ(DevTcan_Nint(), 1);                     /* nothing left to interrupt */
}

/* boot 1 never runs BoardUp_Init: the chip's watchdog (jumper off) resets the ECU through ESR0 at 600 ms; PWRON is cleared by hand
 * so that the only thing set at boot 2 is the watchdog's flag */
static unsigned s_wdSeen;
static void silent_first_boot(unsigned boot)
{
    if (boot == 1u) {
        Spi_DataBufferType w = ((Spi_DataBufferType)TCAN_REG_INT_2 << 9) | 0x100u | TCAN_INT2_PWRON, rx = 0u;
        Port_Lab_Reset(); Mcu_Lab_Reset(); Gpt_Lab_Reset(); Spi_Lab_Reset();
        app_start();
        (void)Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &w);
        (void)Spi_SyncTransmit(SpiConf_SpiSequence_TcanSeq);
        (void)Spi_ReadIB(SpiConf_SpiChannel_TcanFrame, &rx);
        return;
    }
    boot_up();
    s_wdSeen = DevTcan_Reg(TCAN_REG_INT_1) & TCAN_INT1_WD;   /* before WakeReason reads and clears it */
    s_reason[boot] = BoardUp_WakeReason();
    s_limitNs = Vmcu_Now();
}

static void an_esr0_watchdog_reset_reboots_and_does_not_report_can(void)
{
    s_wdSeen = 0u;
    app_loop(silent_first_boot);
    EXPECT_EQ(s_wdSeen, TCAN_INT1_WD);                /* the chip's watchdog did set its flag */
    EXPECT_EQ(s_boots, 2u);
    EXPECT_EQ(Vmcu_BootCount(), 2u);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
    EXPECT_EQ(s_reason[2], BOARDUP_WAKE_NONE);        /* a reset is not a wake: no CAN, no power-on */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0u);       /* the watchdog flag was read and cleared too */
}

static void the_second_wake_reason_after_a_reboot_is_none(void)
{
    a_good_pattern();
    app_loop(sleep_then_wake);
    EXPECT_EQ(s_reason[2], BOARDUP_WAKE_CAN);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_NONE);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_NONE);
}

static void sleep_and_wake_reason_are_refused_before_init(void)
{
    s_chips.cs[0] = VMCU_CS_NONE;                     /* no TCAN2451 on the wire: BoardUp_Init fails and leaves BoardUp not initialised */
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    app_start();
    EXPECT_EQ(BoardUp_Init(&s_cfg), E_NOT_OK);
    EXPECT_EQ(BoardUp_Sleep(), E_NOT_OK);
    EXPECT_EQ(BoardUp_WakeReason(), BOARDUP_WAKE_NONE);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(14, a_cold_start_reports_power_on),
    TLIB_CASE(14, sleep_powers_the_mcu_off),
    TLIB_CASE(14, a_partner_wup_reboots_the_mcu_and_the_reason_is_can),
    TLIB_CASE(14, a_pattern_that_is_too_short_does_not_reboot),
    TLIB_CASE(14, sleep_is_refused_while_a_flag_is_pending),
    TLIB_CASE(14, the_wake_reason_priority_is_can_then_local_then_power_on),
    TLIB_CASE(14, the_flags_are_clear_after_they_are_read),
    TLIB_CASE(14, an_esr0_watchdog_reset_reboots_and_does_not_report_can),
    TLIB_CASE(14, the_second_wake_reason_after_a_reboot_is_none),
    TLIB_CASE(14, sleep_and_wake_reason_are_refused_before_init),
};

const Tlib_Suite Suite_Wake = { "Wake", setup, s_cases, TLIB_COUNT(s_cases) };
