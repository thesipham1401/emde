/* test_can_bus.c - step 0: the CAN bus model (levels only): wired-AND of the nodes, edges with their times,
 * drives planned through the vmcu event timeline. */
#include "tlib.h"
#include "can_bus.h"
#include "dev_tja1463.h"

#define US 1000ull

static struct { uint64_t t[16]; int level[16]; unsigned n; } s_seen;

static void on_edge(uint64_t t, int level)
{
    if (s_seen.n < 16u) { s_seen.t[s_seen.n] = t; s_seen.level[s_seen.n] = level; }
    s_seen.n++;
}

static void setup(void)
{
    s_seen.n = 0u;
    (void)CanBus_AddListener(on_edge);
}

static void the_idle_bus_is_recessive(void)
{
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);
    EXPECT_EQ(CanBus_EdgeCount(), 0u);
    EXPECT_EQ(CanBus_NextEvent(), UINT64_MAX);
}

static void the_bus_is_dominant_while_any_node_drives_dominant(void)
{
    int a = CanBus_AddNode(), b = CanBus_AddNode();
    EXPECT_TRUE(a >= 0 && b >= 0 && a != b);
    CanBus_Drive(a, 1);
    EXPECT_EQ(CanBus_Level(), CANBUS_DOMINANT);
    CanBus_Drive(b, 1);
    CanBus_Drive(a, 0);
    EXPECT_EQ(CanBus_Level(), CANBUS_DOMINANT);   /* wired-AND: b still drives */
    CanBus_Drive(b, 0);
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);
}

static void only_level_changes_are_edges(void)
{
    int a = CanBus_AddNode(), b = CanBus_AddNode();
    CanBus_Drive(a, 1);
    CanBus_Drive(b, 1);                           /* already dominant: no edge */
    CanBus_Drive(a, 0);                           /* b holds it: no edge */
    CanBus_Drive(b, 0);
    EXPECT_EQ(s_seen.n, 2u);
    EXPECT_EQ(s_seen.level[0], CANBUS_DOMINANT);
    EXPECT_EQ(s_seen.level[1], CANBUS_RECESSIVE);
    EXPECT_EQ(CanBus_EdgeCount(), 2u);
}

static void edges_carry_their_times_and_the_last_one_is_kept(void)
{
    int a = CanBus_AddNode();
    Vmcu_RunFor(7u * US);
    CanBus_Drive(a, 1);
    Vmcu_RunFor(3u * US);
    CanBus_Drive(a, 0);
    EXPECT_EQ(s_seen.t[0], 7u * US);
    EXPECT_EQ(s_seen.t[1], 10u * US);
    EXPECT_EQ(CanBus_LastEdge(), 10u * US);
}

static void planned_edges_run_on_the_event_timeline_at_their_times(void)
{
    int a = CanBus_AddNode();
    CanBus_DriveAt(a, 5u * US, 1);
    CanBus_DriveAt(a, 9u * US, 0);
    EXPECT_EQ(CanBus_NextEvent(), 5u * US);
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);  /* nothing happens before time moves */
    Vmcu_RunFor(6u * US);
    EXPECT_EQ(CanBus_Level(), CANBUS_DOMINANT);
    EXPECT_EQ(s_seen.t[0], 5u * US);              /* reported at the planned time, not at the end of the step */
    EXPECT_EQ(CanBus_NextEvent(), 9u * US);
    Vmcu_RunFor(10u * US);
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);
    EXPECT_EQ(s_seen.t[1], 9u * US);
    EXPECT_EQ(CanBus_NextEvent(), UINT64_MAX);
}

static void planned_edges_apply_in_time_order_whatever_the_planning_order(void)
{
    int a = CanBus_AddNode();
    CanBus_DriveAt(a, 9u * US, 0);
    CanBus_DriveAt(a, 5u * US, 1);
    Vmcu_RunFor(20u * US);
    EXPECT_EQ(s_seen.n, 2u);
    EXPECT_EQ(s_seen.t[0], 5u * US);
    EXPECT_EQ(s_seen.level[0], CANBUS_DOMINANT);
    EXPECT_EQ(s_seen.t[1], 9u * US);
}

static void a_planned_time_in_the_past_means_now(void)
{
    int a = CanBus_AddNode();
    Vmcu_RunFor(10u * US);
    CanBus_DriveAt(a, 2u * US, 1);
    EXPECT_EQ(CanBus_NextEvent(), 10u * US);
    Vmcu_RunFor(1u);
    EXPECT_EQ(CanBus_Level(), CANBUS_DOMINANT);
    EXPECT_EQ(s_seen.t[0], 10u * US);
}

static void planned_drives_of_two_nodes_overlap_as_wired_and(void)
{
    int a = CanBus_AddNode(), b = CanBus_AddNode();
    CanBus_DriveAt(a, 1u * US, 1);
    CanBus_DriveAt(b, 3u * US, 1);
    CanBus_DriveAt(a, 5u * US, 0);                /* b still dominant */
    CanBus_DriveAt(b, 8u * US, 0);
    Vmcu_RunFor(20u * US);
    EXPECT_EQ(s_seen.n, 2u);
    EXPECT_EQ(s_seen.t[0], 1u * US);
    EXPECT_EQ(s_seen.t[1], 8u * US);
}

static void the_partner_sends_dominant_recessive_dominant(void)
{
    DevTja_Init();
    DevTja_SendPattern(3u * US, 4u * US, 5u * US, 10u * US);
    Vmcu_RunFor(30u * US);
    EXPECT_EQ(s_seen.n, 4u);
    EXPECT_EQ(s_seen.t[0], 10u * US);
    EXPECT_EQ(s_seen.t[1], 13u * US);
    EXPECT_EQ(s_seen.t[2], 17u * US);
    EXPECT_EQ(s_seen.t[3], 22u * US);
    EXPECT_EQ(s_seen.level[2], CANBUS_DOMINANT);
}

static void the_standard_wup_phases_are_longer_than_both_filters(void)
{
    EXPECT_TRUE(TJA_WUP_DOM_NS > 1800ull && TJA_WUP_REC_NS > 1800ull);   /* TJA1463 twake(busdom/busrec) max 1.8 us */
    EXPECT_TRUE(TJA_WUP_DOM_NS > 950ull && TJA_WUP_REC_NS > 950ull);     /* TCAN2451 tWK_FILTER max 0.95 us */
    EXPECT_TRUE(2u * TJA_WUP_DOM_NS + TJA_WUP_REC_NS < 800000ull);       /* inside both wake timeouts (min 0.8 ms) */
}

static void reset_clears_the_bus(void)
{
    int a = CanBus_AddNode();
    CanBus_Drive(a, 1);
    CanBus_DriveAt(a, 50u * US, 0);
    Vmcu_Reset();
    EXPECT_EQ(CanBus_Level(), CANBUS_RECESSIVE);
    EXPECT_EQ(CanBus_NextEvent(), UINT64_MAX);
    EXPECT_EQ(CanBus_EdgeCount(), 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, the_idle_bus_is_recessive),
    TLIB_CASE(0, the_bus_is_dominant_while_any_node_drives_dominant),
    TLIB_CASE(0, only_level_changes_are_edges),
    TLIB_CASE(0, edges_carry_their_times_and_the_last_one_is_kept),
    TLIB_CASE(0, planned_edges_run_on_the_event_timeline_at_their_times),
    TLIB_CASE(0, planned_edges_apply_in_time_order_whatever_the_planning_order),
    TLIB_CASE(0, a_planned_time_in_the_past_means_now),
    TLIB_CASE(0, planned_drives_of_two_nodes_overlap_as_wired_and),
    TLIB_CASE(0, the_partner_sends_dominant_recessive_dominant),
    TLIB_CASE(0, the_standard_wup_phases_are_longer_than_both_filters),
    TLIB_CASE(0, reset_clears_the_bus),
};

const Tlib_Suite Suite_CanBus = { "CanBus", setup, s_cases, TLIB_COUNT(s_cases) };
