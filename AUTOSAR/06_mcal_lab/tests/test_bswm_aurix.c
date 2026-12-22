/* test_bswm_aurix.c - step 0 (provided code): the integration lab's reduced BswM (bswm/BswM.c, I6) on a configuration built here
 * in C: mode request ports (generic, EcuM indication, timer), conditions, expressions, rules, TRIGGER and CONDITION action lists,
 * user callouts, timers and the GoDown action. EcuM_GoDownHaltPoll and the lab's callouts are stubs here: the suite counts them. */
#include <string.h>
#include "lab_test.h"
#include "BswM.h"

/* ---------------------------------------------------------------- stubs: what the actions call */
static int s_start, s_stop, s_down, s_stopFails;
static char s_order[64];
Std_ReturnType BswM_Lab_Comms_Start(void) { s_start++; strcat(s_order, "start "); return E_OK; }
Std_ReturnType BswM_Lab_Comms_Stop(void) { s_stop++; strcat(s_order, "stop "); return s_stopFails ? E_NOT_OK : E_OK; }
Std_ReturnType EcuM_GoDownHaltPoll(uint16 Caller) { (void)Caller; s_down++; strcat(s_order, "down "); return E_OK; }

/* ---------------------------------------------------------------- the configuration: the reference modes (Requirements §7) */
enum { P_KL15, P_COMMS, P_TIMER, P_ECUM };
enum { C_KL15_OFF, C_EXPIRED, C_STOPPED, C_RUN };
enum { L_POSTRUN, L_RUN, L_STOP, L_DOWN, L_BOTH, L_STOP_ABORT };
enum { A_TSTART, A_TSTOP, A_CSTART, A_CSTOP, A_DOWN };
#define KL15 1u
#define COMMS 2u

static BswM_PortType s_ports[] = {
    { "P_Kl15", BSWM_SRC_GENERIC_REQUEST, KL15, 1u, 0u, BSWM_IMMEDIATE, BSWM_MODE_UNDEFINED },
    { "P_Comms", BSWM_SRC_GENERIC_REQUEST, COMMS, 1u, 0u, BSWM_IMMEDIATE, BSWM_MODE_UNDEFINED },
    { "P_PostRun", BSWM_SRC_TIMER, 0u, 2u, 0u, BSWM_DEFERRED, BSWM_TIMER_STOPPED },
    { "P_EcuM", BSWM_SRC_ECUM_INDICATION, 0u, 3u, 0u, BSWM_IMMEDIATE, BSWM_MODE_UNDEFINED },
};
static BswM_ConditionType s_conds[] = {
    { "C_Kl15Off", P_KL15, TRUE, 0u },
    { "C_Expired", P_TIMER, TRUE, BSWM_TIMER_EXPIRED },
    { "C_Stopped", P_COMMS, TRUE, 1u },
    { "C_Run", P_ECUM, TRUE, ECUM_STATE_RUN },
};
static const BswM_ArgType s_argsOver[] = { { BSWM_ARG_CONDITION, C_KL15_OFF }, { BSWM_ARG_CONDITION, C_EXPIRED } };
static const BswM_ArgType s_argsSleep[] = { { BSWM_ARG_CONDITION, C_KL15_OFF }, { BSWM_ARG_CONDITION, C_STOPPED } };
static BswM_ExpressionType s_exprs[] = {
    { "E_Over", BSWM_AND, s_argsOver, 2u },
    { "E_Sleep", BSWM_AND, s_argsSleep, 2u },
};
static BswM_RuleType s_rules[] = {
    { "R_Kl15Off", { BSWM_ARG_CONDITION, C_KL15_OFF }, BSWM_FALSE, L_POSTRUN, L_RUN },
    { "R_Over", { BSWM_ARG_EXPRESSION, 0u }, BSWM_FALSE, L_STOP, BSWM_NO_LIST },
    { "R_Sleep", { BSWM_ARG_EXPRESSION, 1u }, BSWM_FALSE, L_DOWN, BSWM_NO_LIST },
};
static const BswM_ItemType s_itPost[] = { { BSWM_ITEM_ACTION, A_TSTART, FALSE } };
static const BswM_ItemType s_itRun[] = { { BSWM_ITEM_ACTION, A_TSTOP, FALSE }, { BSWM_ITEM_ACTION, A_CSTART, FALSE } };
static const BswM_ItemType s_itStop[] = { { BSWM_ITEM_ACTION, A_CSTOP, FALSE } };
static const BswM_ItemType s_itDown[] = { { BSWM_ITEM_ACTION, A_DOWN, FALSE } };
static const BswM_ItemType s_itBoth[] = { { BSWM_ITEM_LIST, L_STOP, FALSE }, { BSWM_ITEM_ACTION, A_CSTART, FALSE } };
static const BswM_ItemType s_itAbort[] = { { BSWM_ITEM_ACTION, A_CSTOP, TRUE }, { BSWM_ITEM_ACTION, A_CSTART, FALSE } };
static BswM_ActionListType s_lists[] = {
    { "AL_PostRun", TRUE, s_itPost, 1u },
    { "AL_Run", TRUE, s_itRun, 2u },
    { "AL_Stop", TRUE, s_itStop, 1u },
    { "AL_Down", TRUE, s_itDown, 1u },
    { "AL_Both", TRUE, s_itBoth, 2u },
    { "AL_StopAbort", TRUE, s_itAbort, 2u },
};
static const BswM_ActionType s_actions[] = {
    { "A_TStart", BSWM_ACTION_TIMER_START, NULL_PTR, "", 0u, 500u },
    { "A_TStop", BSWM_ACTION_TIMER_STOP, NULL_PTR, "", 0u, 0u },
    { "A_CStart", BSWM_ACTION_USER_CALLOUT, BswM_Lab_Comms_Start, "Comms_Start", 0u, 0u },
    { "A_CStop", BSWM_ACTION_USER_CALLOUT, BswM_Lab_Comms_Stop, "Comms_Stop", 0u, 0u },
    { "A_Down", BSWM_ACTION_ECUM_GODOWN, NULL_PTR, "", 0u, 0u },
};
static const BswM_TimerType s_timers[] = { { "T_PostRun" } };
static BswM_ConfigType s_cfg;

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetEventHook(NULL);
    s_start = s_stop = s_down = s_stopFails = 0;
    s_order[0] = '\0';
    s_lists[L_POSTRUN].Trigger = TRUE;
    s_ports[P_KL15].Processing = BSWM_IMMEDIATE;
    s_ports[P_KL15].InitMode = BSWM_MODE_UNDEFINED;
    s_rules[0].TrueList = L_POSTRUN;
    s_rules[1].TrueList = L_STOP;
    s_cfg = (BswM_ConfigType){ TRUE, 10u, s_ports, 4u, s_conds, 4u, s_exprs, 2u, s_rules, 3u, s_lists, 6u, s_actions, 5u, s_timers, 1u };
    BswM_Init(&s_cfg);
}

/* ten BswM_MainFunction calls per 100 ms, the time running between them */
static void main_for_ms(uint32 ms)
{
    uint32 i;
    for (i = 0u; i < ms / 10u; i++) { Vmcu_RunFor(10000000u); BswM_MainFunction(); }
}

/* ---------------------------------------------------------------- the cases */
static void rule_on_an_undefined_port_is_not_arbitrated(void)
{
    BswM_RequestMode(COMMS, 1u);   /* R_Sleep uses KL15 too, which nobody has requested: nothing runs */
    EXPECT_EQ(s_down, 0);
    BswM_RequestMode(KL15, 0u);    /* now both have a mode: KL15 off and Comms stopped */
    EXPECT_EQ(s_down, 1);
}

static void trigger_list_runs_only_when_the_result_changes(void)
{
    BswM_RequestMode(KL15, 1u);    /* FALSE, the init state: AL_Run does not run */
    EXPECT_EQ(s_start, 0);
    BswM_RequestMode(KL15, 0u);    /* TRUE: the post-run starts */
    BswM_RequestMode(KL15, 0u);    /* again TRUE: nothing new */
    BswM_RequestMode(KL15, 1u);    /* FALSE: AL_Run, the timer stops, Comms starts */
    BswM_RequestMode(KL15, 1u);
    EXPECT_EQ(s_start, 1);
}

static void condition_list_runs_on_every_arbitration(void)
{
    s_lists[L_POSTRUN].Trigger = FALSE;   /* BSWM_CONDITION: the timer starts again at every KL15 request */
    BswM_RequestMode(KL15, 0u);
    main_for_ms(300u);
    BswM_RequestMode(KL15, 0u);   /* restarts the timer: 500 ms from here */
    main_for_ms(400u);
    EXPECT_EQ(s_stop, 0);
    main_for_ms(200u);
    EXPECT_EQ(s_stop, 1);
}

static void timer_expires_after_its_value_in_the_main_function(void)
{
    BswM_RequestMode(KL15, 0u);
    main_for_ms(490u);
    EXPECT_EQ(s_stop, 0);
    main_for_ms(10u);
    EXPECT_EQ(s_stop, 1);          /* R_Over: KL15 off and the timer expired -> Comms stops */
    EXPECT_EQ(s_down, 0);          /* Comms has not reported STOPPED yet */
    BswM_RequestMode(COMMS, 1u);
    EXPECT_EQ(s_down, 1);
    EXPECT_TRUE(strcmp(s_order, "stop down ") == 0);
}

static void kl15_on_during_the_post_run_stops_the_timer(void)
{
    BswM_RequestMode(KL15, 0u);
    main_for_ms(300u);
    BswM_RequestMode(KL15, 1u);
    main_for_ms(600u);
    EXPECT_EQ(s_stop, 0);
    EXPECT_EQ(s_start, 1);
}

static void deferred_request_waits_for_the_main_function(void)
{
    s_ports[P_KL15].Processing = BSWM_DEFERRED;
    BswM_Init(&s_cfg);
    BswM_RequestMode(COMMS, 1u);
    BswM_RequestMode(KL15, 0u);
    EXPECT_EQ(s_down, 0);
    BswM_MainFunction();
    EXPECT_EQ(s_down, 1);
}

static void init_value_counts_before_the_first_request(void)
{
    s_ports[P_KL15].InitMode = 0u;   /* BswMModeInitValue 0: KL15 off from the start */
    BswM_Init(&s_cfg);
    BswM_RequestMode(COMMS, 1u);
    EXPECT_EQ(s_down, 1);
}

static void unknown_requester_and_mode_above_max_are_ignored_with_a_warning(void)
{
    uint32 w = Vmcu_WarnCount();
    BswM_RequestMode(7u, 0u);
    BswM_RequestMode(7u, 0u);      /* warned once */
    BswM_RequestMode(KL15, 5u);
    EXPECT_EQ(Vmcu_WarnCount() - w, 2u);
    BswM_RequestMode(COMMS, 1u);
    EXPECT_EQ(s_down, 0);          /* KL15 has still no mode */
}

static void nested_list_runs_its_items_in_order(void)
{
    s_rules[0].TrueList = L_BOTH;
    BswM_RequestMode(KL15, 0u);
    EXPECT_TRUE(strcmp(s_order, "stop start ") == 0);
}

static void abort_on_fail_stops_the_list(void)
{
    s_rules[0].TrueList = L_STOP_ABORT;
    s_stopFails = 1;
    BswM_RequestMode(KL15, 0u);
    EXPECT_EQ(s_stop, 1);
    EXPECT_EQ(s_start, 0);
}

static void ecum_indication_sets_its_port(void)
{
    static const BswM_ItemType it[] = { { BSWM_ITEM_ACTION, A_CSTART, FALSE } };
    static BswM_ActionListType lists[] = { { "AL", TRUE, it, 1u } };
    static BswM_RuleType rules[] = { { "R_Run", { BSWM_ARG_CONDITION, C_RUN }, BSWM_FALSE, 0u, BSWM_NO_LIST } };
    BswM_ConfigType c = s_cfg;
    c.Rules = rules; c.RuleCount = 1u; c.Lists = lists; c.ListCount = 1u;
    BswM_Init(&c);
    BswM_EcuM_CurrentState(ECUM_STATE_STARTUP);
    EXPECT_EQ(s_start, 0);
    BswM_EcuM_CurrentState(ECUM_STATE_RUN);
    EXPECT_EQ(s_start, 1);
}

static void unconfigured_bswm_does_nothing(void)
{
    BswM_ConfigType c = s_cfg;
    c.Configured = FALSE;
    BswM_Init(&c);
    BswM_RequestMode(KL15, 0u);
    BswM_RequestMode(COMMS, 1u);
    main_for_ms(600u);
    EXPECT_EQ(s_down + s_stop + s_start, 0);
}

static const Tlib_Case cases[] = {
    TLIB_CASE(0, rule_on_an_undefined_port_is_not_arbitrated),
    TLIB_CASE(0, trigger_list_runs_only_when_the_result_changes),
    TLIB_CASE(0, condition_list_runs_on_every_arbitration),
    TLIB_CASE(0, timer_expires_after_its_value_in_the_main_function),
    TLIB_CASE(0, kl15_on_during_the_post_run_stops_the_timer),
    TLIB_CASE(0, deferred_request_waits_for_the_main_function),
    TLIB_CASE(0, init_value_counts_before_the_first_request),
    TLIB_CASE(0, unknown_requester_and_mode_above_max_are_ignored_with_a_warning),
    TLIB_CASE(0, nested_list_runs_its_items_in_order),
    TLIB_CASE(0, abort_on_fail_stops_the_list),
    TLIB_CASE(0, ecum_indication_sets_its_port),
    TLIB_CASE(0, unconfigured_bswm_does_nothing),
};

const Tlib_Suite Suite_Bswm = { "Bswm", setup, cases, TLIB_COUNT(cases) };
