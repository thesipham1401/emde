/* Comms.h - the application's SPI traffic (AURIX only: built when BENCH_HAS_SPI). The items below are the traffic table of
 * the Requirements page (§4) and of tools/traffic.py; a Python test checks that the two agree. One sequence per item, started
 * from the 10 ms Gpt notification in table order, never waited for: the Spi driver runs in interrupt mode (by DMA when the
 * configuration enables it) and the sequence end notification Comms_End_<Sequence> records the result and the latency.
 *
 * The application needs these end notifications in the configuration: SpiSeqEndNotification of each sequence is
 * Comms_End_<name of the sequence> (Comms_End_TcanSeq, Comms_End_PairSeq, Comms_End_CSeq, Comms_End_PairBurstSeq). */
#ifndef COMMS_H
#define COMMS_H

#include "Std_Types.h"
#include "Bench_Cfg.h"

#if BENCH_HAS_SPI

/* X(item name, sequence, period in ms, deadline in us): the deadline runs from the start of the item's period (the Spi_AsyncTransmit
 * call, or for an item that must wait for the IB channel of the item before it, the 10 ms tick) to the sequence end notification */
#define COMMS_ITEMS(X) \
    X(tcan_status,    TcanSeq,       10u,  1000u) \
    X(l9966_inputs,   PairSeq,       10u,  1000u) \
    X(l9966_c_inputs, CSeq,          10u,  1000u) \
    X(l9966_adc,      PairBurstSeq,  100u, 2000u)

/* the budgets of the Requirements page (§4, tools/traffic.py): bus load of all CS lines and time in the Spi and DMA ISRs, each in every
 * window of COMMS_WINDOW_MS; in 1/100 % */
#define COMMS_WINDOW_MS               10u
#define COMMS_BUS_BUDGET_PCT_X100     3000u
#define COMMS_SPI_ISR_BUDGET_PCT_X100 500u

#define COMMS_ITEM_ENUM(n, s, p, d) COMMS_ITEM_##n,
enum { COMMS_ITEMS(COMMS_ITEM_ENUM) COMMS_ITEM_COUNT };
#undef COMMS_ITEM_ENUM

typedef struct {
    uint32 started;         /* sequences started (Spi_AsyncTransmit returned E_OK) */
    uint32 done;            /* sequences that ended with SPI_SEQ_OK, late ones included */
    uint32 late;            /* of those, the ones that took longer than the deadline */
    uint32 failed;          /* ended with another result, or Spi_AsyncTransmit refused them */
    uint32 missed;          /* the period came round while the previous sequence was still pending: not started again */
    uint32 maxLatencyNs;    /* longest start-to-end time of a done sequence */
} Comms_ItemStatsType;

typedef struct {
    boolean             up;                          /* Comms_Init succeeded */
    uint32              ticks;                       /* Comms_MainFunction calls since Comms_Init */
    Comms_ItemStatsType item[COMMS_ITEM_COUNT];
} Comms_StatsType;

/* BoardUp_Init (the TCAN2451 watchdog stays off), starts the L9966 sequencer the ADC item reads, sets Spi_SetAsyncMode(
 * SPI_INTERRUPT_MODE) and ends with Vmcu_LoadReset(), so the 10 ms load windows begin here. Calls Spi_Init(&Spi_Config) first
 * unless the application has done it. E_NOT_OK, with a warning that names the step, when the board does not come up: the
 * application then runs without comms. */
Std_ReturnType Comms_Init(void);

/* From App_Gpt10msNotification, every 10 ms: starts the items that are due. Does nothing before a successful Comms_Init. */
void Comms_MainFunction(void);

void        Comms_GetStats(Comms_StatsType *Stats);

/* integration lab, I6 (BswM's user callouts): Comms_Stop starts no item any more (the ones in flight end normally); Comms_Start
 * starts them again from the next Comms_MainFunction; Comms_IsStopped is TRUE once stopped and no sequence is in flight (the
 * SPI is free: BoardUp_Sleep can use it). Comms_Init clears the stop. */
void        Comms_Stop(void);
void        Comms_Start(void);
boolean     Comms_IsStopped(void);
const char *Comms_ItemName(uint8 Item);
uint16      Comms_ItemPeriodMs(uint8 Item);
uint32      Comms_ItemDeadlineUs(uint8 Item);

/* the sequence end notifications named in the configuration (one per sequence of the table) */
#define COMMS_END_DECL(n, s, p, d) void Comms_End_##s(void);
COMMS_ITEMS(COMMS_END_DECL)
#undef COMMS_END_DECL

#endif /* BENCH_HAS_SPI */
#endif /* COMMS_H */
