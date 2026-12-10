# R3b-1: the board's chips on the SPI wire, TCAN2451 nINT and nRST → ESR0

Status: decided on 2026-12-10. The user asked for all remaining slices in one go, with the recommended option picked at each decision. Parent spec: `2026-12-09-real-board-design.md` (§Board nets, §R3b). R3b is split in two:

- **R3b-1** (this spec) makes it possible for the board's chips to sit on the wire, and wires the TCAN2451's nets.
- **R3b-2** switches steps 9–12 over to these chips and retires LSBC/LEE25.

Every suite stays green after each slice.

**Why the split works.** Today the variant's `cs.tcan` is SLSO0 and `cs.l9966Pair` is SLSO1, the same lines LSBC and LEE25 use for steps 9–12. Putting the new chips on those lines now would corrupt the LSBC/LEE25 frames. So in R3b-1:

- the generated benches (app, fixture, learner) keep the chips **off** the wire and LSBC/LEE25 on lines 0 and 1, exactly as today;
- only the R3b-1 C tests build benches with the chips on the wire.

## 1. Sixteen CS lines and sentinels (vmcu)

- **`VMCU_SPI_CS_LINES` 16u** (`vmcu/vmcu.h`). BACON.CS is 4 bits and the wire line is the SLSO number. `spi_wire.c` needs no logic change; only its per-line arrays grow.
- **`VMCU_PIN_NONE` 0xFFFFu** marks an unused `cs[]`/`csAlt[]` entry of `Vmcu_SpiBenchMcu`. A 0 initializer would be P00.0. `bench_c` (tools/variants.py) and `tests/spi_test.h` emit 16 entries.
- **`VMCU_CS_NONE` 0xFFu** means "not on the wire". It is used for:
  - `Vmcu_SpiBench.sbcCs` and `eepromCs`, so a bench can be built without LSBC/LEE25;
  - the new `Vmcu_ChipBoard.cs[3]`.
- `SpiBench_Reset` skips a `VMCU_CS_NONE` device.
- QSPI keeps ECON[cs & 7]. Slice 3 already requires the three board CS lines to differ mod 8.

Tests:
- a frame with BACON.CS 12 reaches wire line 12 and uses ECON[4];
- an unused line with `VMCU_PIN_NONE` selects no chip;
- every existing suite unchanged.

## 2. board.c owns the wire; the INT must-fix

- `Vmcu_ChipBoard` gains `uint8_t cs[3]`: tcan, l9966Pair and l9966C wire lines, `VMCU_CS_NONE` = off the wire.
  - `Board_Reset` attaches each L9966 with `SpiWire_Add`: chips 0 and 1 on `cs[1]`, chip 2 on `cs[2]`. It does this when the line is not NONE, and remembers which chips are on the wire.
  - board.c is the only code that attaches its chips. `Board_Chip()` stays a test accessor.
- **The must-fix** (`Board_ProcessEvent`, vmcu/board.c ~139-152):
  - Today it skips a chip whose event has already run. The wire runs an on-wire chip's events first, so that chip's INT edge is never compared and no pin event is emitted.
  - New shape: first process the due events of off-wire chips only. Then, for every chip, compare its INT level with the last one seen, and likewise the TCAN's nINT and nRST (§3). Call `Vmcu_PinsChanged()` if any level changed.
  - `Board_NextEvent` skips on-wire chips, because the wire schedules them.
- `chip_board_c` writes `cs = { VMCU_CS_NONE, VMCU_CS_NONE, VMCU_CS_NONE }` in every generated bench. It also replaces the hard-coded L9966 count `3u` and `[0,1,2]` with the variant's own count.

Tests (`tests/test_board_aurix.c`), with a bench where `sbcCs` and `eepromCs` are NONE and the chips are on real lines:
- the pair on one line answers by chip address;
- chip C answers on its own line;
- **regression:** an on-wire conversion's INT pulse emits a pin event, with level 0 and then 1 after 16 µs;
- with `cs` NONE the chips still run their events off the wire.

## 3. TCAN2451 on the board: nINT and ESR0

- The board instantiates the TCAN2451 (`DevTcan_Init`) only when `cs[0]` is not NONE. In R3b-1 no generated bench does that. This keeps the TCAN watchdog (initial long window 600 ms, then a reset) out of the app and the dashboard until R3b-2 deals with it.
- **New net kinds:**
  - `VMCU_NET_TCAN_NINT`: CHIP_OUT, open drain, 10 kΩ board pull-up, read through `Board_PadLevel` like INT. With no TCAN it reads 1.
  - `VMCU_NET_TCAN_ESR0`: no MCU pin.
- **ESR0 moves out of the model.**
  - The TCAN2451 model stops calling `Vmcu_ExternalReset` itself. It exposes `DevTcan_Nrst()` (0 while in Restart) and `DevTcan_NrstCause()` (the text it passes today).
  - On a falling nRST, board.c's ESR0 net calls `Vmcu_ExternalReset("TCAN2451", cause)`. That is the path the spec's net table gives.
  - Restart after a wake does not reboot the ECU in the lab; that is R4.
- The `chips` / `chip` dashboard events gain a TCAN2451 entry (mode, nINT, nRST), and the chips panel shows it.

Tests:
- In `test_board_aurix`:
  - nINT goes low on an enabled interrupt flag;
  - nINT goes high after the W1C write over the wire;
  - nRST goes low at 600 ms, giving one external reset and a `reset` event;
  - with `cs[0]` NONE there is no TCAN.
- In `test_dev_tcan2451`, the `ResetCount` assertions become `DevTcan_Nrst()` / mode checks, plus a case for the cause text.
- One dashboard test for the TCAN row.

## 4. Tools: variant fields, nets, step 8, Board page

- Format 2 `board.pins` gains:
  - `tcanNint`: a pin of the table, may be input-only, not used twice;
  - `tcanNrst`: must be the literal `"ESR0"`. Error: `tcanNrst: only "ESR0" (the MCU reset input) is possible`. ESR0 is a dedicated pin and has no pin-table row.
- `aurix-1`, `aurix-2` and `aurix-fx-q1..q3` get a `tcanNint` pin chosen from free pins; the seeds draw one. A missing `tcanNint` is an error.
- `chip_nets` adds `TCAN_nINT` (kind INT, chip TCAN) and `TCAN_nRST → ESR0`. The generated `Vmcu_ChipBoard` nets carry both.
- Step 8 (`side_pin_problems`) checks nINT like an INT line: Dio input, DIO mode, pull NONE, a DioChannel. `refcfg` gives it a PortPin and a DioChannel.
- The Board page lists both nets and drops any "wired at the switch-over" note. The README's step 8 row mentions nINT.

Tests:
- variants: the new fields and errors;
- gen: a broken nINT configuration gives its message, and the reference configuration has no problem;
- datasheet: the Board page shows both nets;
- `build.py seeds` 20/20, and the 200-seed test still passes.

## Done when

- ref and learner suites at their counts plus the new tests;
- TCAN2451 and L9966 suites green;
- dashboards green;
- `--test-mcu aurix-2`, `aurix-fx-q1..q3`, seed 6 and `build.py seeds` all green;
- the app's `build.py run` output unchanged.
