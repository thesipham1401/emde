/* test_load.c - step 0: bus load and ISR time in 10 ms windows (vmcu/load.c) */
#include "spi_test.h"
#include <stdlib.h>
#include <string.h>
#if defined(VMCU_AURIX)
#include "aurix/qspi.h"
#endif

#define MS 1000000ull

#if defined(VMCU_AURIX)
#define SRC_SPI   IRQ_QSPI0_RX
#define SRC_OTHER IRQ_STM0_SR0
#else
#define SRC_OTHER IRQ_PIT_CH0
#endif

static char s_line[8][1024];   /* the load events seen, oldest first */
static int  s_lines;

static void load_hook(const char *line)
{
    if (strstr(line, "\"type\":\"load\"") != NULL && s_lines < 8) {
        strncpy(s_line[s_lines], line, sizeof s_line[0] - 1u);
        s_line[s_lines][sizeof s_line[0] - 1u] = '\0';
        s_lines++;
    }
}

static void watch(void) { s_lines = 0; Vmcu_SetEventHook(load_hook); }

static void setup(void)
{
    SpiTest_Fresh();
    Vmcu_SetEventHook(NULL);
    s_lines = 0;
}

static Vmcu_LoadStats get(void)
{
    Vmcu_LoadStats s;
    Vmcu_LoadGet(&s);
    return s;
}

static void slow_isr(void) { Vmcu_RunFor(1u * MS); }

static void one_frame_in_a_window(void)
{
    Vmcu_LoadStats s;
    Vmcu_LoadBusy(0, 1u * MS, 2u * MS);
    Vmcu_RunFor(9u * MS);
    EXPECT_EQ(get().windows, 0u);   /* the window is still open */
    Vmcu_RunFor(1u * MS);
    s = get();
    EXPECT_EQ(s.windows, 1u);
    EXPECT_EQ(s.busPctMaxX100, 1000u);
    EXPECT_EQ(s.busPctAvgX100, 1000u);
    EXPECT_EQ(s.isrPctMaxX100, 0u);
}

static void overlapping_frames_are_counted_once(void)
{
    Vmcu_LoadBusy(0, 1u * MS, 2u * MS);
    Vmcu_LoadBusy(1, 1500000u, 2500000u);   /* overlaps the first by 0.5 ms: 1.5 ms of the bus is busy */
    Vmcu_LoadBusy(0, 1500000u, 1800000u);   /* inside the first one on the same line */
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(get().busPctMaxX100, 1500u);
}

static void a_frame_across_a_window_boundary_is_split(void)
{
    Vmcu_LoadStats s;
    Vmcu_LoadBusy(0, 9u * MS, 11u * MS);
    Vmcu_RunFor(20u * MS);
    s = get();
    EXPECT_EQ(s.windows, 2u);
    EXPECT_EQ(s.busPctMaxX100, 1000u);   /* 1 ms in each window */
    EXPECT_EQ(s.busPctAvgX100, 1000u);
}

static void the_average_runs_over_all_windows(void)
{
    Vmcu_LoadBusy(0, 0u, 2u * MS);   /* 20 % in the first of four windows */
    Vmcu_RunFor(40u * MS);
    EXPECT_EQ(get().windows, 4u);
    EXPECT_EQ(get().busPctMaxX100, 2000u);
    EXPECT_EQ(get().busPctAvgX100, 500u);
}

static void bus_load_is_split_per_cs_line(void)
{
    watch();
    Vmcu_LoadBusy(0, 1u * MS, 2u * MS);
    Vmcu_LoadBusy(1, 4u * MS, 4500000u);
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(s_lines, 1);
    EXPECT_TRUE(strstr(s_line[0], "\"busPct\":15.00,") != NULL);
    EXPECT_TRUE(strstr(s_line[0], "\"busPctCs\":{\"0\":10.00,\"1\":5.00}") != NULL);
}

static void a_slow_isr_is_isr_time_but_not_spi_isr_time(void)
{
    Irq_Install(SRC_OTHER, slow_isr);
    Vmcu_RequestIrq(SRC_OTHER);
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(get().windows, 1u);
    EXPECT_NEAR(get().isrPctMaxX100, 1000, 1);   /* 1 ms of 10 */
    EXPECT_EQ(get().spiIsrPctMaxX100, 0u);
}

#if defined(VMCU_AURIX)
static void spi_and_dma_isrs_count_as_spi_isr_time(void)
{
    Irq_Install(SRC_SPI, slow_isr);
    Irq_Install(IRQ_DMA_CH5, slow_isr);
    Vmcu_RequestIrq(SRC_SPI);
    Vmcu_RunFor(2u * MS);
    Vmcu_RequestIrq(IRQ_DMA_CH5);
    Vmcu_RunFor(8u * MS);
    EXPECT_EQ(get().windows, 1u);
    EXPECT_NEAR(get().isrPctMaxX100, 2000, 2);
    EXPECT_NEAR(get().spiIsrPctMaxX100, 2000, 2);
}

static void other_isrs_do_not_count_as_spi_isr_time(void)
{
    Irq_Install(SRC_SPI, slow_isr);
    Irq_Install(SRC_OTHER, slow_isr);
    Vmcu_RequestIrq(SRC_SPI);
    Vmcu_RunFor(2u * MS);
    Vmcu_RequestIrq(SRC_OTHER);
    Vmcu_RunFor(8u * MS);
    EXPECT_NEAR(get().isrPctMaxX100, 2000, 2);
    EXPECT_NEAR(get().spiIsrPctMaxX100, 1000, 2);
}
#endif

static void an_isr_across_a_boundary_is_split(void)
{
    Irq_Install(SRC_OTHER, slow_isr);
    Vmcu_RunFor(9500000u);
    Vmcu_RequestIrq(SRC_OTHER);
    Vmcu_RunFor(10500000u);
    EXPECT_EQ(get().windows, 2u);
    EXPECT_NEAR(get().isrPctMaxX100, 500, 1);   /* 0.5 ms in each window */
}

static void reset_restarts_the_windows(void)
{
    Vmcu_LoadBusy(0, 1u * MS, 2u * MS);
    Vmcu_RunFor(5u * MS);
    Vmcu_LoadReset();
    EXPECT_EQ(get().windows, 0u);
    Vmcu_RunFor(9u * MS);                  /* t = 14 ms: the window of the reset ends at 15 ms */
    EXPECT_EQ(get().windows, 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(get().windows, 1u);
    EXPECT_EQ(get().busPctMaxX100, 0u);    /* the frame before the reset is not counted */
    Vmcu_Reset();
    EXPECT_EQ(get().windows, 0u);
}

static void an_idle_window_closes_and_emits(void)
{
    watch();
    Vmcu_RunFor(30u * MS);
    EXPECT_EQ(s_lines, 3);
    EXPECT_TRUE(strcmp(s_line[0], "{\"type\":\"load\",\"t\":10000000,\"windowNs\":10000000,\"busPct\":0.00,\"busPctCs\":{},"
                                  "\"isrPct\":0.00,\"spiIsrPct\":0.00}") == 0);
    EXPECT_TRUE(strstr(s_line[2], "\"t\":30000000,") != NULL);
}

static void the_load_event_has_the_specified_fields(void)
{
    watch();
    Vmcu_LoadBusy(0, 0u, 1u * MS);
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(s_lines, 1);
    EXPECT_TRUE(strcmp(s_line[0], "{\"type\":\"load\",\"t\":10000000,\"windowNs\":10000000,\"busPct\":10.00,\"busPctCs\":{\"0\":10.00},"
                                  "\"isrPct\":0.00,\"spiIsrPct\":0.00}") == 0);
}

/* a frame on the wire reports its CS-active interval: 8 bits at 1 MHz plus lead and trail 100 ns = 8.2 us of 10 ms */
static void a_wire_frame_is_bus_load(void)
{
    SpiWire_Frame f;
    SpiTest_RoutePins();
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.bits = 8u;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 100u;
    f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    (void)SpiWire_Transfer(&f);
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(get().busPctMaxX100, 8u);
}

#if defined(VMCU_AURIX)
/* a real QSPI frame (registers, no pre-registered interval) that is on the wire when the window ends: its share of
 * each window counts. Q = 63, A = B = C = 3: half period 16 us; 16 bits, lead and trail 2 units (3.2 us) = 525 us in all. */
static void a_qspi_frame_across_a_window_boundary_counts_in_both_windows(void)
{
    watch();
    SpiTest_RoutePins();
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(QSPI0->ECON[0], (63u << QSPI_ECON_Q_SHIFT) | (3u << QSPI_ECON_A_SHIFT) | (3u << QSPI_ECON_B_SHIFT) |
                                     (3u << QSPI_ECON_C_SHIFT) | QSPI_ECON_CPH);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u));
    VMCU_WRITE32(QSPI0->GLOBALCON, QSPI_GLOBALCON_EN | (4u << QSPI_GLOBALCON_TQ_SHIFT));
    Vmcu_RunFor(10u * MS - 250000u);
    VMCU_WRITE32(QSPI0->BACONENTRY, (15u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST |
                                        (1u << QSPI_BACON_LEAD_SHIFT) | (1u << QSPI_BACON_TRAIL_SHIFT));
    VMCU_WRITE32(QSPI0->DATAENTRY, 0u);
    Vmcu_RunFor(250000u);                 /* t = 10 ms: the frame is still on the wire */
    Vmcu_RunFor(10u * MS);
    EXPECT_EQ(s_lines, 2);
    EXPECT_NEAR(atof(strstr(s_line[0], "\"busPct\":") + 9) * 100.0, 250, 5);   /* the last ~250 us of window 0 */
    EXPECT_NEAR(atof(strstr(s_line[1], "\"busPct\":") + 9) * 100.0, 275, 5);   /* the other ~275 us */
}
#endif

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, one_frame_in_a_window),
    TLIB_CASE(0, overlapping_frames_are_counted_once),
    TLIB_CASE(0, a_frame_across_a_window_boundary_is_split),
    TLIB_CASE(0, the_average_runs_over_all_windows),
    TLIB_CASE(0, bus_load_is_split_per_cs_line),
    TLIB_CASE(0, a_slow_isr_is_isr_time_but_not_spi_isr_time),
#if defined(VMCU_AURIX)
    TLIB_CASE(0, spi_and_dma_isrs_count_as_spi_isr_time),
    TLIB_CASE(0, other_isrs_do_not_count_as_spi_isr_time),
#endif
    TLIB_CASE(0, an_isr_across_a_boundary_is_split),
    TLIB_CASE(0, reset_restarts_the_windows),
    TLIB_CASE(0, an_idle_window_closes_and_emits),
    TLIB_CASE(0, the_load_event_has_the_specified_fields),
    TLIB_CASE(0, a_wire_frame_is_bus_load),
#if defined(VMCU_AURIX)
    TLIB_CASE(0, a_qspi_frame_across_a_window_boundary_counts_in_both_windows),
#endif
};

const Tlib_Suite Suite_Load = { "Load", setup, s_cases, TLIB_COUNT(s_cases) };
