# M3d: the dashboard SPI tab (AURIX)

Status: design (2026-12-11), decisions picked by the recommendation rule (the user asked for all slices without per-slice
check-ins). Last of four M3 slices (M3a interrupt mode, M3b DMA, M3c bus load and the Comms app, M3d the dashboard SPI tab).
Replaces `2026-12-08-spi-lab-design.md` §13 for the real board. SPC58 has no SPI (R3b-2): its page shows no SPI tab.

## 1. Goal

The learner sees the SPI traffic the way a logic analyzer and a bus monitor show it on a real bench: every CS window with
SCLK, MOSI and MISO, the words decoded per chip, timing violations in red, a trigger that stops on the interesting frame,
and next to it the bus load per CS against the budget, the ISR load and the latency of every traffic item against its
deadline. Nothing new is measured: the tab draws the `spi`, `load`, `job` and `dma` events the program already sends
(M1a, M3b, M3c), plus two small additions (§2).

## 2. Event additions

- **`spi` gains `"viol":<mask>`**: the timing problems of this frame, OR over the chips on its CS line:
  1 = CS idle before the window shorter than the chip's minimum (`SPIWIRE_SEL_IDLE_SHORT`), 2 = SCLK above the chip's
  maximum, 4 = CS lead below the minimum, 8 = CS trail below the minimum (the `SPIWIRE_VIOL_*` values), 16 = the master's
  CPOL/CPHA differs from the chip's mode (dashboard only; the chip models already handle the mismatch). 1 and 4 are set on
  the first frame of a window, 8 on the frame that ends it, 2 and 16 on every frame. The warnings stay as they are (once
  per line and chip); the mask is per frame, so the analyzer can mark every bad frame.
- **`comms`** (new, `app/Comms.c`, at the end of a successful `Comms_Init`):
  `{"type":"comms","t":..,"windowMs":10,"busBudgetPct":30.00,"spiIsrBudgetPct":5.00,
  "items":[{"name":"tcan_status","seq":"TcanSeq","periodMs":10,"deadlineNs":1000000},...]}` in table order. It carries no
  transfer mode: the app cannot tell which configuration the driver was started with (the tests start it with copies), so
  the page shows "DMA" once `dma` events arrive and "interrupt" otherwise. `app/Comms.h` gains `COMMS_WINDOW_MS 10u`,
  `COMMS_BUS_BUDGET_PCT_X100 3000u` and `COMMS_SPI_ISR_BUDGET_PCT_X100 500u`; `tests/test_traffic.py` checks them
  against `tools/traffic.py` as it checks the items.

## 3. `tools/spi_view.mjs` (new): the logic, shared by the page, the bridge and the tests

An ES module with no DOM code, so `node` tests it and the bridge reuses the statistics. Served by the bridge at
`GET /spi_view.mjs` (`text/javascript`, the only extra route).

- `violNames(mask)` → the names of the bits of §2 (`CS idle short`, `SCLK too fast`, `CS lead short`, `CS trail short`,
  `SPI mode differs`).
- `groupWindows(frames)` → CS windows: consecutive frames on one CS line, from the frame after one with `cont` 0 up to
  and including the next frame with `cont` 0. A window: `{cs, slave, t0, t1, frames, mosiBits, misoBits, viol, drivers}`
  with the bits in wire order (the frame's `lsb` applied), `viol` the OR of its frames, `drivers` the highest
  `misoDrivers`. An open window at the end of the list is returned with `open: true`.
- `frameTiming(frame, first)` → `{s, hp, cells:[{t0, t1, tSample}], edges:[t], end}`: the lab model's edge placement. The
  first SCLK edge is `tLeadNs` after the frame start when the frame opens its window (`first`), otherwise at the start;
  bit i has its leading edge at `s + 2i·hp` and its trailing edge at `s + (2i+1)·hp`. CPHA 0: a bit is valid from the
  trailing edge before it (the window start for bit 0) and sampled on its leading edge; CPHA 1: valid from its leading
  edge, sampled on its trailing edge.
- `decodeWindow(win, chips)` → `{chip, summary, fields:[{lane:'mosi'|'miso', bit0, bits, text, bad}], bad, notes}`
  per protocol, chosen by the slave name:
  - **TCAN2451** (8.3.9): MOSI byte 0 `ADDRESS[6:0] R/W` (1 = write), then one data byte, or two (BYTE_CNT = 1 or
    CRC_EN = 1: 24 bits; the third byte is labelled "data 2 / CRC", the page does not know the chip's SPI_CONFIG).
    MISO byte 0 is INT_GLOBAL (bits INT_1, INT_2, INT_3 named), then the read data (or the previous content on a
    write). Register names for the addresses BoardUp and Comms use (DEVICE_ID, SBC_CONFIG, VREG_CONFIG1, WD_CONFIG_1,
    INT_GLOBAL, INT_1..INT_3, SPI_CONFIG, CRC_CNTL). `bad`: a length other than 16 or 24; INT_GLOBAL.INT_3 set (the chip
    flagged an SPI or CRC error; the trigger in §4 uses it).
  - **L9966** (13.4): the window's bit stream in 16-bit words. MOSI word 0 is the instruction: chip address [15:14],
    W/R [13], CLK_MON [12] (1 = single frame, 0 = burst), register address [11:4], parity; each further word is data
    `[14:0]` with parity in [15]. The chip is the one on the line whose address (`chips` event) matches [15:14].
    MISO word 0: [13:9] = `10101b`, TRANS_F [8], the echoed address [7:0]; then the data words. In a burst the register
    address counts up per data word. Register names from the model's map (GEN_STATUS, DEV_ID, CURR_SRC_CTRL_x,
    SC_CONF, SC_RESULT, SQNCR_CMD_x, SQNCR_CTRL, SQNCR_RSLT_COPY_CMD, DIG_IN_STAT, SQNCR_RESULT_x, ...). `bad`: an even
    parity in a MOSI or MISO word, a chip address no chip on the line has, TRANS_F = 1 (the previous transfer was
    invalid), fewer than 32 bits, or a burst whose length is not a multiple of 16.
  - Anything else: the MOSI and MISO words in hex.
- `matchTrigger(kind, ev, ctx)` → the trigger time or null, for the kinds of §4.
- `JobTable`: `reset(items)`, `add(jobEvent)`, `rows()` → per item done, late, failed, missed, last and max latency,
  deadline, `bad` when anything is late, failed or missed. `LoadStats`: `reset()`, `add(loadEvent)`, `summary()` → windows,
  last, average and maximum bus load, maximum ISR and Spi ISR load, the CS lines seen. Both reset on a `comms` event (a new
  `Comms_Init`, which also restarts the load windows).
- `niceScale(max, budget)` → the y-axis top of a load chart: the next of 1, 2, 5 × 10^n above the larger of the data and a
  floor of 1 %; the budget line is drawn when it fits, otherwise the chart says "budget 30 % (off scale)". Recommended
  over a fixed 0–30 % axis: the reference traffic is 0.28 %, a flat line at the bottom would show nothing.
- `browserCandidates(platform, env, exists)` → the commands `--app` tries (§5).

## 4. The page

A tab bar in the header: **Board** (everything that is there now) and **SPI** (hidden on SPC58). The SPI tab:

- **Logic analyzer** (`<canvas>`): one lane per CS line seen (low while its window is open), SCLK, MOSI, MISO (dashed
  while no chip drives it, red where two drive it), and a decode lane with a box per window (red when `bad` or `viol`).
  Below ~3 px per bit the lanes draw bus boxes with the hex words instead of bits. Wheel = zoom about the pointer, drag =
  pan, buttons Live (follow the newest frame), Zoom to window (the last or selected window), − / +. Two cursors: click sets
  A, shift-click (or right-click) sets B, the bar shows Δt and 1/Δt. Hover shows the bit under the pointer.
- **Trigger** (single shot: arm, the first match stops the analyzer with the event 20 % from the left): any frame on CS n
  (one entry per line seen), a timing violation or MISO contention, TCAN2451 INT_GLOBAL.INT_3 (SPI/CRC error),
  L9966 TRANS_F or parity error, a DMA error event, a job that is late, failed or missed.
- **Decoded windows**: a table of the last 200 windows (time, CS, chip, MOSI decode, MISO decode, problems), newest on
  top, filter by CS; a click on a row zooms the analyzer to it and stops Live.
- **Load panel**: stacked bars of the bus load per CS for the last 100 windows (1 s) with the budget line; a second chart
  with the ISR and Spi ISR load and their budget; the transfer mode (DMA once `dma` events arrive), last / average / maximum.
- **Latency table**: one row per traffic item from `comms` (sequence, period, deadline, done, late, failed, missed, last,
  max, a bar of max against the deadline); a row is red when anything is late, failed or missed.
- The event log gains the kinds `job` and `dma` (off by default).

Storage on the page: the last 20 000 frames, 200 windows in the table, 100 load windows; everything resets on restart and
on a `comms` event (statistics only; frames stay).

## 5. Bridge (`tools/dashboard.mjs`, `tools/dashboard_state.mjs`)

- Remembers the `comms` event, the `JobTable` and `LoadStats` (from `spi_view.mjs`) and the last 4000 `spi`, 400 `job`,
  200 `load` and 200 `dma` events. The snapshot for a late page adds, after `history`: the `comms` event,
  `{"type":"spiStats","jobs":[rows],"load":{summary}}` and `{"type":"busHistory","events":[...]}` in arrival order. The
  page replays `busHistory` into the analyzer and charts without counting it again.
- `GET /spi_view.mjs`.
- `--app`: opens the page in an Edge or Chrome app window (`--app=<url>`): on Windows the first of
  `%ProgramFiles(x86)%` / `%ProgramFiles%` / `%LocalAppData%` `Microsoft\Edge\Application\msedge.exe` and
  `Google\Chrome\Application\chrome.exe` that exists, otherwise `cmd /c start "" <url>`; macOS `open -na "Microsoft Edge"
  --args --app=<url>`, then Chrome, then `open <url>`; Linux the first of `microsoft-edge`, `google-chrome`, `chromium` on
  the PATH, then `xdg-open`. A failed launch prints the URL.

## 6. Tests

- C: `tests/test_spi_wire.c` — the `spi` event carries `viol` 0 on a clean frame, 4 lead short, 8 trail short, 2
  overclock, 1 idle short, 16 mode mismatch, and the lead bit only on the window's first frame.
  `tests/test_comms_aurix.c` — `Comms_Init` emits one `comms` event with the four items in table order, the budgets, with
  and without DMA.
- Python: `tests/test_traffic.py` — the three new constants agree with `tools/traffic.py`.
- Node: `tests/test_spi_view.mjs` (new) — windows (single, `cont` bursts, an open window, two CS lines interleaved), timing
  (CPHA 0 and 1, the lead only on the first frame), TCAN2451 decode (read, write, 24 bits, INT_3 flagged, wrong length),
  L9966 decode (single read and write, burst with counting addresses, TRANS_F, parity errors, an unknown chip address,
  the chip picked by address on a shared line), viol names, each trigger kind, `JobTable` and `LoadStats` (counts, reset on
  `comms`), `niceScale`, `browserCandidates` with a fake file check.
- `tests/test_dashboard.mjs` (aurix): `/spi_view.mjs` served as JavaScript; a `comms` event with four items; `spi` events
  with `viol`; `load` and `job` events relayed; a late page gets `comms`, `spiStats` and `busHistory` with frames;
  the page has the SPI tab elements. SPC58: no `comms` or `spi` events, the tab is hidden by flavour.
- A headless Edge screenshot of the SPI tab on the reference build is looked at by hand once (not a test).

## 7. Not in M3d

Scenario-specific triggers and answer keys (M4); exporting captures; the SPC58 DSPI (retired); a measured deadline per job in
the analyzer beyond the latency table.

## 8. Done when

Ref aurix passes on aurix-1, aurix-2, aurix-fx-q1 and seed 6; spc58 unchanged; unittest green; `node tests/test_spi_view.mjs`
green; dashboards green on both flavours; the screenshot shows the analyzer, the decode table, the load panel and the
latency table filled from a live run.
