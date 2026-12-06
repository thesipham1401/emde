/* test_app.c - step 5: the door-lock application on top of your drivers (same test in both flavours) */
#include "lab_test.h"
#include "App.h"

#define LED DioConf_DioChannel_LockLed
#define SW  DioConf_DioChannel_DoorSwitch

static void setup(void)
{
    Lab_Fresh();
    App_Init();   /* ends a few tens of microseconds after t = 0: the 10 ms ticks fall just after each 10 ms mark */
}

static void press(uint64_t atMs, uint64_t releaseMs)
{
    Lab_RunToMs(atMs);
    Vmcu_SetSwitch(SW, 1);
    Lab_RunToMs(releaseMs);
    Vmcu_SetSwitch(SW, 0);
}

static void starts_locked_with_the_led_on(void)
{
    Lab_RunToMs(50u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1000u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void a_press_unlocks_after_three_samples_then_blinks(void)
{
    Lab_RunToMs(105u);
    Vmcu_SetSwitch(SW, 1);   /* samples at 110, 120, 130 ms read low */
    Lab_RunToMs(129u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(131u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
    Lab_RunToMs(200u);
    Vmcu_SetSwitch(SW, 0);
    Lab_RunToMs(629u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
    Lab_RunToMs(631u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1129u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1131u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
}

static void a_short_glitch_is_ignored(void)
{
    press(105u, 122u);   /* only the samples at 110 and 120 ms see it */
    Lab_RunToMs(700u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void a_second_press_locks_again(void)
{
    press(105u, 200u);
    press(705u, 800u);   /* accepted at 730 ms */
    Lab_RunToMs(731u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1800u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void runs_without_det_reports_or_warnings(void)
{
    press(105u, 200u);
    Lab_RunToMs(2000u);
    EXPECT_NO_DET();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(5, starts_locked_with_the_led_on),
    TLIB_CASE(5, a_press_unlocks_after_three_samples_then_blinks),
    TLIB_CASE(5, a_short_glitch_is_ignored),
    TLIB_CASE(5, a_second_press_locks_again),
    TLIB_CASE(5, runs_without_det_reports_or_warnings),
};

const Tlib_Suite Suite_App = { "App", setup, s_cases, TLIB_COUNT(s_cases) };
