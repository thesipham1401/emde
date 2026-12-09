# Real-board track, R3a-1 slice 1: QSPI array, sensor kinds, chips panel — design

Part of R3a-1 in `2026-12-09-real-board-design.md`. This slice covers three of its items: the QSPI array with `SpiLabModule`, the `ntc` and `pot` sensor kinds, and the dashboard chips panel. The rest of R3a-1 (TC33x and `aurix-2`, seeds, the full step 8 check, the Requirements page, retiring v1, the page refactor, the input-only pin flag, P12/P32) comes in later slices.

## Decisions

- Boards on QSPI1–3 are test-only fixture variants. `aurix-1` stays on QSPI0, so the learner's step 8 configuration does not change.
- `aurix-1` gains one NTC and one pot, so the Board page and the dashboard show every sensor kind on the board the learner runs.
- The TCAN2451 is not wired before R3b, so the chips panel shows the three L9966 only.
- The SPC58 flavour is unchanged: its `SpiLabModule` accepts only 0.
- The steps 9–12 fixture bench (LSBC on CS0, LEE25 on CS1) stays on QSPI0.

## Part 1: QSPI array

### Model (vmcu)

- `Vmcu_AurixQspi0` becomes `Vmcu_AurixQspi[4]`. `regs.h` defines `QSPI0`..`QSPI3` and `QSPI(n)` (`&Vmcu_AurixQspi[n]`).
- `Vmcu_SpiBenchMcu` gains `uint8_t module` (0..3), generated from the variant's `board.qspi`. Benches in v1 format and the steps 9–12 fixture bench use 0.
- Only the bench's module is on the wire. The frame model (TX/RX FIFOs, kick, STATUS flags, RXEXIT, FLAGSCLEAR) runs for that module only.
- The other modules keep their register values. The first write to one of them warns once: `QSPIn has nothing connected on this board`. Nothing is sent, so a driver on the wrong module sees Spi time out.
- Pin routing follows the bench's module, with today's failure behaviour:
  - SCLK or MTSR pin not on the module's ALT: no clock or data reaches the wire.
  - An SLSOn pin not on its ALT: that CS line never falls.
  - `PISEL.MRIS` not equal to the board's MRST letter: MISO reads the pull level.
- The warning texts name the module (`QSPI2 GLOBALCON.MS != 0: …`).
- `meta.c` maps register addresses in all four modules and lists `QSPI0`..`QSPI3` in the register picker.

### Spi driver

- `Spi_ConfigType` gains `uint8 Module` (lab parameter `SpiLabModule`).
- The reference `aurix/Spi_Hw.c` writes `QSPI(cfg->Module)->…` in place of `QSPI0->…`. Writes that run with no `cfg` at hand (DeInit, frame push) use the module saved at Init.
- The learner skeleton `mcal/src/aurix/Spi_Hw.c` changes only its header comment, which names `QSPI(cfg->Module)`.
- The SPC58 `Spi_Hw.c` ignores `Module`.

### Generator and checks

- New parameter `/SpiDriver/SpiLabModule` (0..3) in both `Mcal.arxml` files (config and tests), generated into `Spi_PBcfg.c` as `Module`.
- Errors:
  - Missing: `missing parameter SpiLabModule`.
  - Outside 0..3 on AURIX, or not 0 on SPC58: `<path>: <n> is outside 0..3`, or `<path>: <n>, SPC58 has DSPI_0 only`.
- The variant check adds `/EcucConfig/Spi/SpiDriver/SpiLabModule: 0, <board> needs 2`, in the style of `SpiLabMisoSelect`. Step 8 reports the same line.
- `QSPI_MODULES` in `variants.py` becomes `["QSPI0", "QSPI1", "QSPI2", "QSPI3"]`. The pin-option lookups and the MCU page extract already take the module name.
- `datasheet.py` and `gen_config.py` take the unit name from the board's module instead of a fixed `"QSPI0"`.

### Fixtures

Three v2 fixture variants, `aurix-fx-q1`, `aurix-fx-q2` and `aurix-fx-q3`, on QSPI1, QSPI2 and QSPI3. Each picks real TC36x pin options for SCLK, MTSR, MRST and three SLSO lines of its module (looked up in `tc36x.json` when the fixture is written, with table and page noted), plus free GPIO pins for RST, SYNC and INT. They live with the test fixtures, not in `devices/mcu/`.

## Part 2: sensor kinds

### Variant format

`SENSOR_KINDS = ["switch", "ntc", "pot"]`. Fields per kind:

| Kind | Fields | Range |
|---|---|---|
| `switch` | `to` (`BAT` or `GND`), `closed` (bool) | as today |
| `ntc` | `r25` (Ω, int > 0), `beta` (K, int 1..65535), `celsius` (int, value at reset) | −40..150 °C |
| `pot` | `mv` (int, value at reset) | 0..5000 mV |

Each wrong or missing field has its own error message, as the switch fields do. A field of another kind (`mv` on an NTC) is an error.

`aurix-1` gains:

```json
{ "chip": 1, "io": 4, "kind": "ntc", "name": "CoolantTemp", "r25": 10000, "beta": 3435, "celsius": 25 },
{ "chip": 2, "io": 5, "kind": "pot", "name": "PedalPos", "mv": 2500 }
```

### Model

- `Vmcu_BoardSensor` gains `uint32_t r25Ohm` and `uint16_t betaK` (0 for other kinds). New kinds `VMCU_SENSOR_NTC` and `VMCU_SENSOR_POT`. `value` is 0/1 for a switch, °C for an NTC, mV for a pot.
- `apply_sensor`:

  | Kind | IO hook |
  |---|---|
  | `ntc` | `L9966_IO_RESISTOR`, R = r25 · exp(β · (1/T − 1/298.15 K)), T = °C + 273.15, rounded to whole Ω |
  | `pot` | `L9966_IO_VOLTAGE`, the value in mV |

  Reference values for r25 = 10 kΩ and β = 3435 K: 10000 Ω at 25 °C, 1451 Ω at 85 °C, 248277 Ω at −40 °C, 333 Ω at 150 °C.
- `Board_SetSensor(name, value)` returns 0 and changes nothing when the value is outside the kind's range (0/1, −40..150, 0..5000).
- The generator writes the new rows in `Bench_Cfg.c` with a comment naming the chip, IO, kind and part values.

### Board page

The sensor list shows, for each sensor: IO pin, kind, part values (r25 and β for an NTC) and value range.

## Part 3: dashboard chips panel

### Events (vmcu → page)

- `meta` gains:
  - `chips`: per L9966, `{ "name": "L9966 A", "ctrlCfg": "LOW", "addr": "10b" }`.
  - `sensors`: per sensor, `{ "name", "chip", "io", "kind", "min", "max" }`, plus `to` for a switch and `r25`, `beta` for an NTC.
- `{"type":"chip","t":…,"idx":0,"mode":"NORMAL","rst":1,"sync":0,"int":1}`: mode is `WAKE`, `RST_ACTIVE`, `INIT` or `NORMAL`. `board.c` emits it from a new `Board_Emit()` whenever one of the four values changed since it was last shown. vmcu calls `Board_Emit()` after reset and after every timeline event and pin change, so the 16 µs INT pulse gives `int:0` and then `int:1`.
- `{"type":"sensor","t":…,"name":"CoolantTemp","value":25}`: at reset and on every change.

### Command (page → vmcu)

- `{"cmd":"sensor","name":"CoolantTemp","value":85}` calls `Board_SetSensor`, on the same stdin path as `switch`. A refused value gives a warning event (`sensor CoolantTemp: 200 is outside -40..150`) and no change.
- `dashboard.mjs` passes the command through unchanged.

### Panel

On the Board tab, below the LED and door switch:

- One card per L9966: name, address, mode, RST and SYNC lamps, and an INT lamp that stays lit about 300 ms after each pulse.
- One row per sensor:
  - switch: open/closed toggle;
  - NTC: °C slider, −40..150;
  - pot: mV slider, 0..5000.
  
  Each row shows its current value. Sliders send on release.
- `chip` and `sensor` are added to the event-log kinds. `chip` is off by default, `sensor` on.
- No TCAN2451 card until R3b. The Pins tab is unchanged.

## Testing

- **Model (C):**
  - `test_qspi_aurix.c`:
    - a write to an unconnected module warns once and sends nothing;
    - a bench on QSPI2 sends a frame with its own pins and MRST letter;
    - a wrong ALT on QSPI2 gives no clock;
    - a wrong MRIS on QSPI2 reads the pull.
  - `test_board_aurix.c`:
    - NTC at 25 °C gives 10000 Ω and at 85 °C gives 1451 Ω, both checked against constants in the test;
    - a pot value reaches the pin, through `DevL9966_IoMv`;
    - `Board_SetSensor` refuses out-of-range values;
    - `Board_Emit` reports an INT pulse as 0 then 1, and the mode change after RST release.
- **Tools (Python):**
  - `test_variants.py`: every new sensor error message; `SpiLabModule` mismatch text; the three fixtures validate.
  - `test_gen.py`: `SpiLabModule` missing and out of range, on both flavours.
  - `test_datasheet.py`: Board page sensor rows; MCU page extract for a QSPI2 fixture.
- **Fixtures end to end:** for each of `aurix-fx-q1..q3`, generate, build and pass the reference suite.
- **Dashboard** (`test_dashboard.mjs`):
  - `meta` lists 3 chips and 3 sensors for `aurix-1`;
  - the `sensor` command changes the value and emits `sensor`;
  - an out-of-range value warns;
  - an INT pulse emits `int:0` then `int:1`;
  - releasing RST changes the reported mode.
- **Done when:**
  - reference suites green on both flavours, plus the new tests;
  - learner suites at their current failure counts (69 each) plus only the new learner-facing failures, if any, listed in the plan;
  - L9966 and TCAN2451 suites green;
  - dashboard 21/21 plus the new tests;
  - app run with 0 warnings;
  - no wrong data-sheet fact on any page.

## Working rules

As in the R3 spec:
- commit text in LF;
- add files by path;
- the user's untracked `.claude/` and `docs/port-debug-cheatsheet.*` are never touched;
- run lab-clone tests with `MCAL_LAB_DATASHEETS=D:/Embedded/datasheet/Microcontroller`.
