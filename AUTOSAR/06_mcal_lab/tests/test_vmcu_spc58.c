/* test_vmcu_spc58.c - step 0: the SPC58 register model itself (no MCAL code involved) */
#include "tlib.h"
#include <string.h>

#define PIN_LED    VMCU_PIN_ID(0u, 5u)   /* PA5 */
#define PIN_OD     VMCU_PIN_ID(0u, 6u)   /* PA6 */
#define PIN_SWITCH VMCU_PIN_ID(0u, 7u)   /* PA7 */

static const Vmcu_BoardItem s_board[] = {
    { PIN_LED,    VMCU_BOARD_LED,    1u, 0u, "LockLed" },
    { PIN_SWITCH, VMCU_BOARD_SWITCH, 0u, 0u, "DoorSwitch" },
};

static void setup(void)
{
    Vmcu_SetBoard(s_board, 2u);
    Vmcu_Reset();
}

static void gpdo_drives_output_and_led(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_LED], SIUL2_MSCR_OBE);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 0);
    VMCU_WRITE8(SIUL2->GPDO[PIN_LED], 1u);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 1);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 1);
}

static void gpdi_needs_ibe(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 0u);   /* pad is high, but the input buffer is off */
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_IBE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 1u);
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pull_down_reads_low(void)
{
    VMCU_WRITE32(SIUL2->MSCR[8], SIUL2_MSCR_IBE | SIUL2_MSCR_PUE);
    EXPECT_EQ(Vmcu_PinState(8u), 0);
}

static void floating_switch_pin_warns_once(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_IBE);
    (void)VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]);
    (void)VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void open_drain_drives_low_or_releases(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_OD], SIUL2_MSCR_OBE | SIUL2_MSCR_ODE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 0);
    VMCU_WRITE8(SIUL2->GPDO[PIN_OD], 1u);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 1);   /* released, the pull-up wins */
}

static void alternate_function_ignores_gpdo(void)
{
    VMCU_WRITE32(SIUL2->MSCR[17], SIUL2_MSCR_OBE | 1u);
    VMCU_WRITE8(SIUL2->GPDO[17], 1u);
    EXPECT_EQ(Vmcu_PinState(17u), 0);
}

static void read_only_writes_are_ignored(void)
{
    VMCU_WRITE8(SIUL2->GPDI[3], 1u);
    VMCU_WRITE32(PIT->CH[0].CVAL, 5u);
    VMCU_WRITE32(PLLDIG->PLL0SR, PLLDIG_PLL0SR_LOCK);
    EXPECT_EQ(Vmcu_WarnCount(), 3u);
    EXPECT_EQ(PLLDIG->PLL0SR, 0u);
}

static void reset_clock_is_irc_16mhz(void)
{
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 16000000u);
    EXPECT_EQ(PIT->MCR, PIT_MCR_MDIS);
}

static void pll_locks_after_50us(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));   /* VCO 640 MHz, PHI 160 MHz */
    EXPECT_EQ(VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK, 0u);
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    EXPECT_EQ(VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK, PLLDIG_PLL0SR_LOCK);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pll_out_of_range_never_locks(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (10u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));   /* VCO 400 MHz */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK, 0u);
}

static void mode_change(uint32_t key1, uint32_t key2)
{
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | key1);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | key2);
}

static void mode_change_switches_to_pll(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | (3u << MC_CGM_DC_DIV_SHIFT));
    EXPECT_EQ(Vmcu_TimerClockHz(), 4000000u);
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_INVKEY);
    EXPECT_EQ(VMCU_READ32(MC_ME->GS) & MC_ME_GS_S_MTRANS, MC_ME_GS_S_MTRANS);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(VMCU_READ32(MC_ME->GS) & (MC_ME_GS_S_MTRANS | MC_ME_GS_S_SYSCLK_MASK), MC_ME_SYSCLK_PLL_PHI);
    EXPECT_EQ(Vmcu_SysClockHz(), 160000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 40000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void wrong_key_changes_nothing(void)
{
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_KEY);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(MC_ME->GS & MC_ME_GS_S_MTRANS, 0u);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
}

static void pll_selected_unlocked_stays_on_irc(void)
{
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_INVKEY);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static uint64_t s_isrAt[4];
static int s_isrCount;
static void pit0_isr(void)
{
    if (s_isrCount < 4) s_isrAt[s_isrCount] = Vmcu_Now();
    s_isrCount++;
    VMCU_WRITE32(PIT->CH[0].TFLG, PIT_TFLG_TIF);
}

static void pit_start(uint32_t ldval)
{
    VMCU_WRITE32(PIT->MCR, 0u);
    VMCU_WRITE32(INTC->PSR[0], 1u);
    VMCU_WRITE32(PIT->CH[0].LDVAL, ldval);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);   /* 4th access: t = 40 ns */
}

static void pit_period_is_ldval_plus_one_and_reloads(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_PIT_CH0, pit0_isr);
    pit_start(159u);                       /* 160 ticks at 16 MHz = 10 us */
    Vmcu_RunFor(25000u);
    EXPECT_EQ(s_isrCount, 2);
    EXPECT_EQ(s_isrAt[0], 10000u);         /* started at t = 40 ns, inside tick 0 (ticks are 62.5 ns) */
    EXPECT_EQ(s_isrAt[1], 20000u);
    EXPECT_EQ(PIT->CH[0].TFLG, 0u);
}

static void pit_cval_counts_down(void)
{
    pit_start(1599u);                      /* 100 us */
    Vmcu_RunFor(10000u - 50u);             /* the CVAL read below lands at t = 40 + 10000 ns */
    EXPECT_EQ(VMCU_READ32(PIT->CH[0].CVAL), 1599u - 160u);
}

static void pit_needs_intc_priority(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_PIT_CH0, pit0_isr);
    VMCU_WRITE32(PIT->MCR, 0u);
    VMCU_WRITE32(PIT->CH[0].LDVAL, 15u);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);
    Vmcu_RunFor(5000u);
    EXPECT_EQ(s_isrCount, 0);
    EXPECT_EQ(PIT->CH[0].TFLG, PIT_TFLG_TIF);
}

static void pit_stays_off_while_mdis(void)
{
    VMCU_WRITE32(PIT->CH[0].LDVAL, 15u);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN);
    Vmcu_RunFor(5000u);
    EXPECT_EQ(PIT->CH[0].TFLG, 0u);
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

/* M3a: SPC58 has no priorities: pending interrupts run in source order, and the irq event says prio 0 */
static int s_order[4], s_orderN;
static char s_irqEvents[512];
static void note_ch0(void) { s_order[s_orderN++] = 0; }
static void note_ch1(void) { s_order[s_orderN++] = 1; }
static void note_ch3(void) { s_order[s_orderN++] = 3; }
static void keep_irq_events(const char *line)
{
    if (strstr(line, "\"type\":\"irq\"") != NULL && strlen(s_irqEvents) + strlen(line) + 1u < sizeof s_irqEvents) strcat(s_irqEvents, line);
}

static void pending_interrupts_run_in_source_order(void)
{
    s_orderN = 0;
    s_irqEvents[0] = '\0';
    Irq_Install(IRQ_PIT_CH0, note_ch0);
    Irq_Install(IRQ_PIT_CH1, note_ch1);
    Irq_Install(IRQ_PIT_CH3, note_ch3);
    Vmcu_SetEventHook(keep_irq_events);
    Vmcu_RequestIrq(IRQ_PIT_CH3);
    Vmcu_RequestIrq(IRQ_PIT_CH1);
    Vmcu_RequestIrq(IRQ_PIT_CH0);
    Vmcu_RunFor(1000u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(s_orderN, 3);
    EXPECT_EQ(s_order[0], 0);
    EXPECT_EQ(s_order[1], 1);
    EXPECT_EQ(s_order[2], 3);
    EXPECT_TRUE(strstr(s_irqEvents, "\"source\":3,\"prio\":0}") != NULL);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, a_case_may_register_a_spi_bench),
    TLIB_CASE(0, the_next_case_does_not_inherit_the_bench),
    TLIB_CASE(0, gpdo_drives_output_and_led),
    TLIB_CASE(0, gpdi_needs_ibe),
    TLIB_CASE(0, pull_down_reads_low),
    TLIB_CASE(0, floating_switch_pin_warns_once),
    TLIB_CASE(0, open_drain_drives_low_or_releases),
    TLIB_CASE(0, alternate_function_ignores_gpdo),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, reset_clock_is_irc_16mhz),
    TLIB_CASE(0, pll_locks_after_50us),
    TLIB_CASE(0, pll_out_of_range_never_locks),
    TLIB_CASE(0, mode_change_switches_to_pll),
    TLIB_CASE(0, wrong_key_changes_nothing),
    TLIB_CASE(0, pll_selected_unlocked_stays_on_irc),
    TLIB_CASE(0, pit_period_is_ldval_plus_one_and_reloads),
    TLIB_CASE(0, pit_cval_counts_down),
    TLIB_CASE(0, pit_needs_intc_priority),
    TLIB_CASE(0, pit_stays_off_while_mdis),
    TLIB_CASE(0, pending_interrupts_run_in_source_order),
};

const Tlib_Suite Suite_Vmcu = { "Vmcu", setup, s_cases, TLIB_COUNT(s_cases) };
