/* test_vmcu_aurix.c - step 0: the AURIX register model itself (no MCAL code involved) */
#include "tlib.h"
#include <string.h>

#define PIN_LED    VMCU_PIN_ID(0u, 5u)   /* P00.5 */
#define PIN_OD     VMCU_PIN_ID(0u, 6u)   /* P00.6 */
#define PIN_SWITCH VMCU_PIN_ID(0u, 7u)   /* P00.7 */

static const Vmcu_BoardItem s_board[] = {
    { PIN_LED,    VMCU_BOARD_LED,    1u, 0u, "LockLed" },
    { PIN_SWITCH, VMCU_BOARD_SWITCH, 0u, 0u, "DoorSwitch" },
};

static void setup(void)
{
    Vmcu_SetBoard(s_board, 2u);
    Vmcu_Reset();
}

static void set_pc(Vmcu_PortRegs *p, unsigned pin, uint32_t code)
{
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(pin)], PORT_IOCR_PC_MASK(pin), code << PORT_IOCR_PC_SHIFT(pin));
}

static void omr_sets_clears_and_toggles(void)
{
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PS(9u));
    EXPECT_EQ(P00->OUT, (1u << 5) | (1u << 9));
    VMCU_WRITE32(P00->OMR, PORT_OMR_PCL(9u));
    EXPECT_EQ(P00->OUT, 1u << 5);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PCL(5u) | PORT_OMR_PS(1u) | PORT_OMR_PCL(1u));
    EXPECT_EQ(P00->OUT, 1u << 1);
    EXPECT_EQ(VMCU_READ32(P00->OMR), 0u);
}

static void output_drives_pad_and_led(void)
{
    set_pc(P00, 5u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 0);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u));
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 1);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 1);
    EXPECT_EQ(VMCU_READ32(P00->IN) & (1u << 5), 1u << 5);
}

static void input_reads_pull_and_switch(void)
{
    set_pc(P00, 7u, PORT_PC_INPUT_PULLUP);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 1u);
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 0u);
    set_pc(P00, 8u, PORT_PC_INPUT_PULLDOWN);
    EXPECT_EQ(Vmcu_PinState(VMCU_PIN_ID(0u, 8u)), 0);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void floating_input_warns_once(void)
{
    (void)VMCU_READ32(P00->IN);   /* every P00 pin is an input with no pull after reset */
    EXPECT_EQ(Vmcu_PinState(PIN_SWITCH), -1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
    {
        uint32_t n = Vmcu_WarnCount();
        (void)VMCU_READ32(P00->IN);
        EXPECT_EQ(Vmcu_WarnCount(), n);
    }
}

static void open_drain_drives_low_or_releases(void)
{
    set_pc(P00, 6u, PORT_PC_OUTPUT | PORT_PC_OPENDRAIN);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(6u));
    EXPECT_EQ(Vmcu_PinState(PIN_OD), -1);   /* released, nothing pulls it */
}

static void contention_warns_and_output_wins(void)
{
    set_pc(P00, 7u, PORT_PC_OUTPUT);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(7u));
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ(Vmcu_PinLevel(PIN_SWITCH), 1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static void unsupported_pc_code_warns(void)
{
    set_pc(P00, 3u, 0x05u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

/* the test build's chip is the TC36x of aurix-1: P20 has no pin 4, P20.14 has only ALT1 and ALT3 */
static void a_pin_the_package_lacks_reads_0_and_ignores_writes(void)
{
    Vmcu_PinCfg c;
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 4u), &c), 0);
    EXPECT_EQ(VmcuF_PinByName("P20.4"), -1);
    EXPECT_EQ(VmcuF_PinByName("P20.3"), (int)VMCU_PIN_ID(20u, 3u));
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(P20->IOCR[1], 0u);                    /* the bits stay 0 */
    VMCU_WRITE32(P20->OMR, PORT_OMR_PS(4u) | PORT_OMR_PS(3u));
    EXPECT_EQ(P20->OUT, 1u << 3);
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                /* once per pin */
}

static void an_alt_the_pin_lacks_drives_nothing(void)
{
    Vmcu_PinCfg c;
    set_pc(P20, 14u, PORT_PC_OUTPUT | 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    EXPECT_EQ(c.mode, 5u);
    set_pc(P20, 14u, PORT_PC_OUTPUT | 3u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 1u);
    EXPECT_EQ(c.mode, 3u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

/* P12 and P32 are TC36x ports, P34 a TC33x (TQFP-144) port; the lab chip (a variant without a chip) has none */
static void the_ports_follow_the_chip(void)
{
    const char *chip = Vmcu_AurixChipPins.name;
    int tc36x = strcmp(chip, "tc36x") == 0, tc33x = strcmp(chip, "tc33x") == 0;
    EXPECT_EQ(VmcuF_PinByName("P12.0") >= 0, tc36x);
    EXPECT_EQ(VmcuF_PinByName("P32.4") >= 0, tc36x);
    EXPECT_EQ(VmcuF_PinByName("P34.1") >= 0, tc33x);
    EXPECT_EQ(VmcuF_PinByName("P34.0"), -1);              /* TQFP-144 P34 has pins 1 and 2 only */
    EXPECT_TRUE(Vmcu_AurixPort(34u) == P34);
    VMCU_WRITE32(P34->OMR, PORT_OMR_PS(1u) | PORT_OMR_PS(0u));
    EXPECT_EQ(P34->OUT, tc33x ? 1u << 1 : 0u);           /* a pin the chip lacks keeps 0 */
    VMCU_WRITE32(P12->OMR, PORT_OMR_PS(1u));
    EXPECT_EQ(P12->OUT, tc36x ? 1u << 1 : 0u);
}

/* P20.2 (TESTMODE) has no O0 row in either data sheet: an output mode drives nothing, the input still works */
static void an_input_only_pin_drives_nothing(void)
{
    Vmcu_PinCfg c;
    if (strcmp(Vmcu_AurixChipPins.name, "lab") == 0) return;   /* the lab chip has no input-only pins */
    set_pc(P20, 2u, PORT_PC_INPUT_PULLUP);
    EXPECT_EQ((VMCU_READ32(P20->IN) >> 2) & 1u, 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    set_pc(P20, 2u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "P20.2 is input-only on this chip (no O0 in the data sheet)") != NULL);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 2u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    set_pc(P20, 2u, PORT_PC_OUTPUT | 1u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 2u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                        /* once per pin */
}

static void read_only_writes_are_ignored(void)
{
    VMCU_WRITE32(P00->IN, 0xFFFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(STM0->TIM0, 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);
}

static void unknown_address_warns(void)
{
    static volatile uint32_t notARegister;
    (void)VMCU_READ32(notARegister);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void each_access_costs_10ns(void)
{
    uint64_t t0 = Vmcu_Now();
    (void)VMCU_READ32(STM0->TIM0);
    (void)VMCU_READ32(STM0->TIM0);
    EXPECT_EQ(Vmcu_Now() - t0, 2u * VMCU_ACCESS_NS);
}

static void reset_clock_is_backup_100mhz(void)
{
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(SCU->OSCCON, 20u);
}

static void stm_counts_at_timer_clock(void)
{
    Vmcu_RunFor(1000u);   /* 1 us at 100 MHz = 100 ticks */
    EXPECT_NEAR(VMCU_READ32(STM0->TIM0), 101u, 1u);
}

static void pll_locks_after_50us(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON1, 1u << SCU_SYSPLLCON1_K2DIV_SHIFT);
    VMCU_WRITE32(SCU->SYSPLLCON0, (29u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 600 MHz */
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, 0u);
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, SCU_SYSPLLSTAT_PLOCK);
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (3u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 300000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pll_out_of_range_never_locks(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON0, (9u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 200 MHz */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK, 0u);
}

static void selecting_unlocked_pll_warns(void)
{
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (1u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static uint64_t s_isrAt;
static int s_isrCount;
static void stm_isr(void)
{
    s_isrAt = Vmcu_Now();
    s_isrCount++;
    VMCU_WRITE32(STM0->ISCR, STM_ISCR_CMPIRR(0u));
}

static void stm_compare_interrupt_at_exact_time(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE);
    VMCU_WRITE32(STM0->CMP[0], 1000u);                /* tick 1000 at 100 MHz = 10 us */
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(20000u);
    EXPECT_EQ(s_isrCount, 1);
    EXPECT_EQ(s_isrAt, 10000u);                       /* tick 1000 = exactly 10 us */
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), 0u);
}

static void stm_match_without_sre_only_sets_flag(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(STM0->CMP[0], 100u);
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(5000u);
    EXPECT_EQ(s_isrCount, 0);
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), STM_ICR_CMPIR(0u));
}

static void wrong_cmcon_warns(void)
{
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));   /* CMCON is 0 after reset: MSIZE0 = 0 */
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

/* the runner clears the SPI bench before every case: these two cases run back to back */
static void a_case_may_register_a_spi_bench(void)
{
    static Vmcu_SpiBench bench;
    Vmcu_SetSpiBench(&bench);
    EXPECT_TRUE(Vmcu_GetSpiBench() == &bench);
}

static void the_next_case_does_not_inherit_the_bench(void)
{
    EXPECT_TRUE(Vmcu_GetSpiBench() == NULL);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, a_case_may_register_a_spi_bench),
    TLIB_CASE(0, the_next_case_does_not_inherit_the_bench),
    TLIB_CASE(0, omr_sets_clears_and_toggles),
    TLIB_CASE(0, output_drives_pad_and_led),
    TLIB_CASE(0, input_reads_pull_and_switch),
    TLIB_CASE(0, floating_input_warns_once),
    TLIB_CASE(0, open_drain_drives_low_or_releases),
    TLIB_CASE(0, contention_warns_and_output_wins),
    TLIB_CASE(0, unsupported_pc_code_warns),
    TLIB_CASE(0, a_pin_the_package_lacks_reads_0_and_ignores_writes),
    TLIB_CASE(0, an_alt_the_pin_lacks_drives_nothing),
    TLIB_CASE(0, the_ports_follow_the_chip),
    TLIB_CASE(0, an_input_only_pin_drives_nothing),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, unknown_address_warns),
    TLIB_CASE(0, each_access_costs_10ns),
    TLIB_CASE(0, reset_clock_is_backup_100mhz),
    TLIB_CASE(0, stm_counts_at_timer_clock),
    TLIB_CASE(0, pll_locks_after_50us),
    TLIB_CASE(0, pll_out_of_range_never_locks),
    TLIB_CASE(0, selecting_unlocked_pll_warns),
    TLIB_CASE(0, stm_compare_interrupt_at_exact_time),
    TLIB_CASE(0, stm_match_without_sre_only_sets_flag),
    TLIB_CASE(0, wrong_cmcon_warns),
};

const Tlib_Suite Suite_Vmcu = { "Vmcu", setup, s_cases, TLIB_COUNT(s_cases) };
