/* test_gpt.c - step 4: GPT driver.
 * The timer clock is set up through registers here, so these tests do not depend on your Mcu driver. */
#include "lab_test.h"

#define ONESHOT GptConf_GptChannelConfiguration_OneShot   /* one-shot, max 1000000 ticks, notification */
#define NONOTIF GptConf_GptChannelConfiguration_NoNotif   /* continuous, no notification configured */
#define CONT    GptConf_GptChannelConfiguration_Cont      /* continuous, notification */
#define TICKS_PER_US (GptConf_TickFrequency_Cont / 1000000u)
#define US(n)   ((Gpt_ValueType)((n) * TICKS_PER_US))

static uint32_t s_oneShotCount, s_contCount;
static uint64_t s_contAt[16];

void Test_GptNotifyOneShot(void) { s_oneShotCount++; }

void Test_GptNotifyCont(void)
{
    if (s_contCount < 16u) s_contAt[s_contCount] = Vmcu_Now();
    s_contCount++;
}

static void setup(void)
{
    Lab_Fresh();
    s_oneShotCount = 0u;
    s_contCount = 0u;
#if defined(VMCU_SPC58)
    /* fPER = 40 MHz: PLL 160 MHz, divider 4, mode change to PLL_PHI */
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) | (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | (3u << MC_CGM_DC_DIV_SHIFT));
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | MC_ME_MCTL_KEY);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | MC_ME_MCTL_INVKEY);
    Vmcu_RunFor(VMCU_MTRANS_NS);
#endif
    /* AURIX: fSTM is already 100 MHz after reset (back-up clock, STMDIV = 1) */
}

static void timer_clock_matches_the_configuration(void)
{
    EXPECT_EQ(Vmcu_TimerClockHz(), GptConf_TickFrequency_Cont);
}

static void init_null_reports_init_failed(void)
{
    Gpt_Init(NULL_PTR);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_INIT, GPT_E_INIT_FAILED);
}

static void init_twice_reports_already_initialized(void)
{
    Gpt_Init(&Gpt_Config);
    EXPECT_NO_DET();
    Gpt_Init(&Gpt_Config);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_INIT, GPT_E_ALREADY_INITIALIZED);
}

static void apis_before_init_report_uninit(void)
{
    Gpt_StartTimer(CONT, 100u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_UNINIT);
    Gpt_StopTimer(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_STOP_TIMER, GPT_E_UNINIT);
    (void)Gpt_GetTimeElapsed(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_ELAPSED, GPT_E_UNINIT);
    (void)Gpt_GetTimeRemaining(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_REMAINING, GPT_E_UNINIT);
    Gpt_EnableNotification(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_UNINIT);
    Gpt_DisableNotification(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_DISABLE_NOTIFICATION, GPT_E_UNINIT);
    EXPECT_EQ(DetSpy_Count(), 6u);
}

static void unknown_channel_reports_param_channel(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(4u, 100u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_CHANNEL);
    (void)Gpt_GetTimeElapsed(4u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_ELAPSED, GPT_E_PARAM_CHANNEL);
    Gpt_EnableNotification(4u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
}

static void zero_or_too_large_value_reports_param_value(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(ONESHOT, 0u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
    DetSpy_Reset();
    Gpt_StartTimer(ONESHOT, 1000001u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
    DetSpy_Reset();
    Gpt_StartTimer(ONESHOT, 1000000u);
    EXPECT_NO_DET();
}

static void starting_a_running_channel_reports_busy(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(CONT, US(100u));
    Gpt_StartTimer(CONT, US(100u));
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_BUSY);
}

static void continuous_channel_notifies_every_period_exactly(void)
{
    uint64_t t0, t1;
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(CONT);
    t0 = Vmcu_Now();
    Gpt_StartTimer(CONT, US(1000u));
    t1 = Vmcu_Now();
    Vmcu_RunFor(10500000u);   /* 10.5 ms */
    EXPECT_EQ(s_contCount, 10u);
    /* the first period starts while Gpt_StartTimer runs (allow one timer tick of rounding) */
    EXPECT_TRUE(s_contAt[0] + 1000u / TICKS_PER_US >= t0 + 1000000u);
    EXPECT_TRUE(s_contAt[0] <= t1 + 1000000u);
    /* later periods do not drift: re-arming must not depend on interrupt latency */
    EXPECT_EQ(s_contAt[1] - s_contAt[0], 1000000u);
    EXPECT_EQ(s_contAt[9] - s_contAt[0], 9u * 1000000u);
    EXPECT_NO_DET();
}

static void one_shot_channel_notifies_once_then_expires(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(ONESHOT);
    Gpt_StartTimer(ONESHOT, US(100u));
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(s_oneShotCount, 1u);
    EXPECT_EQ(Gpt_GetTimeElapsed(ONESHOT), US(100u));
    EXPECT_EQ(Gpt_GetTimeRemaining(ONESHOT), 0u);
    Gpt_StartTimer(ONESHOT, US(100u));   /* an expired channel can start again */
    EXPECT_NO_DET();
}

static void notification_is_off_until_enabled(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(CONT, US(1000u));
    Vmcu_RunFor(2500000u);
    EXPECT_EQ(s_contCount, 0u);
    Gpt_EnableNotification(CONT);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(s_contCount, 1u);
    Gpt_DisableNotification(CONT);
    Vmcu_RunFor(3000000u);
    EXPECT_EQ(s_contCount, 1u);
}

static void enable_without_a_notification_function_is_refused(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(NONOTIF);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
}

static void elapsed_and_remaining_while_running(void)
{
    Gpt_ValueType e;
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(NONOTIF, US(1000u));
    Vmcu_RunFor(400000u);
    e = Gpt_GetTimeElapsed(NONOTIF);
    EXPECT_NEAR(e, US(400u), 10u);   /* slack: the register accesses inside the driver take time too */
    EXPECT_NEAR(Gpt_GetTimeRemaining(NONOTIF), US(1000u) - e, 10u);
    Vmcu_RunFor(1000000u);   /* one full period later: elapsed restarts every period */
    EXPECT_NEAR(Gpt_GetTimeElapsed(NONOTIF), e, 10u);
}

static void stop_freezes_elapsed_and_silences_the_channel(void)
{
    Gpt_ValueType e;
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(CONT);
    Gpt_StartTimer(CONT, US(1000u));
    Vmcu_RunFor(300000u);
    Gpt_StopTimer(CONT);
    e = Gpt_GetTimeElapsed(CONT);
    EXPECT_NEAR(e, US(300u), 10u);
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(s_contCount, 0u);
    EXPECT_EQ(Gpt_GetTimeElapsed(CONT), e);
    EXPECT_EQ(Gpt_GetTimeRemaining(CONT), US(1000u) - e);
    Gpt_StartTimer(CONT, US(1000u));   /* stopped, not busy */
    EXPECT_NO_DET();
}

static void never_started_channel_reads_zero(void)
{
    Gpt_Init(&Gpt_Config);
    EXPECT_EQ(Gpt_GetTimeElapsed(CONT), 0u);
    EXPECT_EQ(Gpt_GetTimeRemaining(CONT), 0u);
    EXPECT_NO_DET();
}

static void init_routes_the_interrupts(void)
{
    Gpt_Init(&Gpt_Config);
#if defined(VMCU_AURIX)
    EXPECT_EQ(SRC->STMSR[1][1] & SRC_SRE, SRC_SRE);   /* Cont runs on STM1 compare 1 */
    EXPECT_EQ((STM1->CMCON >> STM_CMCON_MSIZE_SHIFT(1u)) & STM_CMCON_FIELD_MASK, 31u);
#else
    EXPECT_EQ(PIT->MCR & PIT_MCR_MDIS, 0u);
    EXPECT_TRUE((INTC->PSR[3] & INTC_PSR_PRIN_MASK) > 0u);   /* Cont runs on PIT channel 3 */
#endif
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(4, timer_clock_matches_the_configuration),
    TLIB_CASE(4, init_null_reports_init_failed),
    TLIB_CASE(4, init_twice_reports_already_initialized),
    TLIB_CASE(4, apis_before_init_report_uninit),
    TLIB_CASE(4, unknown_channel_reports_param_channel),
    TLIB_CASE(4, zero_or_too_large_value_reports_param_value),
    TLIB_CASE(4, starting_a_running_channel_reports_busy),
    TLIB_CASE(4, continuous_channel_notifies_every_period_exactly),
    TLIB_CASE(4, one_shot_channel_notifies_once_then_expires),
    TLIB_CASE(4, notification_is_off_until_enabled),
    TLIB_CASE(4, enable_without_a_notification_function_is_refused),
    TLIB_CASE(4, elapsed_and_remaining_while_running),
    TLIB_CASE(4, stop_freezes_elapsed_and_silences_the_channel),
    TLIB_CASE(4, never_started_channel_reads_zero),
    TLIB_CASE(4, init_routes_the_interrupts),
};

const Tlib_Suite Suite_Gpt = { "Gpt", setup, s_cases, TLIB_COUNT(s_cases) };
