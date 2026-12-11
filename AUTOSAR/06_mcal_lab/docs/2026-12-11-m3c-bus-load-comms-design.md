# M3c: bus load, the Comms app, step 18 (AURIX)

Status: approved design (2026-12-11). Third of four M3 slices (M3a interrupt mode, M3b DMA, M3c bus load and the Comms
app, M3d the dashboard SPI tab). Replaces `2026-12-08-spi-lab-design.md` §9 and §10 and the checker's Interrupts, DMA
and Load rows of §8.5 for the real board. SPC58 has no SPI (R3b-2): it builds and runs without the Comms app.

## 1. Goal

The application talks to the board's chips over SPI on a fixed schedule (the Requirements page's traffic table). The
learner makes it meet every deadline and the bus budget **by configuration**: SPI clock, CS delays, DMA on or off,
interrupt priority and routing in `Mcal.arxml`, and an efficient driver. The checker predicts the bus load from the
configuration before anything runs; step 18 measures it.

On this board the real traffic is light: at sensible clocks it takes a few percent of the bus, and the ISRs a percent
or less. The budgets therefore fail on real configuration mistakes (a clock too slow to meet the deadlines, CS delays far too long,
routing that hangs jobs, deadlines missed), not on a good configuration. Amended during the build: no reachable SCLK
alone exceeds the 30 % bus budget on this board (reference about 0.28 %, slowest clock about 13 %); a slow clock fails
the deadlines instead, and the bus budget fails only with far more data per period. CPU load is measured and shown; it rarely
decides. The README says so.

## 2. The traffic table (fixed: every task uses these values verbatim)

`tools/traffic.py` (new, task B) holds the table; `app/Comms.h` (task C) holds the same values as C constants, and a
Python test (task C) checks that the two agree.

```python
TRAFFIC = [
    # name,          sequence,        period_ms, deadline_us, what it reads
    ("tcan_status",  "TcanSeq",       10,        1000, "TCAN2451 INT_1, INT_2, INT_3 (51h..53h)"),
    ("l9966_inputs", "PairSeq",       10,        1000, "L9966 DIG_IN_STAT (E0h) of the chip pair"),
    ("l9966_c_inputs", "CSeq",        10,        1000, "L9966 DIG_IN_STAT (E0h) of chip C"),
    ("l9966_adc",    "PairBurstSeq",  100,       2000, "L9966 ADC results of the chip pair (burst)"),
]
BUS_BUDGET_PCT = 30.0        # bus load in every 10 ms window, all CS lines together
SPI_ISR_BUDGET_PCT = 5.0     # virtual time in Spi and DMA ISRs, every 10 ms window
WINDOW_MS = 10
```

A deadline runs from the 10 ms tick that starts the period to the sequence's end notification. Every item calls
`Spi_AsyncTransmit` at the tick except `l9966_c_inputs`, which shares the IB channel `L9966Frame` with `l9966_inputs` and
is started from that sequence's end notification, so the time it waits counts against its deadline. Queueing on the one SPI
unit counts too (the wire order is tcan, pair, burst, C, not table order).

## 3. Measurement (task A)

### 3.1 Interfaces (`vmcu/vmcu.h`)

```c
typedef struct {
    uint32_t windows;              /* complete 10 ms windows since Vmcu_LoadReset */
    uint32_t busPctMaxX100;        /* highest bus load of a window, in 1/100 % */
    uint32_t busPctAvgX100;
    uint32_t isrPctMaxX100;        /* all ISRs */
    uint32_t spiIsrPctMaxX100;     /* Spi and DMA ISRs only */
} Vmcu_LoadStats;
void Vmcu_LoadReset(void);                    /* windows restart at the current virtual time */
void Vmcu_LoadGet(Vmcu_LoadStats *out);
void Vmcu_LoadBusy(int cs, uint64_t startNs, uint64_t endNs);   /* spi_wire.c: one frame's CS-active interval */
```

Flavour hook: `int VmcuF_IrqIsSpi(Irq_SourceType src)`; AURIX: the QSPI and DMA sources; SPC58: 0.

### 3.2 Behaviour (`vmcu/load.c`, new, shared)

- **Bus load** of a window: the time covered by the union of the frames' CS-active intervals (`t0` .. `t` of the
  `spi` event: lead, bits and trail; the idle gap after a frame is not counted) inside the window, divided by the window
  length; per CS line and in total. A frame that spans a window boundary is split.
- **ISR time**: the virtual time between the entry and the return of each ISR call in `vmcu.c`'s dispatch, split into
  all ISRs and Spi/DMA ISRs (`VmcuF_IrqIsSpi`).
- Windows are 10 ms, aligned at the last `Vmcu_LoadReset` (or the start of the run). Once virtual time passes a
  window's end (at the latest at the end of the run), the window is closed: it updates the stats and emits
  `{"type":"load","t":<window end>,"windowNs":10000000,"busPct":x.xx,"busPctCs":{"<cs>":x.xx,...},"isrPct":x.xx,"spiIsrPct":x.xx}`
  (percent with two decimals; `busPctCs` lists only lines with traffic).
- `Vmcu_Reset` and a power cycle restart the windows (no window spans a reset).
- `meta`/dashboards: unchanged (the dashboard ignores the new events until M3d; check it).
- Tests (`tests/test_load.c`, new, both flavours where meaningful): one frame in a window; overlapping frames counted
  once; a frame across a boundary; per-CS split; ISR time of a slow ISR; Spi vs other ISRs; reset; the `load` event.

## 4. Checker, snapshot, Requirements page (task B)

- **Requirements page** (`tools/datasheet.py`) §4 "SPI traffic": the table of §2 (item, what it reads with the chip
  data-sheet citation for each register, as BoardUp.c cites them, sequence, period, deadline) and the two budgets, with
  the deadline definition and the §1 note that the traffic is light.
- **Snapshot** (`tools/snapshot/main.c`): after its sync rounds it calls `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` (as
  the Comms app does) and records `"asyncMode":"interrupt"` (or the `Std_ReturnType` failure), so the SRC routing is in
  the snapshot.
- **Rule "Interrupt routing"** (snapshot): with `SpiLabDmaEnable` false: `SRC_QSPI<n>RX` has `SRE` = 1, `TOS` = 0,
  `SRPN` = `SpiLabIrqPriority`; with it true: `SRC_QSPI<n>TX` and `RX` have `SRE` = 1, `TOS` = 1 and `SRPN` = the TX and
  RX channel; `SRC_DMACH<rx>` has `SRE` = 1, `TOS` = 0, `SRPN` = `SpiLabIrqPriority`; `GLOBALCON1` has `RXEN` (and
  `TXEN` with DMA). Cite MCU §4 and §5. A mismatch names the layer as the other rules do (driver if the ARXML is
  right).
- **Rule "Bus load estimate"** (ARXML, and the image when given): per traffic item, frames from the sequence's jobs and
  channels (`SpiIbNBuffers` or `SpiEbMaxLength` frames of `SpiDataWidth` bits), frame time = lead + bits / real SCLK +
  trail with the real values the device rules already compute; per 10 ms window the sum over the items of that window
  (the 100 ms item counted in its window), against `BUS_BUDGET_PCT`. The finding shows the estimate (it is not a hidden
  expected value) and the budget; over budget is an error. A deadline estimate is not made.
- Tests: the page shows §4; the snapshot has `asyncMode`; routing rule ok/mismatch in both modes; the estimate ok on the
  reference configuration (about 0.28 %), rising with a slower SCLK, and an error over budget (a slow clock with a long
  EB burst). No reachable SCLK alone breaks 30 % on this board (the slowest gives about 13 %): a slow clock fails the
  deadlines first (§5).

## 5. Comms app and step 18 (task C, after A and B)

- `app/Comms.c`, `app/Comms.h` (built only when `BENCH_HAS_SPI`):
  - `Std_ReturnType Comms_Init(void)`: `BoardUp_Init` (as step 13; the TCAN watchdog stays off), starts the L9966
    sequencer the ADC item reads (the way BoardUp/the step 12 tests do), sets `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)`
    (DMA when `SpiLabDmaEnable`), then `Vmcu_LoadReset()`; E_NOT_OK stops the app's comms with a warning.
  - `void Comms_MainFunction(void)` from `App_Gpt10msNotification`: first calls `Spi_MainFunction_Handling` (supervision, see below), then
    starts the due items in table order with `Spi_SetupEB`/IB writes and `Spi_AsyncTransmit`, except CSeq, which is
    started from PairSeq's end notification (shared IB channel); an item whose previous sequence is still pending is
    not started and counts as **missed**.
  - The sequence end notifications record each latency and emit
    `{"type":"job","t":..,"item":"<name>","seq":n,"result":"ok"|"failed"|"missed","latencyNs":..,"deadlineNs":..}`.
  - `Comms_GetStats` (counts per item: done, late, failed, missed, max latency) for tests.
  - `App.c`/`main.c`: `Comms_Init` after `App_Init`'s drivers, the app calls `Spi_MainFunction_Handling` every
    10 ms as the supervisor of the hang timeout (M3a section 5): in interrupt mode it starts and reads no frame and only
    fails a sequence whose frame never ended, so its end notification runs, the item counts **failed** and the DET
    runtime error `SPI_E_HARDWARE_ERROR` (lab value 0x5A) appears. The app never polls frames. The README says why.
- Step 18 `[18] App comms_meet_requirements` in `tools/build.py`, run like step 15 (its own build directory
  `build/aurix/step18/`): build the app (learner: the learner's drivers and `config/aurix/Mcal.arxml`; `--ref`: the
  reference drivers and the fixture moved onto the board), run 1000 ms of virtual time with events, and pass when
  every item has at least one ok sequence, no item is late, failed or missed, and every `load` window is within both
  budgets. The FAIL line names the item and its worst latency against the deadline, or the window and its percentage,
  and points at `check_config.py` for the estimate.
- Tests: `tests/test_comms_aurix.c` (C, group "Comms"): the schedule (items started per period in table order), latency
  and deadline accounting, missed when still pending, DMA and interrupt mode both meet the requirements on the
  reference configuration; faults: the slowest SCLK the generator accepts (TCAN / 12, L9966 / 60) makes `l9966_c_inputs` late, a long
  lower-priority ISR makes every item late, a QSPI RX node or the DMA end interrupt unrouted fails the items with the
  runtime error (hang timeout, with and without DMA); "missed" is a task that runs again before the sequences ended. Python: `tools/traffic.py` agrees with `app/Comms.h`; step 18 pass on the reference build and
  fail on the slowest accepted clocks (late items).
- `build.py run --ref` gains the traffic: its summary line adds the comms counts; the new baseline is recorded in the
  README and the milestones doc. Dashboards stay green.
- README: exercise row 18, the traffic table pointer, the light-traffic note, the budget definitions.

## 6. Not in M3c

The dashboard SPI tab (logic analyzer, load panel, `job`/`load` events in it): M3d. Planted fault scenarios: M4. The
idle gap in the bus load; a deadline estimate in the checker; polling mode in the app.

## 7. Done when

Ref aurix passes on aurix-1, aurix-2, aurix-fx-q1 and seed 6 with steps 16, 17 and 18; `build.py seeds` 20/20; spc58
unchanged; unittest green; dashboards green; `build.py run --ref` shows the traffic with no missed or late item; the
checker clean on the four boards (step 15).
