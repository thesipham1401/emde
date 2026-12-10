# R3b-2: the switch-over: steps 9–12 on the TCAN2451 and L9966, step 13, LSBC/LEE25 retired

Status: decided on 2026-12-10. The user asked for all slices in one go, with the recommended option picked at each decision. Parent spec: `2026-12-09-real-board-design.md` §R3b. This slice follows R3b-1 (`2026-12-10-r3b1-chips-on-wire-design.md`).

## Decisions

- **D1, the TCAN watchdog in the app: a lab "watchdog jumper".** Once the TCAN2451 is on the app bench, nothing serves its watchdog. The door-lock app and the dashboard would reset at about 600 ms (initial long window).
  - `config/aurix/board.json` gains `"tcanWatchdogJumper": true` (default on). While it is on, the board holds the TCAN watchdog off from power-up.
  - The Board page and the README call it a lab development-board aid, not a TCAN2451 feature.
  - The step 13 tests run with the jumper off. BoardUp must then serve or disable the watchdog itself: one WD_CONFIG write in Standby gives WD_OFF.
- **D4, step 13 code location:** `mcal/include/BoardUp.h`, with `mcal/src/BoardUp.c` (the learner skeleton) and `mcal/reference/BoardUp.c`. The prefix is `BoardUp_`, because `Board_` belongs to vmcu/board.c.
  - The learner's `mcal/src/` gets only the **new** `BoardUp.c` skeleton and Spi skeleton comment changes. It never gets edits to the user's own `Port.c` / `aurix/Port_Hw.c`.
- **D5, the variant set is one MCU name:** `--variant aurix-2` or `seed:N:aurix`. The TCAN2451/L9966 facts are fixed constants, not variant files. A three-part spec gets a clear error naming the new form.
- **D6, SPC58 loses its SPI steps:** the DSPI model and the SPC58 Spi_Hw go; nothing is kept as untested dead code. SPC58 keeps steps 1–7.
- **D7, the L9966 pair:** one SpiExternalDevice for both chips, which the chip address in each frame tells apart.

## 1. Steps 9–12 switch (atomic, with D1)

- **Generator (gen_config):**
  - `SpiCsIdentifier` CS0..CS15 on AURIX.
  - Step 8 checks the three CS PortPins (cs.tcan, cs.l9966Pair, cs.l9966C) in place of cs0/cs1.
  - `expand()` and `refcfg` `PIN_CONTAINERS` use the three CS roles.
  - The variant rule "cs.tcan is SLSO0, cs.l9966Pair is SLSO1" goes. Slice 3's "distinct mod 8" stays.
- **Benches:** `bench_c` writes the chips' real wire lines into `Vmcu_ChipBoard.cs` and `sbcCs = eepromCs = VMCU_CS_NONE`.
- **The fixture SPI** in `tests/config/aurix/Mcal.arxml`:
  - Devices (values checked against the data sheets): Tcan (SPI mode 0, at most 4 MHz); L9966Pair (CPOL 0, CPHA 1, at most 10 MHz); L9966C.
  - Channels: a TCAN 16-bit IB frame, a TCAN 24-bit frame (two-byte access), an L9966 32-bit IB frame and an L9966 EB burst.
  - Jobs and sequences cover priorities, one interruptible sequence and end notifications.
  - `refcfg.device_values` comes from the fixed chip facts.
- **Reference `aurix/Spi_Hw.c`:** writes `ECON[CsId & 7u]`. Spi.h's "CsId 0 or 1" becomes 0..15.
- **Tests:** `tests/test_spi.c` → `tests/test_spi_aurix.c` (AURIX only). Its fixture releases RST through raw pin writes and waits the L9966 PB time from the data sheet.
  - Step 9: SSOC enables the three lines.
  - Step 10: one synchronous frame reads the TCAN2451 DEVICE_ID.
  - Step 11: the pair is told apart by chip address (10b/11b); an L9966 burst read; a TCAN 24-bit frame; EB/IB/default data.
  - Step 12: priorities, an interruptible sequence, cancel, and notifications across TCAN and L9966 sequences.

## 2. LSBC and LEE25 retired

- **Delete:** `vmcu/dev_sbc.c`, `vmcu/dev_eeprom.c`, their prototypes/constants in `spi_wire.h`, the `sbc`/`eeprom`/`sbcCs`/`eepromCs` fields of `Vmcu_SpiBench`, `tests/test_dev_sbc.c`, `tests/test_dev_eeprom.c`, `devices/sbc/`, `devices/eeprom/`, and the LSBC/LEE25 pages.
- `tests/spi_test.h` `SpiTest_Bench` becomes chip-less.
- `test_qspi_aurix.c` is retargeted to the TCAN2451 (DEVICE_ID, CPHA against mode 0, a short idle sets SPIERR) and the L9966.
- **Requirements page:**
  - the SBC/EEPROM traffic goes;
  - the board-chip section from slice 3 stays;
  - the TCAN watchdog service requirement is added (window from the TCAN2451 data sheet), with a note on the jumper.

## 3. SPC58 SPI retirement

- **Remove:**
  - the SPC58 steps 9–12 cases (via the rename above);
  - the SPC58 step 8 check;
  - `tests/test_dspi_spc58.c`;
  - `vmcu/spc58/dspi.c`/`dspi.h` and their hooks/register descriptions in spc58 regs/meta/model;
  - `mcal/reference/spc58/Spi_Hw.c` and `mcal/src/spc58/Spi_Hw.c` (an untouched learner skeleton, not the user's work; check before deleting that it differs from the reference only as a skeleton should);
  - the Spi module and SPI PortPins in `config/spc58/Mcal.arxml` and `tests/config/spc58/Mcal.arxml`;
  - `devices/mcu/spc58-*.json`, the SPC58 seeds and the format 1 MCU path;
  - the SPC58 data-sheet pages and the README's DSPI register sheet.
- `Spi.c` leaves the SPC58 build. The generator refuses a Spi module on SPC58 with `SPC58 has no SPI steps`.
- The SPC58 app gets a NULL bench pointer. `sheets --flavor spc58` reports that there is no SPI board. The dashboard serves no `/datasheet/` for SPC58, and its test is flavour-aware.
- **Keep:** the SIUL2/PIT/PLLDIG/MC_ME models, the steps 1–7 suites, Board_Cfg and the dashboard. `spi_wire.c` is shared and stays.

## 4. Step 13: board bring-up

- `BoardUp_Init()` / `BoardUp_Poll()` (reference) do the bring-up:
  - release RST through Dio;
  - wait the PB time and check each L9966 is in NORMAL;
  - drive SYNC;
  - serve or disable the TCAN watchdog;
  - poll nINT and read/clear the TCAN interrupt flags;
  - read each sensor kind through the L9966: DIG_IN for a switch, ADC for the NTC and the pot. Use the channels the L9966 model gives each kind.
- The learner skeleton returns `E_NOT_OK` with TODO comments.
- `tests/test_main.c` runs steps up to 13. The new `tests/test_boardup_aurix.c` has about 8 cases.
- README: exercise table rows 8–13 and §Configuration (CS0..CS15, BoardUp).

## Done when

- AURIX ref green; the AURIX learner build fails the steps that need learner code, including step 13. The user's own uncommitted `mcal/src` work may break the AURIX learner build; that is not ours.
- SPC58 ref and learner at their new counts, with no SPI.
- TCAN2451 and L9966 suites green.
- dashboards green.
- `--test-mcu` boards, seed 6 and `build.py seeds` green.
- the app runs its full 2000 ms with the jumper on.
- no wrong data-sheet fact.
- milestones doc and README updated.
