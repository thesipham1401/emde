/* test_mcu.c - step 3: MCU driver (clock part) */
#include "lab_test.h"

#define MAIN McuConf_McuClockSettingConfig_Main
#define SLOW McuConf_McuClockSettingConfig_Slow

#if defined(VMCU_AURIX)
#define RESET_SYS_HZ  100000000u   /* back-up clock */
#define MAIN_SYS_HZ   300000000u
#define SLOW_SYS_HZ   200000000u
#define TIMER_HZ      100000000u
#else
#define RESET_SYS_HZ  16000000u    /* IRC */
#define MAIN_SYS_HZ   160000000u
#define SLOW_SYS_HZ   80000000u
#define TIMER_HZ      40000000u
#endif

static void setup(void) { Lab_Fresh(); }

/* the SPI suites run before this one and leave their bench registered: Lab_Fresh must clear it */
static void no_spi_bench_is_left_over_from_other_suites(void)
{
    EXPECT_TRUE(Vmcu_GetSpiBench() == NULL);
}

static void lock(void)
{
    Vmcu_RunFor(60000u);   /* the PLL locks 50 us after it is programmed */
}

static void init_null_reports_param_config(void)
{
    Mcu_Init(NULL_PTR);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT, MCU_E_PARAM_CONFIG);
}

static void apis_before_init_report_uninit(void)
{
    EXPECT_EQ(Mcu_InitClock(MAIN), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT_CLOCK, MCU_E_UNINIT);
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_STATUS_UNDEFINED);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);
    EXPECT_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT);
}

static void unknown_clock_setting_reports_param_clock(void)
{
    Mcu_Init(&Mcu_Config);
    EXPECT_EQ(Mcu_InitClock(2u), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK);
}

static void init_clock_programs_the_pll_dividers(void)
{
    Mcu_Init(&Mcu_Config);
    EXPECT_EQ(Mcu_InitClock(MAIN), E_OK);
#if defined(VMCU_AURIX)
    EXPECT_EQ((SCU->SYSPLLCON0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK, 29u);
    EXPECT_EQ((SCU->SYSPLLCON0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK, 0u);
    EXPECT_EQ(SCU->SYSPLLCON0 & SCU_SYSPLLCON0_PLLPWD, SCU_SYSPLLCON0_PLLPWD);
    EXPECT_EQ((SCU->SYSPLLCON1 >> SCU_SYSPLLCON1_K2DIV_SHIFT) & SCU_SYSPLLCON1_K2DIV_MASK, 1u);
#else
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_PREDIV_SHIFT) & PLLDIG_PLL0DV_PREDIV_MASK, 1u);
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_MFD_SHIFT) & PLLDIG_PLL0DV_MFD_MASK, 16u);
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_RFDPHI_SHIFT) & PLLDIG_PLL0DV_RFDPHI_MASK, 4u);
#endif
    EXPECT_NO_DET();
}

static void pll_status_follows_the_lock_bit(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_UNLOCKED);
    lock();
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_LOCKED);
}

static void distribute_before_lock_is_refused(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    EXPECT_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
    EXPECT_EQ(Vmcu_SysClockHz(), RESET_SYS_HZ);
}

static void distribute_switches_system_and_timer_clock(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    lock();
    EXPECT_EQ(Mcu_DistributePllClock(), E_OK);
    EXPECT_EQ(Vmcu_SysClockHz(), MAIN_SYS_HZ);
    EXPECT_EQ(Vmcu_TimerClockHz(), TIMER_HZ);
#if defined(VMCU_SPC58)
    EXPECT_EQ(MC_ME->GS & MC_ME_GS_S_MTRANS, 0u);   /* returned only after the mode transition */
#endif
    EXPECT_NO_DET();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void second_setting_gives_its_own_frequency(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(SLOW);
    lock();
    EXPECT_EQ(Mcu_DistributePllClock(), E_OK);
    EXPECT_EQ(Vmcu_SysClockHz(), SLOW_SYS_HZ);
    EXPECT_EQ(Vmcu_TimerClockHz(), TIMER_HZ);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, no_spi_bench_is_left_over_from_other_suites),
    TLIB_CASE(3, init_null_reports_param_config),
    TLIB_CASE(3, apis_before_init_report_uninit),
    TLIB_CASE(3, unknown_clock_setting_reports_param_clock),
    TLIB_CASE(3, init_clock_programs_the_pll_dividers),
    TLIB_CASE(3, pll_status_follows_the_lock_bit),
    TLIB_CASE(3, distribute_before_lock_is_refused),
    TLIB_CASE(3, distribute_switches_system_and_timer_clock),
    TLIB_CASE(3, second_setting_gives_its_own_frequency),
};

const Tlib_Suite Suite_Mcu = { "Mcu", setup, s_cases, TLIB_COUNT(s_cases) };
