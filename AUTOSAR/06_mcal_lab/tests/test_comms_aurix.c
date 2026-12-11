/* test_comms_aurix.c - step 18: the Comms app (app/Comms.c) on the real board: its traffic table (tools/traffic.py), the schedule,
 * latency and deadline accounting, and the configurations that meet or miss the requirements. The app's own part is done here
 * as main.c and App.c do it: pins routed, RST and SYNC low, nINT an input, then Comms_Init, then Comms_MainFunction every 10 ms.
 * The sequence end notifications of the application's configuration (Comms_End_*) are put into a copy of the generated Spi
 * configuration, so the shared fixture stays as the other suites use it. Step 18 of build.py runs the whole application. */
#include "lab_test.h"
#include "spi_test.h"
#include "dev_l9966.h"
#include "Spi.h"
#include "Comms.h"
#include "Bench_Cfg.h"
#include <stdlib.h>
#include <string.h>

#define US 1000ull
#define MS 1000000ull
#define MOD     (Bench_Config.mcu.module)
#define RX_NODE (SRC->QSPISR[MOD][QSPI_SR_RX])

static Spi_ConfigType         s_cfg;
static Spi_SequenceConfigType s_seqs[16];

/* the application's Spi configuration: the generated one with its end notifications, DMA on or off */
static void make_config(boolean dma)
{
    Spi_SequenceType i;
    s_cfg = Spi_Config;
    for (i = 0u; i < Spi_Config.SequenceCount && i < 16u; i++) s_seqs[i] = Spi_Config.Sequences[i];
    s_seqs[SpiConf_SpiSequence_TcanSeq].EndNotification = Comms_End_TcanSeq;
    s_seqs[SpiConf_SpiSequence_PairSeq].EndNotification = Comms_End_PairSeq;
    s_seqs[SpiConf_SpiSequence_CSeq].EndNotification = Comms_End_CSeq;
    s_seqs[SpiConf_SpiSequence_PairBurstSeq].EndNotification = Comms_End_PairBurstSeq;
    s_cfg.Sequences = s_seqs;
    s_cfg.DmaEnable = dma;
}

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetSpiBench(&Bench_Config);
    Vmcu_Reset();
    Vmcu_SetEventHook(NULL);
}

/* main.c's start-up before Comms_Init: the pins in their function, RST and SYNC outputs low, nINT an input, Spi_Init */
static void app_start(boolean dma)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8_t n;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    for (n = 0u; n < 3u; n++) SpiTest_PinFunction(m->cs[cb->cs[n]], m->csAlt[cb->cs[n]]);
    SpiTest_PinInput(m->miso);
    for (n = 0u; n < cb->netCount; n++) {
        if (cb->nets[n].kind == VMCU_NET_L9966_RST || cb->nets[n].kind == VMCU_NET_L9966_SYNC) SpiTest_PinGpioOut(cb->nets[n].pin, 0);
        else if (cb->nets[n].kind == VMCU_NET_TCAN_NINT) SpiTest_PinInput(cb->nets[n].pin);
    }
    make_config(dma);
    Spi_Init(&s_cfg);
}

static void up(boolean dma)
{
    app_start(dma);
    EXPECT_EQ(Comms_Init(), E_OK);
}

/* ---- what the wire and the app report ---- */
typedef struct { int cs; unsigned bits; unsigned long mosi; unsigned long long t0; } WireFrame;
static WireFrame s_wire[64];
static int s_frames;
static char s_job[64][256];
static int s_jobs;

static unsigned long long field(const char *line, const char *key)
{
    const char *p = strstr(line, key);
    return p == NULL ? 0ull : strtoull(p + strlen(key), NULL, 10);
}

static void hook(const char *line)
{
    if (strstr(line, "\"type\":\"spi\"") != NULL && s_frames < 64) {
        WireFrame *f = &s_wire[s_frames++];
        f->cs = (int)strtol(strstr(line, "\"cs\":") + 5, NULL, 10);
        f->bits = (unsigned)field(line, "\"bits\":");
        f->mosi = (unsigned long)field(line, "\"mosi\":");
        f->t0 = field(line, "\"t0\":");
    } else if (strstr(line, "\"type\":\"job\"") != NULL && s_jobs < 64) {
        strncpy(s_job[s_jobs], line, sizeof s_job[0] - 1u);
        s_job[s_jobs][sizeof s_job[0] - 1u] = '\0';
        s_jobs++;
    }
}
static void watch(void) { s_frames = s_jobs = 0; Vmcu_SetEventHook(hook); }

/* the job events of an item, oldest first: index k */
static const char *job_of(const char *item, int k)
{
    char key[64];
    int i;
    snprintf(key, sizeof key, "\"item\":\"%s\"", item);
    for (i = 0; i < s_jobs; i++) if (strstr(s_job[i], key) != NULL && k-- == 0) return s_job[i];
    return NULL;
}

static Comms_StatsType stats(void)
{
    Comms_StatsType s;
    Comms_GetStats(&s);
    return s;
}

/* n ticks of the 10 ms task: the start of the due items, then time until the next tick */
static void run_ticks(unsigned n)
{
    unsigned i;
    for (i = 0u; i < n; i++) {
        Comms_MainFunction();
        Vmcu_RunFor(10u * MS);
    }
}

static void all_items_met_the_requirements(unsigned ticks)
{
    Comms_StatsType s = stats();
    unsigned i;
    for (i = 0u; i < COMMS_ITEM_COUNT; i++) {
        unsigned due = (ticks + Comms_ItemPeriodMs((uint8)i) / 10u - 1u) / (Comms_ItemPeriodMs((uint8)i) / 10u);
        EXPECT_EQ(s.item[i].started, due);
        EXPECT_EQ(s.item[i].done, due);
        EXPECT_EQ(s.item[i].late, 0u);
        EXPECT_EQ(s.item[i].failed, 0u);
        EXPECT_EQ(s.item[i].missed, 0u);
        EXPECT_TRUE(s.item[i].maxLatencyNs > 0u && s.item[i].maxLatencyNs <= Comms_ItemDeadlineUs((uint8)i) * 1000u);
    }
}

/* ---------------------------------------------------------------- the table and the start-up */
static void the_table_is_the_requirements_page_table(void)
{
    EXPECT_EQ(COMMS_ITEM_COUNT, 4u);
    EXPECT_TRUE(strcmp(Comms_ItemName(COMMS_ITEM_tcan_status), "tcan_status") == 0);
    EXPECT_EQ(Comms_ItemPeriodMs(COMMS_ITEM_tcan_status), 10u);
    EXPECT_EQ(Comms_ItemDeadlineUs(COMMS_ITEM_tcan_status), 1000u);
    EXPECT_TRUE(strcmp(Comms_ItemName(COMMS_ITEM_l9966_c_inputs), "l9966_c_inputs") == 0);
    EXPECT_EQ(Comms_ItemPeriodMs(COMMS_ITEM_l9966_adc), 100u);
    EXPECT_EQ(Comms_ItemDeadlineUs(COMMS_ITEM_l9966_adc), 2000u);
    EXPECT_TRUE(strcmp(Comms_ItemName(COMMS_ITEM_COUNT), "") == 0);
}

static void init_brings_the_board_up_and_starts_the_sequencer_and_the_load_windows(void)
{
    Vmcu_LoadStats l;
    uint8_t i;
    app_start(TRUE);
    EXPECT_EQ(Comms_Init(), E_OK);
    EXPECT_TRUE(stats().up);
    for (i = 0u; i < 3u; i++) EXPECT_EQ(DevL9966_Mode(i), L9966_MODE_NORMAL);
    for (i = 0u; i < 2u; i++) {   /* the pair measures IO1 over and over; its results were copied */
        EXPECT_TRUE((DevL9966_Reg(i, L9966_REG_SQNCR_CTRL) & L9966_EU1_EN) != 0u);
        EXPECT_EQ(DevL9966_Reg(i, L9966_REG_SQNCR_CMD(1)) & (0xFu << L9966_NXT_PC_SHIFT), 1u << L9966_NXT_PC_SHIFT);
        EXPECT_TRUE((DevL9966_Reg(i, L9966_REG_SQNCR_RESULT(1)) & L9966_NEW_RESULT) != 0u);
    }
    EXPECT_EQ(Vmcu_WarnCount(), 0u);   /* the switch inputs are set up before DIG_IN_STAT is read */
    Vmcu_LoadGet(&l);
    EXPECT_EQ(l.windows, 0u);          /* the windows begin at Comms_Init ... */
    Vmcu_RunFor(10u * MS);
    Vmcu_LoadGet(&l);
    EXPECT_EQ(l.windows, 1u);
    EXPECT_EQ(l.busPctMaxX100, 0u);    /* ... and the start-up traffic is not in them */
}

/* M3d: the dashboard's SPI tab learns the table, the budgets and the mode from one comms event */
static char s_comms[700];
static int s_commsN;
static void comms_hook(const char *line)
{
    if (strstr(line, "\"type\":\"comms\"") == NULL) return;
    strncpy(s_comms, line, sizeof s_comms - 1u);
    s_comms[sizeof s_comms - 1u] = '\0';
    s_commsN++;
}

static void init_emits_the_comms_event_with_the_table_and_budgets(void)
{
    boolean dma;
    for (dma = FALSE; dma <= TRUE; dma++) {
        const char *a, *b, *c, *d;
        app_start(dma);
        s_commsN = 0;
        Vmcu_SetEventHook(comms_hook);
        EXPECT_EQ(Comms_Init(), E_OK);
        Vmcu_SetEventHook(NULL);
        EXPECT_EQ(s_commsN, 1);
        EXPECT_TRUE(strstr(s_comms, "\"windowMs\":10,\"busBudgetPct\":30.00,\"spiIsrBudgetPct\":5.00,") != NULL);
        a = strstr(s_comms, "{\"name\":\"tcan_status\",\"seq\":\"TcanSeq\",\"periodMs\":10,\"deadlineNs\":1000000}");
        b = strstr(s_comms, "{\"name\":\"l9966_inputs\",\"seq\":\"PairSeq\",\"periodMs\":10,\"deadlineNs\":1000000}");
        c = strstr(s_comms, "{\"name\":\"l9966_c_inputs\",\"seq\":\"CSeq\",\"periodMs\":10,\"deadlineNs\":1000000}");
        d = strstr(s_comms, "{\"name\":\"l9966_adc\",\"seq\":\"PairBurstSeq\",\"periodMs\":100,\"deadlineNs\":2000000}");
        EXPECT_TRUE(a != NULL && b != NULL && c != NULL && d != NULL && a < b && b < c && c < d);   /* table order */
        if (!dma) setup();   /* a fresh bench for the DMA round */
    }
}

static void a_board_that_does_not_answer_stops_the_comms_with_a_warning(void)
{
    app_start(TRUE);
    Vmcu_SetSpiBench(NULL);   /* no chip on the wire */
    EXPECT_EQ(Comms_Init(), E_NOT_OK);
    EXPECT_EQ(stats().up, FALSE);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Comms_MainFunction();     /* does nothing */
    EXPECT_EQ(stats().item[COMMS_ITEM_tcan_status].started, 0u);
}

/* ---------------------------------------------------------------- the schedule */
static void the_first_tick_starts_every_item_in_table_order(void)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    int i, seenTcan = -1, seenPair = -1, seenC = -1;
    up(TRUE);
    watch();
    Comms_MainFunction();
    EXPECT_EQ(stats().item[COMMS_ITEM_tcan_status].started, 1u);
    EXPECT_EQ(stats().item[COMMS_ITEM_l9966_inputs].started, 1u);
    EXPECT_EQ(stats().item[COMMS_ITEM_l9966_adc].started, 1u);
    EXPECT_EQ(stats().item[COMMS_ITEM_l9966_c_inputs].started, 0u);   /* waits for the IB channel it shares with the pair item */
    Vmcu_RunFor(1u * MS);
    EXPECT_EQ(stats().item[COMMS_ITEM_l9966_c_inputs].started, 1u);
    for (i = 0; i < s_frames; i++) {
        if (s_wire[i].cs == cb->cs[0] && seenTcan < 0) seenTcan = i;
        if (s_wire[i].cs == cb->cs[1] && seenPair < 0) seenPair = i;
        if (s_wire[i].cs == cb->cs[2] && seenC < 0) seenC = i;
    }
    EXPECT_TRUE(seenTcan >= 0 && seenTcan < seenPair);
    EXPECT_TRUE(seenPair >= 0 && seenC > seenPair);
    EXPECT_EQ(s_wire[seenTcan].bits, 16u);
    EXPECT_EQ(s_wire[seenTcan].mosi >> 9, 0x51u);                     /* INT_1, a read */
    EXPECT_EQ(s_wire[seenPair].bits, 32u);
    EXPECT_EQ((s_wire[seenPair].mosi >> 20) & 0xFFu, 0xE0u);          /* DIG_IN_STAT */
    EXPECT_EQ((s_wire[seenPair].mosi >> 30) & 1u, (unsigned long)(cb->ctrlCfgHigh[0] ? 1u : 0u));   /* chip A */
    EXPECT_EQ(s_wire[seenC].bits, 32u);
    EXPECT_EQ((s_wire[seenC].mosi >> 20) & 0xFFu, 0xE0u);             /* C's own frame, not the pair's: the IB channel is shared */
    EXPECT_EQ((s_wire[seenC].mosi >> 30) & 1u, (unsigned long)(cb->ctrlCfgHigh[2] ? 1u : 0u));   /* chip C */
    Vmcu_SetEventHook(NULL);
}

static void the_items_run_at_their_periods_and_take_their_registers_in_turn(void)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    int i, tcan = 0;
    unsigned long regs[3] = { 0, 0, 0 };
    up(TRUE);
    watch();
    run_ticks(21u);
    all_items_met_the_requirements(21u);
    EXPECT_EQ(stats().item[COMMS_ITEM_tcan_status].started, 21u);
    EXPECT_EQ(stats().item[COMMS_ITEM_l9966_adc].started, 3u);   /* ticks 0, 10 and 20 */
    for (i = 0; i < s_frames && tcan < 3; i++) {
        if (s_wire[i].cs == cb->cs[0]) regs[tcan++] = s_wire[i].mosi >> 9;
    }
    EXPECT_EQ(regs[0], 0x51u);   /* INT_1, INT_2, INT_3 in turn */
    EXPECT_EQ(regs[1], 0x52u);
    EXPECT_EQ(regs[2], 0x53u);
    Vmcu_SetEventHook(NULL);
}

static void the_adc_item_bursts_the_results_of_the_pair(void)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    int i, first = -1, n = 0;
    up(TRUE);
    watch();
    Comms_MainFunction();
    Vmcu_RunFor(1u * MS);
    for (i = 0; i < s_frames; i++) {
        if (s_wire[i].cs == cb->cs[1] && s_wire[i].bits == 16u) { if (first < 0) first = i; n++; }
    }
    EXPECT_TRUE(first >= 0);
    EXPECT_EQ((s_wire[first].mosi >> 4) & 0xFFu, 0xE1u);   /* SQNCR_RESULT_1 */
    EXPECT_EQ((s_wire[first].mosi >> 12) & 1u, 0u);        /* CLK_MON = 0: a burst */
    EXPECT_EQ((unsigned)n, (unsigned)Spi_Config.Channels[SpiConf_SpiChannel_L9966Burst].Length);   /* the instruction word and one word per register */
    Vmcu_SetEventHook(NULL);
}

/* ---------------------------------------------------------------- latency, deadline, missed */
static void every_sequence_end_emits_a_job_event_with_its_latency(void)
{
    const char *j;
    up(TRUE);
    watch();
    Comms_MainFunction();
    Vmcu_RunFor(1u * MS);
    EXPECT_EQ(s_jobs, 4);
    j = job_of("tcan_status", 0);
    EXPECT_TRUE(j != NULL);
    if (j != NULL) {
        unsigned long long t = field(j, "\"t\":"), lat = field(j, "\"latencyNs\":");
        EXPECT_TRUE(strstr(j, "\"result\":\"ok\"") != NULL);
        EXPECT_EQ(field(j, "\"seq\":"), (unsigned long long)SpiConf_SpiSequence_TcanSeq);
        EXPECT_EQ(field(j, "\"deadlineNs\":"), 1000000ull);
        EXPECT_TRUE(lat > 0ull && lat < 1000000ull);
        EXPECT_TRUE(t > lat);   /* the end is after the start, which is at the tick */
        EXPECT_EQ(stats().item[COMMS_ITEM_tcan_status].maxLatencyNs, (uint32)lat);
    }
    j = job_of("l9966_c_inputs", 0);
    EXPECT_TRUE(j != NULL);
    if (j != NULL) {   /* the deadline of the item that waited for the shared channel runs from the tick, so queueing counts */
        EXPECT_TRUE(field(j, "\"latencyNs\":") > field(job_of("l9966_inputs", 0), "\"latencyNs\":"));
    }
    Vmcu_SetEventHook(NULL);
}

/* the 10 ms task runs again before the bus had time to finish: the sequences are still pending, not hung (the hang timeout is 1 ms at least), so the
 * second tick counts the due items missed and queues nothing behind them */
static void a_sequence_still_pending_at_the_next_tick_is_missed_not_queued_again(void)
{
    Comms_StatsType s;
    up(FALSE);
    watch();
    Comms_MainFunction();
    Comms_MainFunction();
    s = stats();
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].started, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].missed, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_inputs].missed, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_c_inputs].missed, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_adc].missed, 0u);   /* not due yet */
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].failed, 0u);
    EXPECT_TRUE(job_of("tcan_status", 0) != NULL && strstr(job_of("tcan_status", 0), "\"result\":\"missed\"") != NULL);
    Vmcu_RunFor(10u * MS);   /* the sequences were fine: they end and the items meet the requirements */
    s = stats();
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].done, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].failed, 0u);
    EXPECT_NO_DET();
    Vmcu_SetEventHook(NULL);
}

/* ---------------------------------------------------------------- configurations */
static void interrupt_mode_with_dma_meets_the_requirements(void)
{
    Vmcu_LoadStats l;
    up(TRUE);
    run_ticks(30u);
    all_items_met_the_requirements(30u);
    Vmcu_LoadGet(&l);
    EXPECT_TRUE(l.windows >= 29u);
    EXPECT_TRUE(l.busPctMaxX100 > 0u && l.busPctMaxX100 < 3000u);
    EXPECT_TRUE(l.spiIsrPctMaxX100 < 500u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_NO_DET();
}

static void interrupt_mode_without_dma_meets_the_requirements(void)
{
    Vmcu_LoadStats l;
    up(FALSE);
    run_ticks(30u);
    all_items_met_the_requirements(30u);
    Vmcu_LoadGet(&l);
    EXPECT_TRUE(l.busPctMaxX100 > 0u && l.busPctMaxX100 < 3000u);
    EXPECT_TRUE(l.spiIsrPctMaxX100 < 500u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_NO_DET();
}

/* ---------------------------------------------------------------- faults */
static void slow_isr(void) { Vmcu_RunFor(3u * MS); }

/* an ISR with a lower priority than the Spi's is running when the sequences are started: the Spi interrupts wait behind it */
static void a_long_isr_in_front_of_the_spi_interrupts_makes_the_items_late(void)
{
    Comms_StatsType s;
    up(TRUE);
    Irq_Install(IRQ_STM0_SR0, slow_isr);
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE | 1u);
    Comms_MainFunction();
    Vmcu_RequestIrq(IRQ_STM0_SR0);
    Vmcu_RunFor(10u * MS);
    s = stats();
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].done, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].late, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_inputs].late, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_c_inputs].late, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_l9966_adc].late, 1u);
    EXPECT_TRUE(s.item[COMMS_ITEM_tcan_status].maxLatencyNs > 3u * 1000u * 1000u - 100u * 1000u);
}

/* a hung sequence (an RX or DMA end interrupt that never comes) is failed by the hang timeout of Spi_MainFunction_Handling, which the app calls at
 * every tick as the supervisor (M3a 5): the end notification runs, the item counts failed (not missed) and the DET runtime error appears */
static void hang_is_failed_by_the_supervision(boolean dma)
{
    Comms_StatsType s;
    up(dma);
    if (dma) VMCU_WRITE32(SRC->DMACH[Spi_Config.DmaRxChannel], Spi_Config.IrqPriority);   /* SRE off: the DMA end interrupt is not routed */
    else     VMCU_WRITE32(RX_NODE, Spi_Config.IrqPriority);                                /* SRE off: the QSPI RX node is not routed */
    run_ticks(2u);
    s = stats();
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].done, 0u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].started, 2u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].failed, 1u);
    EXPECT_EQ(s.item[COMMS_ITEM_tcan_status].missed, 0u);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_MAIN_FUNCTION_HANDLING, SPI_E_HARDWARE_ERROR);   /* 0x5A in the lab */
}

static void an_unrouted_dma_end_interrupt_fails_the_items_with_the_runtime_error(void) { hang_is_failed_by_the_supervision(TRUE); }
static void an_unrouted_rx_node_fails_the_items_with_the_runtime_error(void) { hang_is_failed_by_the_supervision(FALSE); }

static const Tlib_Case s_cases[] = {
    TLIB_CASE(18, the_table_is_the_requirements_page_table),
    TLIB_CASE(18, init_brings_the_board_up_and_starts_the_sequencer_and_the_load_windows),
    TLIB_CASE(18, init_emits_the_comms_event_with_the_table_and_budgets),
    TLIB_CASE(18, a_board_that_does_not_answer_stops_the_comms_with_a_warning),
    TLIB_CASE(18, the_first_tick_starts_every_item_in_table_order),
    TLIB_CASE(18, the_items_run_at_their_periods_and_take_their_registers_in_turn),
    TLIB_CASE(18, the_adc_item_bursts_the_results_of_the_pair),
    TLIB_CASE(18, every_sequence_end_emits_a_job_event_with_its_latency),
    TLIB_CASE(18, a_sequence_still_pending_at_the_next_tick_is_missed_not_queued_again),
    TLIB_CASE(18, interrupt_mode_with_dma_meets_the_requirements),
    TLIB_CASE(18, interrupt_mode_without_dma_meets_the_requirements),
    TLIB_CASE(18, a_long_isr_in_front_of_the_spi_interrupts_makes_the_items_late),
    TLIB_CASE(18, an_unrouted_dma_end_interrupt_fails_the_items_with_the_runtime_error),
    TLIB_CASE(18, an_unrouted_rx_node_fails_the_items_with_the_runtime_error),
};

const Tlib_Suite Suite_Comms = { "Comms", setup, s_cases, TLIB_COUNT(s_cases) };
