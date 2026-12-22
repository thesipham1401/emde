/* Comms.c - the application's SPI traffic: what the board's chips are asked every 10 ms and every 100 ms, started from the 10 ms
 * Gpt notification and never waited for (see Comms.h). One item is one sequence start, so one frame (or one burst) per period; an item
 * that reads several registers or chips takes them in turn: tcan_status INT_1, INT_2, INT_3; l9966_inputs chip A, chip B;
 * l9966_adc chip A, chip B, each in three bursts that cover SQNCR_RESULT_1..15.
 * Chip facts, each from a data sheet (section numbers are the data sheet's):
 *   TCAN2451-Q1 SLLSFO8C: 16-bit frame ADDRESS[6:0], R/W (1 = write), one data byte (8.3.9); INT_1 51h, INT_2 52h, INT_3 53h (9.1.64 to 9.1.66).
 *   L9966 DS12459 Rev 10: 32-bit in-frame protocol with odd parity on each 16-bit word, chip address in bit 14 of the instruction word, CLK_MON = 0
 *     for a burst: only the first instruction is sent while CS stays low (13.4, 13.5); DIG_IN_STAT E0h (16.27); SQNCR_CMD_x C1h..CFh (16.24):
 *     NXT_PC [6:3], PUP_DIV [2:1], R_VOLT_MEAS_SELECT [0]; SQNCR_CTRL D0h (16.25): EU1_EN [0], INIT_PC_EU1 [4:1]; SQNCR_RSLT_COPY_CMD DFh,
 *     a read copies the buffers to the results (9.2, Table 25); SQNCR_RESULT_x E1h..EFh (16.28). */
#include <stdio.h>
#include "Comms.h"

#if BENCH_HAS_SPI
#include "BoardUp.h"
#include "Spi.h"
#include "Dio.h"
#include "vmcu.h"

#define TICK_MS            10u
#define TCAN_INT_1         0x51u
#define L_CURR_SRC_CTRL_1  0x21u
#define L_DIG_IN_STAT      0xE0u
#define L_RESULT_FIRST     0xE1u
#define L_RESULT_LAST      0xEFu
#define L_SQNCR_CMD_1      0xC1u
#define L_SQNCR_CTRL       0xD0u
#define L_SQNCR_RSLT_COPY  0xDFu
#define L_CMD_LOOP_VOLT    ((1u << 3) | 1u)   /* line 1: ADC1 voltage, next line 1 (the unit keeps measuring) */
#define L_CTRL_EU1_LINE1   ((1u << 1) | 1u)   /* INIT_PC_EU1 = 1, EU1_EN */
#define L_EU1_RUN_US       100u               /* one start of the unit is over long before this */
#define L_PAIR_CHIPS       2u
#define L_C_CHIP           2u
#define BURST_MAX_WORDS    8u

typedef struct {
    Spi_SequenceType seq;
    uint16           periodMs;
    uint32           deadlineUs;
    const char      *name;
    const char      *seqName;
} ItemDefType;

#define COMMS_ITEM_DEF(n, s, p, d) { SpiConf_SpiSequence_##s, p, d, #n, #s },
static const ItemDefType s_def[COMMS_ITEM_COUNT] = { COMMS_ITEMS(COMMS_ITEM_DEF) };
#undef COMMS_ITEM_DEF

static void emit_comms(void);

static Comms_StatsType s_stats;
static boolean  s_pending[COMMS_ITEM_COUNT];    /* the item's sequence has been started (or is waiting to be) and has not ended */
static boolean  s_stopped;                      /* Comms_Stop (integration lab, I6): no item starts until Comms_Start */
static boolean  s_deferred[COMMS_ITEM_COUNT];   /* waiting for the IB channel of the item before it */
static uint64   s_startNs[COMMS_ITEM_COUNT];    /* start of the period the pending sequence belongs to */
static uint32   s_turn[COMMS_ITEM_COUNT];       /* sequences started so far: picks the register or chip */
static BoardUp_ConfigType s_board;
static Spi_DataBufferType s_burstTx[BURST_MAX_WORDS], s_burstRx[BURST_MAX_WORDS];

static boolean odd(uint32 w)
{
    uint8 n = 0u;
    w &= 0xFFFFu;
    while (w != 0u) { n = (uint8)(n + (w & 1u)); w >>= 1; }
    return (boolean)(n & 1u);
}

static uint16 l_instr(uint8 chip, boolean write, boolean single, uint8 reg)
{
    uint16 ins = (uint16)(0x8000u | ((uint16)(Bench_Config.chips->ctrlCfgHigh[chip] & 1u) << 14) | (write ? 0x2000u : 0u) |
                          (single ? 0x1000u : 0u) | ((uint16)reg << 4));
    return odd(ins) ? ins : (uint16)(ins | 1u);
}

static uint16 l_data(uint16 d)
{
    d &= 0x7FFFu;
    return odd(d) ? d : (uint16)(d | 0x8000u);
}

/* one 32-bit L9966 frame */
static Spi_DataBufferType l_frame(uint8 chip, boolean write, uint8 reg, uint16 data)
{
    return ((Spi_DataBufferType)l_instr(chip, write, TRUE, reg) << 16) | l_data(data);
}

static Std_ReturnType l_sync(uint8 chip, boolean write, uint8 reg, uint16 data)
{
    Spi_DataBufferType f = l_frame(chip, write, reg, data);
    if (Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &f) != E_OK) return E_NOT_OK;
    return Spi_SyncTransmit(chip < L_PAIR_CHIPS ? SpiConf_SpiSequence_PairSeq : SpiConf_SpiSequence_CSeq);
}

static void delay_us(uint32 us) { Vmcu_RunFor((uint64_t)us * 1000u); }

/* the MCU pin of the board net of the given kind that holds chip (any chip when chip is 0xFF) */
static boolean net_channel(uint8 kind, uint8 chip, Dio_ChannelType *ch)
{
    const Vmcu_ChipBoard *cb = Bench_Config.chips;
    uint8 n;
    for (n = 0u; n < cb->netCount; n++) {
        if (cb->nets[n].kind == kind && (chip == 0xFFu || (cb->nets[n].chips & (1u << chip)) != 0u) && cb->nets[n].pin != VMCU_PIN_NONE) {
            *ch = (Dio_ChannelType)cb->nets[n].pin;   /* a Dio channel is its pin ID in this lab */
            return TRUE;
        }
    }
    return FALSE;
}

static boolean fill_board(void)
{
    uint8 i;
    if (Bench_Config.chips == NULL_PTR) return FALSE;
    for (i = 0u; i < BOARDUP_CHIP_COUNT; i++) {
        if (!net_channel(VMCU_NET_L9966_RST, i, &s_board.Rst[i])) return FALSE;
        s_board.ChipAddr[i] = Bench_Config.chips->ctrlCfgHigh[i] ? 1u : 0u;
    }
    if (!net_channel(VMCU_NET_L9966_SYNC, 0u, &s_board.Sync) || !net_channel(VMCU_NET_TCAN_NINT, 0xFFu, &s_board.TcanNint)) return FALSE;
    s_board.TcanChannel = SpiConf_SpiChannel_TcanFrame;
    s_board.TcanSeq = SpiConf_SpiSequence_TcanSeq;
    s_board.L9966Channel = SpiConf_SpiChannel_L9966Frame;
    s_board.PairSeq = SpiConf_SpiSequence_PairSeq;
    s_board.CSeq = SpiConf_SpiSequence_CSeq;
    s_board.DelayUs = delay_us;
    return TRUE;
}

/* the sequencer of the chip pair measures IO1 over and over, and its results are copied once: the ADC item has something to read */
static Std_ReturnType start_sequencer(void)
{
    uint8 chip;
    for (chip = 0u; chip < L_PAIR_CHIPS; chip++) {
        if (l_sync(chip, TRUE, L_SQNCR_CMD_1, L_CMD_LOOP_VOLT) != E_OK) return E_NOT_OK;
    }
    /* the SYNC edge of BoardUp_Init started the unit at INIT_PC_EU1 = 0000b, which blocks it with EU1_EN still set, and a running unit takes
     * only a clearing write in SQNCR_CTRL (9.2.1): clear it first, then start it at line 1 */
    for (chip = 0u; chip < L_PAIR_CHIPS; chip++) {
        if (l_sync(chip, TRUE, L_SQNCR_CTRL, 0u) != E_OK) return E_NOT_OK;
    }
    for (chip = 0u; chip < L_PAIR_CHIPS; chip++) {
        if (l_sync(chip, TRUE, L_SQNCR_CTRL, L_CTRL_EU1_LINE1) != E_OK) return E_NOT_OK;
    }
    delay_us(L_EU1_RUN_US);
    for (chip = 0u; chip < L_PAIR_CHIPS; chip++) {
        if (l_sync(chip, FALSE, L_SQNCR_RSLT_COPY, 0u) != E_OK) return E_NOT_OK;
    }
    return E_OK;
}

/* a digital input must have its current source set up before DIG_IN_STAT is read: the read looks at every wired input at once, and a floating
 * one reads 0 V in the lab's L9966 model, which warns that the IO floats (the source is set in CURR_SRC_CTRL_x: 6.3 p.26, 16.5 Table 56 p.78). Every switch of the board gets its pull first (to BAT: pull-down SEL 100b, to GND: pull-up to VPRE SEL 001b, with the
 * comparator CTR 00b and the current CV 1, as BoardUp_ReadSwitch writes it: 16.5 Table 56), all of them before the first read. */
static Std_ReturnType setup_switches(void)
{
    uint8 n;
    for (n = 0u; n < Bench_Config.chips->sensorCount; n++) {
        const Vmcu_BoardSensor *s = &Bench_Config.chips->sensors[n];
        uint16 sel = s->arg != 0u ? 4u : 1u;
        if (s->kind == VMCU_SENSOR_SWITCH &&
            l_sync(s->chip, TRUE, (uint8)(L_CURR_SRC_CTRL_1 + s->io - 1u), (uint16)((1u << 6) | (3u << 4) | (sel << 1) | 1u)) != E_OK) return E_NOT_OK;
    }
    return E_OK;
}

static Std_ReturnType fail(const char *what)
{
    s_stats.up = FALSE;
    Vmcu_Warn("Comms: %s: the application runs without SPI traffic (see the Spi, Port and Dio configuration)", what);
    return E_NOT_OK;
}

Std_ReturnType Comms_Init(void)
{
    uint8 i;
    Comms_StatsType zero = { 0 };
    s_stats = zero;
    s_stopped = FALSE;
    for (i = 0u; i < COMMS_ITEM_COUNT; i++) { s_pending[i] = s_deferred[i] = FALSE; s_startNs[i] = 0u; s_turn[i] = 0u; }
    if (!fill_board()) return fail("the board has no RST, SYNC or nINT line to start the chips");
    if (Spi_GetStatus() == SPI_UNINIT) Spi_Init(&Spi_Config);
    if (Spi_GetStatus() == SPI_UNINIT) return fail("Spi_Init did not initialise the driver");
    if (BoardUp_Init(&s_board) != E_OK) return fail("BoardUp_Init failed (a chip does not answer: check the SPI pins, clock and CS timing)");
    if (setup_switches() != E_OK) return fail("the switch inputs of the L9966 could not be set up");
    if (start_sequencer() != E_OK) return fail("the L9966 sequencer could not be started");
    if (Spi_SetAsyncMode(SPI_INTERRUPT_MODE) != E_OK) return fail("Spi_SetAsyncMode(SPI_INTERRUPT_MODE) failed");
    s_stats.up = TRUE;
    Vmcu_LoadReset();   /* the load windows begin with the traffic */
    emit_comms();
    return E_OK;
}

/* the traffic table and the budgets, for the dashboard's SPI tab (M3d); the page tells DMA mode from the dma events it sees */
static void emit_comms(void)
{
    char items[512];
    size_t n = 0u;
    uint8 i;
    items[0] = '\0';
    for (i = 0u; i < COMMS_ITEM_COUNT && n < sizeof items; i++) {
        int k = snprintf(items + n, sizeof items - n, "%s{\"name\":\"%s\",\"seq\":\"%s\",\"periodMs\":%u,\"deadlineNs\":%llu}",
                         i ? "," : "", s_def[i].name, s_def[i].seqName, (unsigned)s_def[i].periodMs,
                         (unsigned long long)s_def[i].deadlineUs * 1000ull);
        if (k < 0) break;
        n += (size_t)k;
    }
    Vmcu_Emitf("{\"type\":\"comms\",\"t\":%llu,\"windowMs\":%u,\"busBudgetPct\":%u.%02u,\"spiIsrBudgetPct\":%u.%02u,\"items\":[%s]}",
               (unsigned long long)Vmcu_Now(), (unsigned)COMMS_WINDOW_MS,
               (unsigned)(COMMS_BUS_BUDGET_PCT_X100 / 100u), (unsigned)(COMMS_BUS_BUDGET_PCT_X100 % 100u),
               (unsigned)(COMMS_SPI_ISR_BUDGET_PCT_X100 / 100u), (unsigned)(COMMS_SPI_ISR_BUDGET_PCT_X100 % 100u), items);
}

static void emit_job(uint8 item, const char *result, uint64 latencyNs)
{
    Vmcu_Emitf("{\"type\":\"job\",\"t\":%llu,\"item\":\"%s\",\"seq\":%u,\"result\":\"%s\",\"latencyNs\":%llu,\"deadlineNs\":%llu}",
               (unsigned long long)Vmcu_Now(), s_def[item].name, (unsigned)s_def[item].seq, result, (unsigned long long)latencyNs,
               (unsigned long long)s_def[item].deadlineUs * 1000ull);
}

/* the data of the next sequence of the item, then Spi_AsyncTransmit; TRUE when it was started */
static boolean begin(uint8 item)
{
    uint32 n = s_turn[item];
    boolean ok;
    if (item == COMMS_ITEM_tcan_status) {
        Spi_DataBufferType f = (Spi_DataBufferType)(TCAN_INT_1 + n % 3u) << 9;   /* read: R/W = 0 */
        ok = Spi_WriteIB(SpiConf_SpiChannel_TcanFrame, &f) == E_OK;
    } else if (item == COMMS_ITEM_l9966_adc) {
        uint8 chip = (uint8)(n % L_PAIR_CHIPS), seg = (uint8)((n / L_PAIR_CHIPS) % 3u), first = (uint8)(L_RESULT_FIRST + 7u * seg), w;
        Spi_NumberOfDataType words = (Spi_NumberOfDataType)(Spi_Config.Channels[SpiConf_SpiChannel_L9966Burst].Length);
        uint8 regs = (uint8)(L_RESULT_LAST - first + 1u);   /* the last burst has only EFh */
        if (words > BURST_MAX_WORDS) words = BURST_MAX_WORDS;
        if (words < 2u) { ok = FALSE; }
        else {
            if (regs > words - 1u) regs = (uint8)(words - 1u);
            s_burstTx[0] = l_instr(chip, FALSE, FALSE, first);   /* a burst: the instruction word, then one empty data word per register */
            for (w = 1u; w <= regs; w++) s_burstTx[w] = l_data(0u);
            ok = Spi_SetupEB(SpiConf_SpiChannel_L9966Burst, s_burstTx, s_burstRx, (Spi_NumberOfDataType)(regs + 1u)) == E_OK;
        }
    } else {
        uint8 chip = item == COMMS_ITEM_l9966_c_inputs ? L_C_CHIP : (uint8)(n % L_PAIR_CHIPS);
        Spi_DataBufferType f = l_frame(chip, FALSE, L_DIG_IN_STAT, 0u);
        ok = Spi_WriteIB(SpiConf_SpiChannel_L9966Frame, &f) == E_OK;
    }
    s_turn[item]++;
    ok = ok && Spi_AsyncTransmit(s_def[item].seq) == E_OK;
    if (ok) s_stats.item[item].started++;
    return ok;
}

static void refused(uint8 item)
{
    s_pending[item] = FALSE;
    s_stats.item[item].failed++;
    emit_job(item, "failed", 0u);
}

static void item_end(uint8 item)
{
    uint64 latency;
    Comms_ItemStatsType *st = &s_stats.item[item];
    if (!s_pending[item] || s_deferred[item]) return;   /* not one of ours */
    latency = Vmcu_Now() - s_startNs[item];
    s_pending[item] = FALSE;
    if (Spi_GetSequenceResult(s_def[item].seq) == SPI_SEQ_OK) {
        st->done++;
        if (latency > (uint64)s_def[item].deadlineUs * 1000ull) st->late++;
        if (latency > st->maxLatencyNs) st->maxLatencyNs = (uint32)latency;
        emit_job(item, "ok", latency);
    } else {
        st->failed++;
        emit_job(item, "failed", latency);
    }
    /* l9966_c_inputs shares the IB channel L9966Frame with l9966_inputs, whose frame must be out before C's is written: it starts here */
    if (item == COMMS_ITEM_l9966_inputs && s_deferred[COMMS_ITEM_l9966_c_inputs]) {
        s_deferred[COMMS_ITEM_l9966_c_inputs] = FALSE;
        if (!begin(COMMS_ITEM_l9966_c_inputs)) refused(COMMS_ITEM_l9966_c_inputs);
    }
}

#define COMMS_END_DEF(n, s, p, d) void Comms_End_##s(void) { item_end(COMMS_ITEM_##n); }
COMMS_ITEMS(COMMS_END_DEF)
#undef COMMS_END_DEF

void Comms_MainFunction(void)
{
    uint8 i;
    uint64 now;
    if (!s_stats.up) return;
    /* the supervisor of the hang timeout (M3a 5): in interrupt mode this call starts and reads no frame, it only fails a sequence whose frame
     * never ended (a missing RX or DMA end interrupt), so its end notification runs and the item counts failed, not missed */
    Spi_MainFunction_Handling();
    now = Vmcu_Now();
    for (i = 0u; i < COMMS_ITEM_COUNT && !s_stopped; i++) {
        if ((s_stats.ticks % (s_def[i].periodMs / TICK_MS)) != 0u) continue;
        if (s_pending[i]) {   /* the last sequence has not ended: do not queue another one behind it */
            s_stats.item[i].missed++;
            emit_job(i, "missed", now - s_startNs[i]);
            continue;
        }
        s_pending[i] = TRUE;
        s_startNs[i] = now;
        if (i == COMMS_ITEM_l9966_c_inputs && s_pending[COMMS_ITEM_l9966_inputs]) {
            s_deferred[i] = TRUE;   /* see item_end */
        } else if (!begin(i)) {
            refused(i);
        }
    }
    s_stats.ticks++;
}

void Comms_GetStats(Comms_StatsType *Stats) { if (Stats != NULL_PTR) *Stats = s_stats; }

void Comms_Stop(void) { s_stopped = TRUE; }
void Comms_Start(void) { s_stopped = FALSE; }

boolean Comms_IsStopped(void)
{
    uint8 i;
    if (!s_stopped) return FALSE;
    for (i = 0u; i < COMMS_ITEM_COUNT; i++) if (s_pending[i]) return FALSE;
    return TRUE;
}
const char *Comms_ItemName(uint8 Item) { return Item < COMMS_ITEM_COUNT ? s_def[Item].name : ""; }
uint16 Comms_ItemPeriodMs(uint8 Item) { return Item < COMMS_ITEM_COUNT ? s_def[Item].periodMs : 0u; }
uint32 Comms_ItemDeadlineUs(uint8 Item) { return Item < COMMS_ITEM_COUNT ? s_def[Item].deadlineUs : 0u; }

#endif /* BENCH_HAS_SPI */
