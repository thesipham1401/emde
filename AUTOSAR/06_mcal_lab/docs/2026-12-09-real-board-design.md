# Real-board track, R3: the real board — design

Date: 2026-12-09. Branch: `feat/mcal-lab`. Sources: Infineon TC36x AA-Step Data Sheet V1.1 (2021-03) and TC33x/TC32x AA-Step Data Sheet, pin definition tables (chapter 2); TI TCAN2451 data sheet (R1 model); ST DS12459 Rev 10 (L9966, R2 model). Track overview and TCAN2451 model: `docs/2026-12-08-tcan2451-model-design.md`. L9966 model: `docs/2026-12-09-l9966-model-design.md`.

## Scope

The AURIX flavour gets a real-looking ECU board: one TCAN2451 and three L9966 on one QSPI module, on pins taken from the real TC36x/TC33x pin tables, drawn per seed. The chips' side pins (RST, SYNC, INT, nINT, nRST) and the L9966 IO inputs are wired to the board. SPC58 keeps steps 1–7 and has no SPI steps from R3 on.

Decisions:

- The MCU sees INT and nINT as Dio inputs, polled. No external interrupt unit (ERU) in R3; drivers learn to read the L9966 flags over SPI because a 16 µs INT pulse is too short to poll.
- RST and SYNC are Dio outputs. TCAN2451 nRST goes to ESR0 (MCU reset), from R3b on.
- Pins come from the real data-sheet pin tables: `tools/pintable.py` reads the data-sheet text and writes one pin-table file per chip.
- One SPI bus. The QSPI module varies per board (QSPI0–3); the model stays one unit on one wire.
- The L9966 IO pins carry a seeded sensor set: switches, an NTC thermistor, a potentiometer, open pins.
- The dashboard gets a Board chips panel with sensor controls; no chip-register view.
- R3b keeps steps 9–12 as Spi API steps and adds step 13, board bring-up with Dio + Spi.

Out of scope: the CAN wake path (R4), the checker (R5), ERU and interrupt inputs, a second SPI bus, a chip-register view in the dashboard.

## Sub-projects and plans

One spec, three plans. Each plan ends with every suite green.

- **R3a-0, walking skeleton.** One fixed board, `aurix-1` on TC36x on QSPI0, end to end: the TC36x pin table generated from the data sheet and its verification; the port model on real ports; `board.c` with the L9966 CHIP_IN and CHIP_OUT nets and one SENSOR (a switch); the chip board in the generated `Bench_Cfg.c` from the v2 variant; the generator's ALT check; a bare Board page (net list); the step 8 check for the SPI pins and one RST/INT pair. `aurix-2` and the seeds keep the v1 format; the loader reads both.
  - The TCAN2451 is not wired in R3a. Its watchdog starts in the initial long window at power-up and resets the ECU when no SPI frame triggers it. Until the switch-over puts it on the wire, nothing can, so wiring its nRST now would only reset the ECU. Its nets, the ESR0 path and its dashboard bits move to R3b.
  - The L9966s are not on the SPI wire in R3a either: `board.c` owns them and runs their events, so their side pins work before any driver talks to them.
- **R3a-1, fill-in.** The tc33x table; `aurix-2` on TC33x; the QSPI array and `SpiLabModule` (boards on QSPI1–3); seeded boards; every sensor kind; the full step 8 check; the Requirements page and the MCU pin-option extract; the dashboard chips panel; v1 retired for AURIX.
- **R3b, switch-over.** Steps 9–12 retargeted to TCAN2451 and L9966, with the chips on the wire; the TCAN2451 nINT and nRST (ESR0) nets; step 13 board bring-up; LSBC and LEE25 retired (models, variant files, pages, tests).

During R3a the old bench lives on: the steps 9–12 tests keep their own fixed fixture bench (LSBC on CS0, LEE25 on CS1) on the new QSPI pins, through the fixture configuration only. The learner's step 8 configuration does not feed steps 9–12 until R3b.

## Pin tables

`devices/mcu/pins/<chip>.json`, one per chip (`tc36x`, `tc33x`):

```json
{ "chip": "tc36x", "doc": "TC36x AA-Step Data Sheet V1.1, 2021-03", "package": "LFBGA-292",
  "ports": { "P00": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], "P15": [0, 1, 2, 3, 4, 5, 6, 7, 8] },
  "pins": {
    "P15.4": { "table": "2-8", "page": 55,
               "out": { "O3": "QSPI2_MRST" },
               "in": ["QSPI2_MRSTA"] } } }
```

(The `ports` and `pins` entries above show the format; the real lists are transcribed from the table.)

- `ports`: the pins each port has. It replaces the fixed 12 ports × 16 pins in the port model, `variants.pin_by_name` and the generator.
- `pins`: the rows the lab uses. Every QSPI0–3 signal (SCLK, MTSR, SLSOn outputs; MRSTx inputs), the ESR0 pin, and a pool of plain GPIO pins for RST, SYNC, INT, nINT, the LED and the switch. Pool rows record their O1–O7 functions too, so the ALT limit is real. A pin with no row is GPIO only (no ALT).
- MRST input letters map to the input select value: A = 0, B = 1, C = 2, and on. The learner writes that value to `SpiLabMisoSelect`.
- Verification, `tests/test_pintable.py`: for each row, the block of that pin under `Table <table>` in the data-sheet text extract contains each named signal with its `On` code. The extract's columns are interleaved, so the check is "inside the pin's block", not "on the same line". Without the extract the test reports `skipped: datasheet text not found`.

## Variant format v2

`devices/mcu/aurix-1.json`:

```json
{ "name": "aurix-1", "flavor": "aurix", "chip": "tc36x", "spiClockHz": 100000000, "fifoDepth": 4,
  "board": {
    "qspi": "QSPI2",
    "sclk": "P15.3", "mtsr": "P15.5", "mrst": "P15.4",
    "cs": { "tcan": "P15.2", "l9966Pair": "P15.1", "l9966C": "P14.6" },
    "pins": { "l9966Rst": ["P20.0", "P20.0", "P20.1"], "l9966Sync": "P20.2",
              "l9966Int": ["P02.4", "P02.5", "P02.6"] },
    "l9966": [ { "ctrlCfg": "LOW" }, { "ctrlCfg": "HIGH" }, { "ctrlCfg": "OPEN" } ],
    "sensors": [
      { "chip": 0, "io": 3, "kind": "switch", "to": "BAT", "name": "BrakeSw", "closed": false },
      { "chip": 2, "io": 7, "kind": "ntc", "r25": 10000, "beta": 3435, "degC": 25, "name": "CoolantT" },
      { "chip": 1, "io": 1, "kind": "pot", "mv": 2400, "name": "Throttle" } ],
    "misoPull": "UP" } }
```

(The pin names in this example show the format; the R3a-0 plan picks `aurix-1`'s real pins from the table. R3b adds `tcanNint` and `tcanNrst` (`"ESR0"`) to `pins`. The LED and switch stay in `config/aurix/board.json`.)

- ALT numbers and the MRST select value are not stored: they are looked up in the pin table, so a variant cannot disagree with the data sheet. `check_mcu` checks that each named pin has the named function in the table, that no pin is used twice (except RST lines shared on purpose), and that the three SLSO pins belong to the board's module.
- Chips 0 and 1 are the pair on `cs.l9966Pair`; their CTRL_CFG levels differ, one LOW (address 10) and one HIGH or OPEN (address 11, Table 32). Chip 2 is on `cs.l9966C`, any CTRL_CFG.
- RST lines may be shared. SYNC is one line to all three L9966. Each INT has its own pin.
- `--seed` (R3a-1) draws: the module; one valid SCLK, MTSR and MRST option each; three distinct SLSO pins of that module; free GPIO pins for the side lines; which chips share RST; the pair's CTRL_CFG; 3–5 sensors on random IO pins (IO1–12) with random values; the MISO pull. A collision falls back to another option.
- `config/aurix/board.json` keeps the hand-editable LED and switch (step 7). Chip nets and sensors come from the variant and are not editable there.
- The loader accepts v1 files (no `chip` field) until R3a-1 retires them for AURIX.

## Models (vmcu)

### Port model on real pins

The AURIX port registers follow the pin table's `ports` (generated `aurix/ports_<chip>.c`, picked at build time from the variant's `chip`). A pin the port does not have reads 0, ignores writes and warns once. The ALT limit of each pin comes from its row; an ALT the pin does not have warns and drives nothing. The lab pin ID stays port × 16 + pin.

### QSPI array (R3a-1)

`Vmcu_AurixQspi0` becomes `Vmcu_AurixQspi[4]`, with `QSPI0`..`QSPI3` defined in `regs.h`. Only the board's module is on the wire. A write to another module warns once: `QSPIn has nothing connected on this board`. Pin routing follows the pin table:

- SCLK and MTSR pins not in the module's ALT: no clock or data reaches the wire.
- An SLSOn pin not in its ALT: that CS line never falls.
- PISEL.MRIS not equal to the board's MRST letter: MISO reads 0 (the input is not connected to the unit).

This replaces today's `misoRouted` and `csDriven` checks with the same failure behaviour.

### Board nets

New `vmcu/board.c`, driven by the `Vmcu_ChipBoard` the generated `Bench_Cfg.c` hangs on the bench (`Board_Cfg.c` keeps the LED and switch of `board.json`). Four kinds of net:

| Kind | Direction | Behaviour |
|---|---|---|
| `CHIP_IN` | MCU pin → chip pin | On `Vmcu_PinsChanged` the pin's level (output level, or pull/float as the chip's input sees it) goes to `DevL9966_SetRst` / `DevL9966_SetSync`. One MCU pin may feed several chips. |
| `CHIP_OUT` | chip pin → MCU pin | The chip's level (`DevL9966_Int`; `DevTcan_Nint` from R3b) drives the MCU input. The outputs are open-drain; the board has a 10 kΩ pull-up, so a released line reads 1. |
| `ESR0` (R3b) | TCAN nRST → MCU reset | nRST low calls `Vmcu_ExternalReset("TCAN2451", …)`, the path the SBC watchdog uses today. |
| `SENSOR` | board → L9966 IO | Mapped onto the existing IO hooks, below. |

The chips report pin changes through `Vmcu_PinsChanged()`, so an INT pulse shows on the MCU pin for its 16 µs. A Dio read sees it only if the read lands inside it.

Sensors use the existing L9966 IO hooks; the chip model does not change:

| Sensor | IO hook |
|---|---|
| `switch` to BAT, closed | `L9966_IO_VOLTAGE`, 12000 mV |
| `switch` to GND, closed | `L9966_IO_RESISTOR`, 0 Ω |
| `switch`, open | `L9966_IO_OPEN` |
| `ntc` | `L9966_IO_RESISTOR`, R = r25 · exp(β · (1/T − 1/298.15 K)), T in K, rounded to whole Ω |
| `pot` | `L9966_IO_VOLTAGE`, `mv` |

`Board_SetSensor(name, value)` changes a sensor at run time (closed/open, °C, mV); the dashboard uses it.

Unchanged: the TCAN2451 and L9966 models, the SPC58 flavour, and LSBC and LEE25 during R3a.

## Tools

### Generator (`gen_config.py`)

- `Bench_Cfg.c` carries the chip board from the variant (chip nets, sensors); `Board_Cfg.c` stays generated from `config/aurix/board.json` (LED, switch).
- New errors: a `PortPin` naming an ALT the pin table does not give that pin; a Dio channel on a pin the chip does not have. Each cites the row, for example `P15.3 has no ALT5 (TC36x Table 2-8: O3 QSPI2_SCLK)`.
- `SpiLabMisoSelect` and `SpiLabModuleClockHz` stay; new `SpiLabModule` (0..3) with the QSPI array (R3a-1).

### Step 8 (config check)

The learner wires:

- `PortPin` for SCLK, MTSR and the three SLSO pins (output, initial mode the pin's ALTn); MRST (input, the board's pull).
- `SpiLabModule`, `SpiLabMisoSelect`, `SpiLabModuleClockHz`.
- A `DioChannel` and `PortPin` for each RST line and the SYNC line (output GPIO, initial level low).
- A `DioChannel` and `PortPin` for each INT line and nINT (input, no pull: the board has the pull-up).

The check compares these with the variant; each mismatch names the pin, the expected value and where on the Board page to look. R3a-0 checks the SPI pins and one RST/INT pair; R3a-1 checks everything.

### Pages (`datasheet.py`, `python tools/build.py sheets`)

- **MCU page**: chip, document and package; an extract of the board module's QSPI pin options (pin, ALT, MRST letter, table and page), so the learner picks from real rows. It links the PDF in `../datasheet/` when present and otherwise names the document and table.
- **Board page**: the net list (each net with its MCU pin and chip pins, for example `L9966_RST_AB: P20.0 → U2.RST, U3.RST`), the CS assignment, the pair's CTRL_CFG strapping and addresses, the pull-ups, the sensors with IO pin, kind and value range. Nets, not ALT numbers: the learner looks the ALT up.
- **Requirements page** (R3a-1): RST held low until Port is initialised; SYNC idles low; each chip's SPI clock limit (TCAN2451 4 MHz, 2 MHz in two-byte mode; L9966 10 MHz, Table 39) and SPI mode (L9966 CPOL 0, CPHA 1, §13.3); the L9966 PB time before the first frame.
- The SBC and EEPROM pages stay until R3b.

### Dashboard (R3a-1)

The Board tab gains a chips panel: TCAN2451 mode and nINT; each L9966's mode, RST, SYNC and INT (INT pulses flash, since 16 µs is too short to see); the sensors, with a toggle per switch, a °C slider per NTC and an mV slider per pot. Data comes from new `board` events; controls reach `Board_SetSensor` the same way the door switch does today. The Pins tab is unchanged apart from pin names and ALT text from the table.

## R3b: the switch-over

- Step 9: `Spi_Init`, `Spi_DeInit`, status and result calls on the board's module.
- Step 10: one synchronous frame: read the TCAN2451 DEVICE_ID.
- Step 11: channels and jobs: the L9966 pair on one CS, told apart by chip address; L9966 burst reads; TCAN2451 multi-byte frames.
- Step 12: asynchronous sequences across the chips, priorities, cancel, notifications.
- Step 13: board bring-up with Dio + Spi: release RST, wait the PB time and check NORMAL, drive SYNC, poll nINT and read the TCAN2451 interrupt flags, read each sensor kind through the L9966 (DIG_IN for switches, ADC2 for the NTC, ADC1 for the pot).
- LSBC and LEE25 retired: models, variant files, pages, tests. The README exercise table and the step skeletons follow.

## Testing

- Model (C): `test_board_aurix.c`: each net kind; an INT pulse seen on the MCU pin at the right times; a shared RST reaching both chips; nRST low causing an external reset (R3b); sensor → IO hook mapping, with the NTC formula checked at 25 °C and 85 °C. QSPI tests: a wrong ALT or MRST select gives no clock or a pulled MISO; a write to an unconnected module warns.
- Tools (Python): pin-table verification; v2 variant validation and each error message; the generator's ALT errors; step 8 against a correct and a broken arxml.
- Seeds (R3a-1): 200 seeds per chip each draw a valid board; for 20 of them, generate, build and pass the reference suite.
- Each plan is done when: ref and learner suites at their current pass and fail counts plus the new tests; L9966 and TCAN2451 suites green; dashboard 21/21 plus the new panel tests (R3a-1); no wrong data-sheet fact on any page.

## Working rules

Plain `git` (no `rtk`); LF line endings in committed text; commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`; never `git commit -a`; never stage `.claude/`, `docs/port-debug-cheatsheet.*` or the `embedded_questionnaire_bot` submodule.
