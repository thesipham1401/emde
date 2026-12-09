# Real-board track R3a-1, slice 1: QSPI array, sensor kinds, chips panel — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let a board sit on any of the TC36x's four QSPI modules (model, Spi driver, generator, three test-only fixture boards on QSPI1–3), give the L9966 IO pins NTC and potentiometer sensors besides the switch (`aurix-1` gets one of each), and show the three L9966 and every sensor on a dashboard chips panel the learner can drive.

**Architecture:** The AURIX model holds `Vmcu_AurixQspi[4]`; the bench names one module (`Vmcu_SpiBenchMcu.module`), and only that module drives the wire — the others keep their registers and warn once. The Spi driver reads the module from `Spi_ConfigType.Module`, generated from the new lab parameter `SpiLabModule`, which step 8 holds against the board. Test-only boards in `tests/devices/mcu/` and `build.py test --test-mcu NAME` run the whole suite on QSPI1, QSPI2 or QSPI3. `board.c` turns NTC temperatures into resistances (β model) and pot values into voltages on the L9966 IO hooks, emits `chips`, `chip` and `sensor` events, and takes a `sensor` command; `dashboard.html` draws them on the Board tab.

**Tech Stack:** C99 and clang (the lab's `tools/build.py`, warnings are errors), the `tlib` C test harness, Python 3 standard library with `unittest`, Node.js (the dashboard server and its test), plain HTML/JS for the page.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-09-r3a1-qspi-sensors-panel-design.md` (commit 3587cfd, corrected in b7bbdbc). Sources: Infineon TC36x AA-Step Data Sheet V1.1, 2021-03 (`D:\Embedded\datasheet\Microcontroller\infineon-sak-tc36xdp-datasheet-en.pdf`, LFBGA-292, Tables 2-2 to 2-11, through `devices/mcu/pins/tc36x.json`); the ST L9966 data sheet DS12459 Rev 10 for the IO pin hooks the R2 model already has.

**How this plan was made:** the six tasks were built and run in a scratch copy of the lab before the plan was written; the plan was then replayed from a clean copy (at b7bbdbc) with the block tool. With the blocks exactly as given, each step prints the "Expected" lines below; at the end the reference builds pass `RESULT (aurix, reference): 470/470 passed` and `RESULT (spc58, reference): 451/451 passed`, your drivers `RESULT (aurix): 401/470 passed` and `RESULT (spc58): 382/451 passed` (the same 69 failures as before: the step 8 check and the Spi cases of steps 9–12; this slice adds no learner-facing failure), and the dashboard `RESULT dashboard (aurix): 29/29 passed` and `RESULT dashboard (spc58): 24/24 passed`. If a result differs from an "Expected" line, the transcription differs from the plan: compare before changing code. Compile errors show the absolute path of your lab folder; the plan shows `D:\Embedded\AUTOSAR\06_mcal_lab`.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`. Start from a clean working tree at b7bbdbc (untracked files outside the paths below do not matter; never add `.claude/` or `docs/port-debug-cheatsheet.*`, never stage the `embedded_questionnaire_bot` submodule).
- Add files by path. Never `git commit -a` (the repository's `node_modules` shows line-ending noise).
- Set `MCAL_LAB_DATASHEETS=D:/Embedded/datasheet/Microcontroller` when the lab is not at its usual place, so the `DataSheet` cases of `tests/test_pintable.py` run; pdftotext must be on the PATH.
- Every pin fact comes from `devices/mcu/pins/tc36x.json`; a message or page that cites the data sheet cites its table and page (`TC36x Table 2-9, page 63`). A wrong data-sheet fact on a page or in a message is a defect.
- `aurix-1` stays on QSPI0; boards on QSPI1–3 are test-only (`tests/devices/mcu/aurix-fx-q1..q3.json`) and never appear in a "have …" listing. The steps 9–12 bench (LSBC on CS0, LEE25 on CS1) stays on QSPI0. `VMCU_SPI_CS_LINES` stays 2.
- The SPC58 flavour does not change, apart from `SpiLabModule` 0 in its two `Mcal.arxml` files; its generator accepts only 0.
- The TCAN2451 is not wired before R3b: the chips panel shows the three L9966 only.
- Sensor ranges (`Board_SetSensor`, the variant check, the page and the dashboard agree): switch 0/1, NTC −40..150 °C, pot 0..5000 mV. NTC: R = r25 · exp(β · (1/T − 1/298.15 K)), T = °C + 273.15, rounded to whole Ω; for r25 = 10 kΩ, β = 3435 K: 10000 Ω at 25 °C, 1451 Ω at 85 °C, 248277 Ω at −40 °C, 333 Ω at 150 °C.
- Warning and error texts are those of the spec, word for word (`QSPI1 has nothing connected on this board (the board's SPI chips are on QSPI0)`, `sensor CoolantTemp: 200 is outside -40..150`, `sensor Nope: the board has no such sensor`, `sensor PedalPos: the command has no value`, `board.sensors[1].mv: is not a field of a sensor of kind ntc`).
- C99, compiled by `tools/build.py` with clang, warnings are errors (`-Wmissing-field-initializers` included: every `Vmcu_SpiBench` initializer names its last field). Python: standard library only. Node: no new packages.
- Text files use LF line endings (the block tool writes LF). Several files contain UTF-8 characters (Ω, –, °, β, µ): keep them UTF-8.
- Commit messages: English, `feat(mcal-lab): ...`, ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec and decisions made while pre-building

The spec was corrected for all of these in b7bbdbc; they are listed here so the reviewer of each task knows them.

- **An unrouted MISO reads 0**, not the pad's pull level: the input is not connected to the unit when `PISEL.MRIS` is not the board's MRST letter (the model's behaviour before this slice).
- **The test fixture's Dio bus moves from P02.0–P02.3 to P23.0–P23.3** (`PortPinId` 368–371, `DioPortId` 23): QSPI3's only SLSO1 pin on a modelled port is P02.0. The Dio tests name the bus only through `DioConf_*` and do not change.
- **`build.py test --test-mcu NAME`** runs the suite on a fixture board with the fixture moved onto it by `refcfg.fixture_arxml(vs)`; `refcfg._fit_mcu` is shared with `reference_arxml`.
- **`chips` is its own event**, sent by `Board_EmitInfo()` right after `meta`; `meta.c` does not change.
- **`DevL9966_IoLoad(idx, io, &kind)`** is a test accessor: an NTC's resistance is not visible as a pin voltage until a driver turns a current source on, so the tests read what `DevL9966_SetIo` wired.
- **`Vmcu_SetEventHook(hook)`** hands emitted event lines to the C tests; the app never releases the L9966 RST, so the INT pulse and the mode change are tested there, not in the dashboard test.
- **NTC `r25` is 1..10000000 Ω**; a field of another kind is an error of its own.

## Applying code blocks

New files are fenced blocks with the info string `id=<block-id> create=<path>` (also used to rewrite a file whole when most of it changes; the heading says so). Changes to existing files are `id=<block-id> replace=<path>` blocks:

```text
<<<<<<< FIND
the old text, which must occur exactly once in the file
=======
the new text
>>>>>>> REPLACE
```

Apply them by hand or with the block tool, which writes LF endings, creates folders and refuses a FIND text that is missing or not unique:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `vmcu/aurix/regs.h`, `vmcu/aurix/qspi.c`, `vmcu/aurix/qspi.h`, `vmcu/aurix/meta.c` | four QSPI modules; only the bench's module on the wire; register names and picker for all four | 1 |
| `vmcu/vmcu.h` | `Vmcu_SpiBenchMcu.module` (Task 1); sensor kinds and NTC fields (Task 4); the event hook (Task 5) | 1, 4, 5 |
| `tools/variants.py` | `spi_module`, the bench's module (Task 1); `FIXTURE_DEVICES`, four `QSPI_MODULES` (Task 3); sensor kinds, fields, ranges and rows (Task 4) | 1, 3, 4 |
| `tests/spi_test.h` | the test bench names its module | 1 |
| `mcal/include/Spi.h`, `mcal/reference/aurix/Spi_Hw.c`, `mcal/src/aurix/Spi_Hw.c` | `Spi_ConfigType.Module`; the reference driver on `QSPI(cfg->Module)` | 2 |
| `tools/gen_config.py` | `SpiLabModule`: checks, `Spi_PBcfg.c`, the unit name, step 8 | 2 |
| `config/*/Mcal.arxml`, `tests/config/*/Mcal.arxml` | `SpiLabModule` 0 (Task 2); the fixture Dio bus on P23 (Task 3) | 2, 3 |
| `tests/devices/mcu/aurix-fx-q1..q3.json` | test-only boards on QSPI1, QSPI2, QSPI3 | 3 |
| `tools/refcfg.py`, `tools/build.py` | `fixture_arxml`, `--test-mcu` | 3 |
| `vmcu/board.c`, `vmcu/board.h` | NTC and pot sensors, `Board_SensorRange` (Task 4); `chips`, `chip`, `sensor` events (Task 5) | 4, 5 |
| `vmcu/dev_l9966.h`, `vmcu/dev_l9966.c` | `DevL9966_IoLoad` | 4 |
| `tools/datasheet.py` | Board page sensor table | 4 |
| `devices/mcu/aurix-1.json` | `CoolantTemp` (NTC) and `PedalPos` (pot) | 4 |
| `vmcu/vmcu.c` | events after reset, timeline events and pin changes; the `sensor` command | 5 |
| `tools/dashboard.mjs`, `tools/dashboard.html` | the `sensor` command, late-joiner state, the chips panel | 6 |
| `README.md` | `--test-mcu` (Task 3), sensor kinds (Task 4), the panel (Task 6) | 3, 4, 6 |

---
### Task 1: QSPI0..QSPI3 in the AURIX model; only the bench's module is on the wire

**Files:**
- Modify: `vmcu/aurix/regs.h`, `vmcu/aurix/qspi.c`, `vmcu/aurix/qspi.h`, `vmcu/aurix/meta.c`, `vmcu/vmcu.h`, `tests/spi_test.h`, `tools/variants.py`
- Test: `tests/test_qspi_aurix.c`, `tests/test_variants.py`

**Interfaces:**
- Consumes: the R3a-0 QSPI model and bench (`Vmcu_SpiBenchMcu`, `bench_c`).
- Produces: `extern Vmcu_QspiRegs Vmcu_AurixQspi[4];`, `#define QSPI(n) (&Vmcu_AurixQspi[(n)])`, `QSPI0`..`QSPI3` (in `regs.h`); `uint8_t module;` as the last field of `Vmcu_SpiBenchMcu` (0..3, 0 for DSPI_0); in `variants`: `spi_module(mcu) -> int` (n of `QSPIn`, 0 for `DSPI_0`), and `bench_c` writes the module as the bench's last MCU field (`, 0u }},`). Model warnings name the module (`QSPI2 GLOBALCON.MS != 0: …`); the first write to another module warns once `QSPIn has nothing connected on this board (the board's SPI chips are on QSPIm)` and sends nothing.

The C test bench gets a helper `bench_on(module)` that moves the bench to another module with that module's TC36x pins; the four new cases send a frame on QSPI2, check the warning on an unconnected module, a wrong ALT (no clock) and a wrong MRIS (MISO reads 0).

- [ ] **Step 1: Write the failing tests**

`tests/test_qspi_aurix.c` (12 edits):

```c id=t1-tests-test-qspi-aurix-c-1 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
/* test_qspi_aurix.c - step 0: the QSPI0 model with the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fQSPI at 100 MHz. TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
=======
/* test_qspi_aurix.c - step 0: the QSPI model (QSPI0..QSPI3) with the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fQSPI at 100 MHz. TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-2 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(QSPI0->ECON[0], ECON_SBC);
    VMCU_WRITE32(QSPI0->ECON[1], ECON_EE);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

static void setup(void)
{
    SpiTest_Fresh();
    setup_registers();
}

static void start(void) { VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN); }
static uint32_t status(void) { return VMCU_READ32(QSPI0->STATUS); }
static uint32_t rxlevel(void) { return (status() >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t txlevel(void) { return (status() >> QSPI_STATUS_TXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t pop(void) { return VMCU_READ32(QSPI0->RXEXIT); }
static void sbc(uint32_t w)
{
    VMCU_WRITE32(QSPI0->BACONENTRY, BACON_SBC);
    VMCU_WRITE32(QSPI0->DATAENTRY, w);
}
static void ee(uint32_t b, int last)
{
    VMCU_WRITE32(QSPI0->BACONENTRY, BACON_EE | (last ? QSPI_BACON_LAST : 0u));
    VMCU_WRITE32(QSPI0->DATAENTRY, b);
}

=======
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static Vmcu_QspiRegs *s_q;   /* the module under test: QSPI0, the fixture bench's, unless a case moves the bench */

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(s_q->ECON[0], ECON_SBC);
    VMCU_WRITE32(s_q->ECON[1], ECON_EE);
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

static void setup(void)
{
    s_q = QSPI0;
    SpiTest_Fresh();
    setup_registers();
}

static void start(void) { VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN); }
static uint32_t status(void) { return VMCU_READ32(s_q->STATUS); }
static uint32_t rxlevel(void) { return (status() >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t txlevel(void) { return (status() >> QSPI_STATUS_TXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK; }
static uint32_t pop(void) { return VMCU_READ32(s_q->RXEXIT); }
static void sbc(uint32_t w)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_SBC);
    VMCU_WRITE32(s_q->DATAENTRY, w);
}
static void ee(uint32_t b, int last)
{
    VMCU_WRITE32(s_q->BACONENTRY, BACON_EE | (last ? QSPI_BACON_LAST : 0u));
    VMCU_WRITE32(s_q->DATAENTRY, b);
}

>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-3 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
{
    SpiTest_Fresh();
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), 0u);
    EXPECT_EQ(status(), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), 0u);
}

=======
{
    SpiTest_Fresh();
    EXPECT_EQ(VMCU_READ32(s_q->GLOBALCON), 0u);
    EXPECT_EQ(status(), 0u);
    EXPECT_EQ(VMCU_READ32(s_q->SSOC), 0u);
}

>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-4 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
{
    /* A + B + C + 1 = 1 + 2 + 1 + 1 = 5: SCLK = 100 MHz / (5 x 5 x 5) = 800 kHz, 8 bits = 10 us, + 250 + 250 */
    VMCU_WRITE32(QSPI0->ECON[1], QSPI_ECON_CPH | (4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) |
                                 (2u << QSPI_ECON_B_SHIFT) | (1u << QSPI_ECON_C_SHIFT));
    start();
=======
{
    /* A + B + C + 1 = 1 + 2 + 1 + 1 = 5: SCLK = 100 MHz / (5 x 5 x 5) = 800 kHz, 8 bits = 10 us, + 250 + 250 */
    VMCU_WRITE32(s_q->ECON[1], QSPI_ECON_CPH | (4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) |
                                 (2u << QSPI_ECON_B_SHIFT) | (1u << QSPI_ECON_C_SHIFT));
    start();
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-5 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(QSPI0->FLAGSCLEAR, QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(status() & QSPI_STATUS_ERR_TXOVF, 0u);
}
=======
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(status() & QSPI_STATUS_ERR_TXOVF, 0u);
}
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-6 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT + 1u);
    start();
    ee(EE_CMD_READ, 0);
=======
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(s_q->PISEL, T_MISO_SELECT + 1u);
    start();
    ee(EE_CMD_READ, 0);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-7 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
static void oen_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(1u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
=======
static void oen_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(1u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-8 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
static void active_high_cs_never_selects_the_chip(void)
{
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u) | QSPI_SSOC_AOL(0u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
=======
static void active_high_cs_never_selects_the_chip(void)
{
    VMCU_WRITE32(s_q->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u) | QSPI_SSOC_AOL(0u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-9 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
static void slave_mode_sends_nothing(void)
{
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN | (1u << QSPI_GLOBALCON_MS_SHIFT));
    sbc(0u);
    Vmcu_RunFor(30000u);
=======
static void slave_mode_sends_nothing(void)
{
    VMCU_WRITE32(s_q->GLOBALCON, GLOBALCON_RUN | (1u << QSPI_GLOBALCON_MS_SHIFT));
    sbc(0u);
    Vmcu_RunFor(30000u);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-10 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
static void cph_set_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(QSPI0->ECON[0], ECON_SBC | QSPI_ECON_CPH);   /* mode 0: the classic CPH/CPHA mix-up */
    start();
    sbc(SBC_REG_DEV_ID << 8);
=======
static void cph_set_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(s_q->ECON[0], ECON_SBC | QSPI_ECON_CPH);   /* mode 0: the classic CPH/CPHA mix-up */
    start();
    sbc(SBC_REG_DEV_ID << 8);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-11 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
{
    start();
    VMCU_WRITE32(QSPI0->BACONENTRY, BACON_SBC & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_IDLE_SHIFT));   /* 250 ns */
    VMCU_WRITE32(QSPI0->DATAENTRY, SBC_REG_DEV_ID << 8);
    VMCU_WRITE32(QSPI0->DATAENTRY, 0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

=======
{
    start();
    VMCU_WRITE32(s_q->BACONENTRY, BACON_SBC & ~(QSPI_BACON_DELAY_MASK << QSPI_BACON_IDLE_SHIFT));   /* 250 ns */
    VMCU_WRITE32(s_q->DATAENTRY, SBC_REG_DEV_ID << 8);
    VMCU_WRITE32(s_q->DATAENTRY, 0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

/* the fixture bench moved to QSPI2: same pins and ALTs, the module's registers drive the wire */
static void bench_on(uint8_t module)
{
    static Vmcu_SpiBench moved;
    moved = SpiTest_Bench;
    moved.mcu.module = module;
    Vmcu_SetSpiBench(&moved);
    Vmcu_Reset();
    s_q = QSPI(module);
    setup_registers();
}

static void write_to_an_unconnected_module_warns_once(void)
{
    VMCU_WRITE32(QSPI2->GLOBALCON, GLOBALCON_RUN);
    VMCU_WRITE32(QSPI2->SSOC, QSPI_SSOC_OEN(0u));
    VMCU_WRITE32(QSPI2->BACONENTRY, BACON_SBC);
    VMCU_WRITE32(QSPI2->DATAENTRY, 0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI2 has nothing connected on this board") != NULL);
    EXPECT_EQ(VMCU_READ32(QSPI2->STATUS), 0u);              /* no FIFO, no frame */
    EXPECT_EQ(VMCU_READ32(QSPI2->GLOBALCON), GLOBALCON_RUN);  /* the register keeps what was written */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void a_bench_on_qspi2_runs_frames_on_qspi2(void)
{
    bench_on(2u);
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    (void)pop();
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN);           /* QSPI0 is now the unconnected one */
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "QSPI0 has nothing connected on this board") != NULL);
}

static void qspi2_sclk_off_its_alt_clocks_nothing(void)
{
    bench_on(2u);
    SpiTest_PinInput(T_SCLK);
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 1u);                    /* the frame ran: no clock reached the chip */
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void qspi2_pisel_not_selecting_miso_reads_zero(void)
{
    bench_on(2u);
    VMCU_WRITE32(QSPI2->PISEL, T_MISO_SELECT + 1u);
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x0000u);                   /* the SBC answered 0x00A1; MRIS picks another input */
}

>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-12 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
    TLIB_CASE(0, cph_set_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, too_short_idle_makes_the_sbc_drop_frames),
};

=======
    TLIB_CASE(0, cph_set_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, too_short_idle_makes_the_sbc_drop_frames),
    TLIB_CASE(0, write_to_an_unconnected_module_warns_once),
    TLIB_CASE(0, a_bench_on_qspi2_runs_frames_on_qspi2),
    TLIB_CASE(0, qspi2_sclk_off_its_alt_clocks_nothing),
    TLIB_CASE(0, qspi2_pisel_not_selecting_miso_reads_zero),
};

>>>>>>> REPLACE
```

`tests/test_variants.py` (2 edits):

```python id=t1-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P20.11, P20.14, P20.12, CS0 P20.8, CS1 P20.9, ALT3 (TC36x pin table), MRIS 0 (MRSTA), pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 331u, 334u, 332u, { 328u, 329u }, 3u, 3u, { 3u, 3u }, 0u, VMCU_PULL_UP, 100000000u, 4u },", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
=======
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P20.11, P20.14, P20.12, CS0 P20.8, CS1 P20.9, ALT3 (TC36x pin table), MRIS 0 (MRSTA), pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 331u, 334u, 332u, { 328u, 329u }, 3u, 3u, { 3u, 3u }, 0u, VMCU_PULL_UP, 100000000u, 4u, 0u },", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
>>>>>>> REPLACE
```

```python id=t1-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND
    def test_crc_variant_and_swapped_chip_selects(self):
        c = variants.bench_c(variants.load_set("SBC-B,EE-B,spc58-2"))
        self.assertIn("{ 32u, 33u, 34u, { 35u, 36u }, 1u, 1u, { 2u, 2u }, 3u, VMCU_PULL_NONE, 40000000u, 5u },", c)
        self.assertIn("{ 0u, 0u, 24u, 1u, 0x1Du, 0xFFu, 0xB2u, 2u,", c)
        self.assertIn("    1u,   /* the board connects the SBC to CS1 */", c)
=======
    def test_crc_variant_and_swapped_chip_selects(self):
        c = variants.bench_c(variants.load_set("SBC-B,EE-B,spc58-2"))
        self.assertIn("{ 32u, 33u, 34u, { 35u, 36u }, 1u, 1u, { 2u, 2u }, 3u, VMCU_PULL_NONE, 40000000u, 5u, 0u },", c)
        self.assertIn("{ 0u, 0u, 24u, 1u, 0x1Du, 0xFFu, 0xB2u, 2u,", c)
        self.assertIn("    1u,   /* the board connects the SBC to CS1 */", c)
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t1-tests-test-qspi-aurix-c-1 t1-tests-test-qspi-aurix-c-2 t1-tests-test-qspi-aurix-c-3 t1-tests-test-qspi-aurix-c-4 t1-tests-test-qspi-aurix-c-5 t1-tests-test-qspi-aurix-c-6 t1-tests-test-qspi-aurix-c-7 t1-tests-test-qspi-aurix-c-8
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t1-tests-test-qspi-aurix-c-9 t1-tests-test-qspi-aurix-c-10 t1-tests-test-qspi-aurix-c-11 t1-tests-test-qspi-aurix-c-12 t1-tests-test-variants-py-1 t1-tests-test-variants-py-2
```

- [ ] **Step 2: Run the tests to see them fail**

The bench has no module field yet, and the generated bench lines do not end in the module:

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:247:15: error: no member named 'module' in 'Vmcu_SpiBenchMcu'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:250:11: error: call to undeclared function 'QSPI'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:250:9: error: incompatible integer to pointer conversion assigning to 'Vmcu_QspiRegs *' from 'int' [-Wint-conversion]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:256:18: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:257:18: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:258:18: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:259:18: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:263:27: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:264:27: error: use of undeclared identifier 'QSPI2'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_qspi_aurix.c:297:18: error: use of undeclared identifier 'QSPI2'
10 errors generated.
```

Run: `python tests/test_variants.py`
Expected (then):

```text
FAIL: test_aurix_default_set (__main__.BenchFile.test_aurix_default_set)
FAIL: test_crc_variant_and_swapped_chip_selects (__main__.BenchFile.test_crc_variant_and_swapped_chip_selects)
Ran 57 tests in …s
FAILED (failures=2)
```

- [ ] **Step 3: Make the QSPI an array and put the bench's module on the wire**

`tests/spi_test.h` (1 edit):

```c id=t1-tests-spi-test-h-1 replace=tests/spi_test.h
<<<<<<< FIND
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, { T_CS0, T_CS1 }, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_HZ, 4u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
=======
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, { T_CS0, T_CS1 }, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_HZ, 4u, 0u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
>>>>>>> REPLACE
```

`tools/variants.py` (2 edits):

```python id=t1-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND


def bench_c(vs):
    """Bench_Cfg.c: the Vmcu_SpiBench the vmcu models use for this variant set."""
=======


def spi_module(mcu):
    """The number of the SPI module the MCU variant's board uses: n of QSPIn; 0 for DSPI_0."""
    return int(mcu["spiUnit"][-1])


def bench_c(vs):
    """Bench_Cfg.c: the Vmcu_SpiBench the vmcu models use for this variant set."""
>>>>>>> REPLACE
```

```python id=t1-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
        "    /* %s: sclk, mosi, miso, cs0/cs1, alts, MISO select, board pull on MISO, f%s, FIFO depth */" % (
            mcu["name"], "QSPI" if fl == "aurix" else "PER"),
        "    { %du, %du, %du, { %du, %du }, %du, %du, { %du, %du }, %du, VMCU_PULL_%s, %du, %du }," % (
            pid["sclk"], pid["mosi"], pid["miso"], pid["cs0"], pid["cs1"], pins["sclk"]["alt"], pins["mosi"]["alt"],
            pins["cs0"]["alt"], pins["cs1"]["alt"], pins["miso"]["select"], board["misoPull"], mcu["spiClockHz"],
            mcu["fifoDepth"]),
        "    /* %s: cpol, cpha, frame bits, crc, poly, init, DEV_ID, fail limit, fSCLK max, lead, trail, idle (ns), window (us) */" % sbc["name"],
        "    { %du, %du, %du, %du, 0x%02Xu, 0x%02Xu, 0x%02Xu, %du, %du, %du, %du, %du, %du, %du }," % (
=======
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
        "    /* %s: sclk, mosi, miso, cs0/cs1, alts, MISO select, board pull on MISO, f%s, FIFO depth, module (%s) */" % (
            mcu["name"], "QSPI" if fl == "aurix" else "PER", mcu["spiUnit"]),
        "    { %du, %du, %du, { %du, %du }, %du, %du, { %du, %du }, %du, VMCU_PULL_%s, %du, %du, %du }," % (
            pid["sclk"], pid["mosi"], pid["miso"], pid["cs0"], pid["cs1"], pins["sclk"]["alt"], pins["mosi"]["alt"],
            pins["cs0"]["alt"], pins["cs1"]["alt"], pins["miso"]["select"], board["misoPull"], mcu["spiClockHz"],
            mcu["fifoDepth"], spi_module(mcu)),
        "    /* %s: cpol, cpha, frame bits, crc, poly, init, DEV_ID, fail limit, fSCLK max, lead, trail, idle (ns), window (us) */" % sbc["name"],
        "    { %du, %du, %du, %du, 0x%02Xu, 0x%02Xu, 0x%02Xu, %du, %du, %du, %du, %du, %du, %du }," % (
>>>>>>> REPLACE
```

`vmcu/aurix/meta.c` (2 edits):

```c id=t1-vmcu-aurix-meta-c-1 replace=vmcu/aurix/meta.c
<<<<<<< FIND
        return 1;
    }
    b = (const volatile uint8_t *)&Vmcu_AurixQspi0;
    if (a >= b && a < b + sizeof Vmcu_AurixQspi0 && ((size_t)(a - b) % 4u) == 0u) {
        static const char *const regs[] = { "GLOBALCON", "ECON0", "ECON1", "ECON2", "ECON3", "ECON4", "ECON5", "ECON6", "ECON7",
                                            "STATUS", "SSOC", "PISEL", "FLAGSCLEAR", "BACONENTRY", "DATAENTRY", "RXEXIT" };
        strcpy(periph, "QSPI0");
        strcpy(name, regs[(size_t)(a - b) / 4u]);
        return 1;
    }
=======
        return 1;
    }
    b = (const volatile uint8_t *)Vmcu_AurixQspi;
    if (a >= b && a < b + sizeof Vmcu_AurixQspi && ((size_t)(a - b) % 4u) == 0u) {
        static const char *const regs[] = { "GLOBALCON", "ECON0", "ECON1", "ECON2", "ECON3", "ECON4", "ECON5", "ECON6", "ECON7",
                                            "STATUS", "SSOC", "PISEL", "FLAGSCLEAR", "BACONENTRY", "DATAENTRY", "RXEXIT" };
        size_t m = (size_t)(a - b) / sizeof(Vmcu_QspiRegs), r = ((size_t)(a - b) % sizeof(Vmcu_QspiRegs)) / 4u;
        sprintf(periph, "QSPI%u", (unsigned)m);
        strcpy(name, regs[r]);
        return 1;
    }
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-meta-c-2 replace=vmcu/aurix/meta.c
<<<<<<< FIND
    reg("CCUCON0", SCU->CCUCON0, "[\"STMDIV\",0,4],[\"CLKSEL\",28,2]");
    end_list();
    put("]},{\"name\":\"QSPI0\",\"regs\":[");
    reg("GLOBALCON", QSPI0->GLOBALCON, "[\"TQ\",0,8],[\"EN\",24,1],[\"MS\",25,2]");
    for (i = 0u; i < 2u; i++) {
        char nm[16];
        sprintf(nm, "ECON%u", i);
        reg(nm, QSPI0->ECON[i], "[\"Q\",0,6],[\"A\",6,2],[\"B\",8,2],[\"C\",10,2],[\"CPH\",12,1],[\"CPOL\",13,1],[\"BE\",15,2]");
    }
    reg("STATUS", QSPI0->STATUS, "[\"ERRORFLAGS\",0,9],[\"TXF\",9,1],[\"RXF\",10,1],[\"PT1F\",11,1],[\"RXFIFOLEVEL\",18,3],[\"TXFIFOLEVEL\",24,3]");
    reg("SSOC", QSPI0->SSOC, "[\"AOL\",0,16],[\"OEN\",16,16]");
    reg("PISEL", QSPI0->PISEL, "[\"MRIS\",0,3]");
    reg("BACONENTRY", QSPI0->BACONENTRY, "[\"LAST\",0,1],[\"IDLE\",4,3],[\"LEAD\",10,3],[\"TRAIL\",16,3],[\"MSB\",21,1],[\"BYTE\",22,1],[\"DL\",23,5],[\"CS\",28,4]");
    reg("DATAENTRY", QSPI0->DATAENTRY, "");
    reg("RXEXIT", QSPI0->RXEXIT, "");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < 1024u; pin++) {
=======
    reg("CCUCON0", SCU->CCUCON0, "[\"STMDIV\",0,4],[\"CLKSEL\",28,2]");
    end_list();
    for (k = 0u; k < VMCU_QSPI_MODULES; k++) {
        Vmcu_QspiRegs *q = QSPI(k);
        put("]},{\"name\":\"QSPI%u\",\"regs\":[", k);
        reg("GLOBALCON", q->GLOBALCON, "[\"TQ\",0,8],[\"EN\",24,1],[\"MS\",25,2]");
        for (i = 0u; i < 2u; i++) {
            char nm[16];
            sprintf(nm, "ECON%u", i);
            reg(nm, q->ECON[i], "[\"Q\",0,6],[\"A\",6,2],[\"B\",8,2],[\"C\",10,2],[\"CPH\",12,1],[\"CPOL\",13,1],[\"BE\",15,2]");
        }
        reg("STATUS", q->STATUS, "[\"ERRORFLAGS\",0,9],[\"TXF\",9,1],[\"RXF\",10,1],[\"PT1F\",11,1],[\"RXFIFOLEVEL\",18,3],[\"TXFIFOLEVEL\",24,3]");
        reg("SSOC", q->SSOC, "[\"AOL\",0,16],[\"OEN\",16,16]");
        reg("PISEL", q->PISEL, "[\"MRIS\",0,3]");
        reg("BACONENTRY", q->BACONENTRY, "[\"LAST\",0,1],[\"IDLE\",4,3],[\"LEAD\",10,3],[\"TRAIL\",16,3],[\"MSB\",21,1],[\"BYTE\",22,1],[\"DL\",23,5],[\"CS\",28,4]");
        reg("DATAENTRY", q->DATAENTRY, "");
        reg("RXEXIT", q->RXEXIT, "");
        end_list();
    }
    put("]}],\"pins\":[");
    for (pin = 0u; pin < 1024u; pin++) {
>>>>>>> REPLACE
```

`vmcu/aurix/qspi.c` (14 edits):

```c id=t1-vmcu-aurix-qspi-c-1 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
/* aurix/qspi.c - QSPI0 in master mode.
 * A DATAENTRY write queues {current BACONENTRY, data} in the TX FIFO. While GLOBALCON.EN = 1 and MS = 0
=======
/* aurix/qspi.c - QSPI0..QSPI3 in master mode; only the bench's module (Vmcu_SpiBenchMcu.module) is on the wire.
 * A write to another module is stored and warns once: nothing is connected to it on this board.
 * A DATAENTRY write queues {current BACONENTRY, data} in the TX FIFO. While GLOBALCON.EN = 1 and MS = 0
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-2 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
#define NEVER UINT64_MAX

Vmcu_QspiRegs Vmcu_AurixQspi0;

typedef struct { uint32_t bacon, data; } TxEntry;
=======
#define NEVER UINT64_MAX

Vmcu_QspiRegs Vmcu_AurixQspi[VMCU_QSPI_MODULES];

typedef struct { uint32_t bacon, data; } TxEntry;
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-3 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
static uint32_t s_lastPop;
static uint8_t  s_warned;

#define W_MS    1u
=======
static uint32_t s_lastPop;
static uint8_t  s_warned;
static uint8_t  s_mod;                 /* the module on the wire */
static uint8_t  s_otherWarned;         /* bit n: QSPIn (not on the wire) has warned */

#define Q QSPI(s_mod)

#define W_MS    1u
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-4 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("%s", text);
}

=======
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("QSPI%u %s", (unsigned)s_mod, text);
}

>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-5 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
static void update_status(void)
{
    uint32_t st = QSPI0->STATUS & QSPI_STATUS_FLAGS;
    st |= (uint32_t)s_rxCount << QSPI_STATUS_RXFIFOLEVEL_SHIFT;
    st |= (uint32_t)s_txCount << QSPI_STATUS_TXFIFOLEVEL_SHIFT;
    QSPI0->STATUS = st;
}

=======
static void update_status(void)
{
    uint32_t st = Q->STATUS & QSPI_STATUS_FLAGS;
    st |= (uint32_t)s_rxCount << QSPI_STATUS_RXFIFOLEVEL_SHIFT;
    st |= (uint32_t)s_txCount << QSPI_STATUS_TXFIFOLEVEL_SHIFT;
    Q->STATUS = st;
}

>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-6 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(&Vmcu_AurixQspi0, 0, sizeof Vmcu_AurixQspi0);
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > QSPI_STATUS_LEVEL_MASK) s_depth = QSPI_STATUS_LEVEL_MASK;
=======
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(Vmcu_AurixQspi, 0, sizeof Vmcu_AurixQspi);
    s_mod = (b != NULL && b->mcu.module < VMCU_QSPI_MODULES) ? b->mcu.module : 0u;
    s_otherWarned = 0u;
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > QSPI_STATUS_LEVEL_MASK) s_depth = QSPI_STATUS_LEVEL_MASK;
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-7 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t g = QSPI0->GLOBALCON, econ, bacon, hz, unit, abc, bits;
    uint8_t cs;
    if (s_busy || s_txCount == 0u || !(g & QSPI_GLOBALCON_EN)) return;
    if (field(g, QSPI_GLOBALCON_MS_SHIFT, QSPI_GLOBALCON_MS_MASK) != 0u) {
        warn_once(W_MS, "QSPI0 GLOBALCON.MS != 0: slave mode is not modelled, the TX FIFO is not sent");
        return;
    }
    hz = module_hz();
    if (hz == 0u) {
        warn_once(W_CLK, "QSPI0 has no clock: the TX FIFO is not sent");
        return;
    }
=======
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t g = Q->GLOBALCON, econ, bacon, hz, unit, abc, bits;
    uint8_t cs;
    if (s_busy || s_txCount == 0u || !(g & QSPI_GLOBALCON_EN)) return;
    if (field(g, QSPI_GLOBALCON_MS_SHIFT, QSPI_GLOBALCON_MS_MASK) != 0u) {
        warn_once(W_MS, "GLOBALCON.MS != 0: slave mode is not modelled, the TX FIFO is not sent");
        return;
    }
    hz = module_hz();
    if (hz == 0u) {
        warn_once(W_CLK, "has no clock: the TX FIFO is not sent");
        return;
    }
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-8 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
    s_txHead = (uint8_t)((s_txHead + 1u) % QSPI_FIFO_MAX);
    s_txCount--;
    QSPI0->STATUS |= QSPI_STATUS_TXF;

    cs = (uint8_t)field(bacon, QSPI_BACON_CS_SHIFT, QSPI_BACON_CS_MASK);
    econ = QSPI0->ECON[cs & 7u];
    bits = field(bacon, QSPI_BACON_DL_SHIFT, QSPI_BACON_DL_MASK) + 1u;
    if (bacon & QSPI_BACON_BYTE) bits *= 8u;
    if (bits < 2u || bits > 32u) {
        warn_once(W_DL, "QSPI0 BACON.DL gives a frame outside 2..32 bits: 32 bits are sent");
        bits = bits < 2u ? 2u : 32u;
    }
=======
    s_txHead = (uint8_t)((s_txHead + 1u) % QSPI_FIFO_MAX);
    s_txCount--;
    Q->STATUS |= QSPI_STATUS_TXF;

    cs = (uint8_t)field(bacon, QSPI_BACON_CS_SHIFT, QSPI_BACON_CS_MASK);
    econ = Q->ECON[cs & 7u];
    bits = field(bacon, QSPI_BACON_DL_SHIFT, QSPI_BACON_DL_MASK) + 1u;
    if (bacon & QSPI_BACON_BYTE) bits *= 8u;
    if (bits < 2u || bits > 32u) {
        warn_once(W_DL, "BACON.DL gives a frame outside 2..32 bits: 32 bits are sent");
        bits = bits < 2u ? 2u : 32u;
    }
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-9 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
    s_frame.bits = (uint8_t)bits;
    s_frame.cont = (bacon & QSPI_BACON_LAST) ? 0u : 1u;
    s_frame.csDriven = (cs < VMCU_SPI_CS_LINES && (QSPI0->SSOC & QSPI_SSOC_OEN(cs))) ? 1u : 0u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (QSPI0->SSOC & QSPI_SSOC_AOL(cs))) ? 0u : 1u;
    s_frame.misoRouted = (b != NULL && (QSPI0->PISEL & QSPI_PISEL_MRIS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    s_frame.halfPeriodNs = ns_of((uint64_t)unit * abc, hz * 2u);
    s_frame.leadNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_LEAD_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
=======
    s_frame.bits = (uint8_t)bits;
    s_frame.cont = (bacon & QSPI_BACON_LAST) ? 0u : 1u;
    s_frame.csDriven = (cs < VMCU_SPI_CS_LINES && (Q->SSOC & QSPI_SSOC_OEN(cs))) ? 1u : 0u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (Q->SSOC & QSPI_SSOC_AOL(cs))) ? 0u : 1u;
    s_frame.misoRouted = (b != NULL && (Q->PISEL & QSPI_PISEL_MRIS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    s_frame.halfPeriodNs = ns_of((uint64_t)unit * abc, hz * 2u);
    s_frame.leadNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_LEAD_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-10 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
    s_endAt = NEVER;
    if (s_rxCount >= s_depth) {
        QSPI0->STATUS |= QSPI_STATUS_ERR_RXOVF;   /* the new frame is lost */
    } else {
        s_rx[(s_rxHead + s_rxCount) % QSPI_FIFO_MAX] = w;
        s_rxCount++;
        QSPI0->STATUS |= QSPI_STATUS_RXF;
    }
    if (s_frameBacon & QSPI_BACON_LAST) QSPI0->STATUS |= QSPI_STATUS_PT1F;
    update_status();
}
=======
    s_endAt = NEVER;
    if (s_rxCount >= s_depth) {
        Q->STATUS |= QSPI_STATUS_ERR_RXOVF;   /* the new frame is lost */
    } else {
        s_rx[(s_rxHead + s_rxCount) % QSPI_FIFO_MAX] = w;
        s_rxCount++;
        Q->STATUS |= QSPI_STATUS_RXF;
    }
    if (s_frameBacon & QSPI_BACON_LAST) Q->STATUS |= QSPI_STATUS_PT1F;
    update_status();
}
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-11 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
int Qspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &QSPI0->RXEXIT) {
        if (s_rxCount == 0u) {
            QSPI0->STATUS |= QSPI_STATUS_ERR_RXUDF;
            warn_once(W_POP, "QSPI0 RXEXIT read with the RX FIFO empty (STATUS.RXFIFOLEVEL = 0): the value is stale");
            *value = s_lastPop;
            return 1;
=======
int Qspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &Q->RXEXIT) {
        if (s_rxCount == 0u) {
            Q->STATUS |= QSPI_STATUS_ERR_RXUDF;
            warn_once(W_POP, "RXEXIT read with the RX FIFO empty (STATUS.RXFIFOLEVEL = 0): the value is stale");
            *value = s_lastPop;
            return 1;
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-12 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
        s_rxHead = (uint8_t)((s_rxHead + 1u) % QSPI_FIFO_MAX);
        s_rxCount--;
        QSPI0->RXEXIT = s_lastPop;
        update_status();
        *value = s_lastPop;
        return 1;
    }
    if (addr == &QSPI0->FLAGSCLEAR) { *value = 0u; return 1; }
    return 0;
}
=======
        s_rxHead = (uint8_t)((s_rxHead + 1u) % QSPI_FIFO_MAX);
        s_rxCount--;
        Q->RXEXIT = s_lastPop;
        update_status();
        *value = s_lastPop;
        return 1;
    }
    if (addr == &Q->FLAGSCLEAR) { *value = 0u; return 1; }
    return 0;
}
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-13 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
int Qspi_OnWrite(volatile void *addr, uint32_t v)
{
    if (addr == &QSPI0->DATAENTRY) {
        QSPI0->DATAENTRY = v;
        if (s_txCount >= s_depth) {
            QSPI0->STATUS |= QSPI_STATUS_ERR_TXOVF;
            warn_once(W_FULL, "QSPI0 DATAENTRY written with the TX FIFO full: the entry is lost");
            update_status();
            return 1;
        }
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].bacon = QSPI0->BACONENTRY;
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].data = v;
        s_txCount++;
=======
int Qspi_OnWrite(volatile void *addr, uint32_t v)
{
    if (addr == &Q->DATAENTRY) {
        Q->DATAENTRY = v;
        if (s_txCount >= s_depth) {
            Q->STATUS |= QSPI_STATUS_ERR_TXOVF;
            warn_once(W_FULL, "DATAENTRY written with the TX FIFO full: the entry is lost");
            update_status();
            return 1;
        }
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].bacon = Q->BACONENTRY;
        s_tx[(s_txHead + s_txCount) % QSPI_FIFO_MAX].data = v;
        s_txCount++;
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-qspi-c-14 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
        return 1;
    }
    if (addr == &QSPI0->FLAGSCLEAR) {
        QSPI0->STATUS &= ~(v & QSPI_STATUS_FLAGS);
        update_status();
        return 1;
    }
    if (addr == &QSPI0->STATUS || addr == &QSPI0->RXEXIT) {
        Vmcu_Warn("write to read-only QSPI0 %s ignored", addr == &QSPI0->STATUS ? "STATUS" : "RXEXIT");
        return 1;
    }
    {
        const volatile uint8_t *a = (const volatile uint8_t *)addr, *base = (const volatile uint8_t *)QSPI0;
        if (a >= base && a < base + sizeof *QSPI0) {
            *(volatile uint32_t *)addr = v;
            if (addr == &QSPI0->GLOBALCON) kick();
            return 1;
        }
    }
    return 0;
}
=======
        return 1;
    }
    if (addr == &Q->FLAGSCLEAR) {
        Q->STATUS &= ~(v & QSPI_STATUS_FLAGS);
        update_status();
        return 1;
    }
    if (addr == &Q->STATUS || addr == &Q->RXEXIT) {
        Vmcu_Warn("write to read-only QSPI%u %s ignored", (unsigned)s_mod, addr == &Q->STATUS ? "STATUS" : "RXEXIT");
        return 1;
    }
    {
        const volatile uint8_t *a = (const volatile uint8_t *)addr, *base = (const volatile uint8_t *)Vmcu_AurixQspi;
        uint8_t m;
        if (a < base || a >= base + sizeof Vmcu_AurixQspi) return 0;
        *(volatile uint32_t *)addr = v;
        m = (uint8_t)((size_t)(a - base) / sizeof(Vmcu_QspiRegs));
        if (m != s_mod) {
            if (!(s_otherWarned & (1u << m))) {
                s_otherWarned |= (uint8_t)(1u << m);
                Vmcu_Warn("QSPI%u has nothing connected on this board (the board's SPI chips are on QSPI%u)", (unsigned)m, (unsigned)s_mod);
            }
            return 1;
        }
        if (addr == &Q->GLOBALCON) kick();
        return 1;
    }
}
>>>>>>> REPLACE
```

`vmcu/aurix/qspi.h` (1 edit):

```c id=t1-vmcu-aurix-qspi-h-1 replace=vmcu/aurix/qspi.h
<<<<<<< FIND
/* aurix/qspi.h - flavour-internal: the QSPI0 model, called from aurix.c */
#ifndef VMCU_AURIX_QSPI_H
=======
/* aurix/qspi.h - flavour-internal: the QSPI model (QSPI0..QSPI3), called from aurix.c */
#ifndef VMCU_AURIX_QSPI_H
>>>>>>> REPLACE
```

`vmcu/aurix/regs.h` (2 edits):

```c id=t1-vmcu-aurix-regs-h-1 replace=vmcu/aurix/regs.h
<<<<<<< FIND
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- QSPI0: SPI unit, master mode only ----------------
 * Positions follow the TC3xx manual except where marked lab layout. The lab drops the BACON
 * prescalers (IPRE, LPRE, TPRE): one delay unit is (TQ + 1) x (Q + 1) module clocks. */
=======
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- QSPI0..QSPI3: SPI units, master mode only ----------------
 * Only the board's module (Vmcu_SpiBenchMcu.module) is on the wire; the others keep their registers.
 * Positions follow the TC3xx manual except where marked lab layout. The lab drops the BACON
 * prescalers (IPRE, LPRE, TPRE): one delay unit is (TQ + 1) x (Q + 1) module clocks. */
>>>>>>> REPLACE
```

```c id=t1-vmcu-aurix-regs-h-2 replace=vmcu/aurix/regs.h
<<<<<<< FIND
    volatile uint32_t RXEXIT;        /* RX FIFO pop, read-only */
} Vmcu_QspiRegs;
extern Vmcu_QspiRegs Vmcu_AurixQspi0;
#define QSPI0 (&Vmcu_AurixQspi0)

#define QSPI_GLOBALCON_TQ_SHIFT   0u      /* time quantum: module clock / (TQ + 1) */
=======
    volatile uint32_t RXEXIT;        /* RX FIFO pop, read-only */
} Vmcu_QspiRegs;
#define VMCU_QSPI_MODULES 4u
extern Vmcu_QspiRegs Vmcu_AurixQspi[VMCU_QSPI_MODULES];
#define QSPI(n) (&Vmcu_AurixQspi[(n)])
#define QSPI0   QSPI(0u)
#define QSPI1   QSPI(1u)
#define QSPI2   QSPI(2u)
#define QSPI3   QSPI(3u)

#define QSPI_GLOBALCON_TQ_SHIFT   0u      /* time quantum: module clock / (TQ + 1) */
>>>>>>> REPLACE
```

`vmcu/vmcu.h` (1 edit):

```c id=t1-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
    uint32_t clockHz;                    /* SPI module clock in Hz, fixed by the MCU variant (lab); 0 = the chip's own clock */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
} Vmcu_SpiBenchMcu;

=======
    uint32_t clockHz;                    /* SPI module clock in Hz, fixed by the MCU variant (lab); 0 = the chip's own clock */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
    uint8_t  module;                     /* the SPI module on the wire: AURIX QSPIn (0..3); SPC58 0 (DSPI_0) */
} Vmcu_SpiBenchMcu;

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t1-tests-spi-test-h-1 t1-tools-variants-py-1 t1-tools-variants-py-2 t1-vmcu-aurix-meta-c-1 t1-vmcu-aurix-meta-c-2 t1-vmcu-aurix-qspi-c-1 t1-vmcu-aurix-qspi-c-2 t1-vmcu-aurix-qspi-c-3
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t1-vmcu-aurix-qspi-c-4 t1-vmcu-aurix-qspi-c-5 t1-vmcu-aurix-qspi-c-6 t1-vmcu-aurix-qspi-c-7 t1-vmcu-aurix-qspi-c-8 t1-vmcu-aurix-qspi-c-9 t1-vmcu-aurix-qspi-c-10 t1-vmcu-aurix-qspi-c-11
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t1-vmcu-aurix-qspi-c-12 t1-vmcu-aurix-qspi-c-13 t1-vmcu-aurix-qspi-c-14 t1-vmcu-aurix-qspi-h-1 t1-vmcu-aurix-regs-h-1 t1-vmcu-aurix-regs-h-2 t1-vmcu-vmcu-h-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
RESULT (aurix, reference): 320/320 passed
```

Run: `python tests/test_variants.py`
Expected:

```text
Ran 57 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 451/451 passed` and `RESULT (spc58, reference): 438/438 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/spi_test.h tests/test_qspi_aurix.c tests/test_variants.py tools/variants.py vmcu/aurix/meta.c vmcu/aurix/qspi.c vmcu/aurix/qspi.h vmcu/aurix/regs.h vmcu/vmcu.h
git commit -m "feat(mcal-lab): QSPI0..QSPI3 in the AURIX model; only the bench's module is on the wire" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: SpiLabModule picks the QSPI module of the Spi driver

**Files:**
- Modify: `mcal/include/Spi.h`, `mcal/reference/aurix/Spi_Hw.c`, `mcal/src/aurix/Spi_Hw.c` (header comment only), `tools/gen_config.py`, `config/aurix/Mcal.arxml`, `config/spc58/Mcal.arxml`, `tests/config/aurix/Mcal.arxml`, `tests/config/spc58/Mcal.arxml`
- Test: `tests/test_gen.py`, `tests/test_spi.c`

**Interfaces:**
- Consumes: Task 1's `QSPI(n)` and `spi_module(mcu)`.
- Produces: `uint8 Module;` in `Spi_ConfigType`; `/SpiDriver/SpiLabModule` (integer) in every `Mcal.arxml`, generated into `Spi_PBcfg.c` as `    0u,   /* SpiLabModule: QSPIn */`; generator errors `missing parameter SpiLabModule`, `<path>: 4 is outside 0..3`, `<path>: 1, SPC58 has DSPI_0 only`; a device whose `SpiHwUnit` is not `QSPI<SpiLabModule>` is refused; `spi_wiring_problems` reports `/EcucConfig/Spi/SpiDriver/SpiLabModule: 0, <board> needs 2`. The reference driver keeps `static Vmcu_QspiRegs *s_q = QSPI0;` and sets it from `QSPI(cfg->Module)` in Init, so DeInit and the frame push use the module saved at Init.

The learner's `mcal/src/aurix/Spi_Hw.c` changes only in its header comment, so the learner suites keep their failure count.

- [ ] **Step 1: Write the failing tests**

`tests/test_gen.py` (2 edits):

```python id=t2-tests-test-gen-py-1 replace=tests/test_gen.py
<<<<<<< FIND
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, TRUE, FALSE, 0u, 1u, 4000000u, 0x00AA1131u, 0x00000000u },", c)

    def test_spi_baud_rate_rounds_down(self):
=======
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, TRUE, FALSE, 0u, 1u, 4000000u, 0x00AA1131u, 0x00000000u },", c)

    def test_spi_module_is_generated(self):
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    0u,   /* SpiLabModule: QSPI0 */", c)
        rc, _, _, c = (Arxml().set("SpiDriver", "SpiLabModule", 2).set("Sbc", "SpiHwUnit", "QSPI2")
                       .set("Eeprom", "SpiHwUnit", "QSPI2").generate("Spi_PBcfg.c"))
        self.assertEqual(rc, 0)
        self.assertIn("    2u,   /* SpiLabModule: QSPI2 */", c)
        rc, _, _, c = Arxml("spc58").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    0u,   /* SpiLabModule: DSPI_0 */", c)

    def test_spi_baud_rate_rounds_down(self):
>>>>>>> REPLACE
```

```python id=t2-tests-test-gen-py-2 replace=tests/test_gen.py
<<<<<<< FIND
                          "/EeWriteSeq/SpiInterruptibleSequence", "not allowed")

    def test_module_clock_out_of_range(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModuleClockHz", 0), "/SpiDriver/SpiLabModuleClockHz", "outside 1 MHz..300 MHz")
=======
                          "/EeWriteSeq/SpiInterruptibleSequence", "not allowed")

    def test_spi_module_missing_or_out_of_range(self):
        self.expect_error(Arxml().remove("SpiDriver", "SpiLabModule"), "/SpiDriver/SpiLabModule", "missing parameter SpiLabModule")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 4), "/SpiDriver/SpiLabModule", "4 is outside 0..3")
        self.expect_error(Arxml("spc58").set("SpiDriver", "SpiLabModule", 1), "/SpiDriver/SpiLabModule",
                          "1, SPC58 has DSPI_0 only")

    def test_device_on_another_qspi_than_the_module(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 2), "/Sbc/SpiHwUnit",
                          "'QSPI0' is not the SPI unit of this aurix (QSPI2)")

    def test_module_clock_out_of_range(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModuleClockHz", 0), "/SpiDriver/SpiLabModuleClockHz", "outside 1 MHz..300 MHz")
>>>>>>> REPLACE
```

`tests/test_spi.c` (4 edits):

```c id=t2-tests-test-spi-c-1 replace=tests/test_spi.c
<<<<<<< FIND
{
#if defined(VMCU_AURIX)
    VMCU_WRITE32(QSPI0->GLOBALCON, 0u);
#else
    VMCU_MODIFY32(DSPI_0->MCR, DSPI_MCR_HALT, DSPI_MCR_HALT);
=======
{
#if defined(VMCU_AURIX)
    VMCU_WRITE32(QSPI(Bench_Config.mcu.module)->GLOBALCON, 0u);
#else
    VMCU_MODIFY32(DSPI_0->MCR, DSPI_MCR_HALT, DSPI_MCR_HALT);
>>>>>>> REPLACE
```

```c id=t2-tests-test-spi-c-2 replace=tests/test_spi.c
<<<<<<< FIND
    EXPECT_TRUE(ee->BaudrateHz <= Bench_Config.eeprom.sclkMaxHz);
    EXPECT_EQ(Spi_Config.MisoSelect, Bench_Config.mcu.misoSelect);
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame].DataWidth, Bench_Config.sbc.frameBits);
}
=======
    EXPECT_TRUE(ee->BaudrateHz <= Bench_Config.eeprom.sclkMaxHz);
    EXPECT_EQ(Spi_Config.MisoSelect, Bench_Config.mcu.misoSelect);
    EXPECT_EQ(Spi_Config.Module, Bench_Config.mcu.module);
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame].DataWidth, Bench_Config.sbc.frameBits);
}
>>>>>>> REPLACE
```

```c id=t2-tests-test-spi-c-3 replace=tests/test_spi.c
<<<<<<< FIND
    Spi_Init(&Spi_Config);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI0->PISEL) & QSPI_PISEL_MRIS_MASK, Bench_Config.mcu.misoSelect);
    /* SBC: mode 1 (CPHA 1) so CPH = 0; EEPROM: mode 0 so CPH = 1 (latch on the leading edge) */
    EXPECT_EQ(VMCU_READ32(QSPI0->ECON[0]), Spi_Config.Devices[SBC_DEV].HwTiming);
    EXPECT_EQ(VMCU_READ32(QSPI0->ECON[1]), Spi_Config.Devices[EE_DEV].HwTiming | QSPI_ECON_CPH);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));   /* both CS driven, active low */
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), QSPI_GLOBALCON_EN);                     /* master, TQ 0, running */
#else
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]) & SIUL2_IMCR_SSS_MASK, Bench_Config.mcu.misoSelect);
=======
    Spi_Init(&Spi_Config);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->PISEL) & QSPI_PISEL_MRIS_MASK, Bench_Config.mcu.misoSelect);
    /* SBC: mode 1 (CPHA 1) so CPH = 0; EEPROM: mode 0 so CPH = 1 (latch on the leading edge) */
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->ECON[0]), Spi_Config.Devices[SBC_DEV].HwTiming);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->ECON[1]), Spi_Config.Devices[EE_DEV].HwTiming | QSPI_ECON_CPH);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->SSOC), QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));   /* both CS driven, active low */
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->GLOBALCON), QSPI_GLOBALCON_EN);                     /* master, TQ 0, running */
#else
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]) & SIUL2_IMCR_SSS_MASK, Bench_Config.mcu.misoSelect);
>>>>>>> REPLACE
```

```c id=t2-tests-test-spi-c-4 replace=tests/test_spi.c
<<<<<<< FIND
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->PISEL), 0u);
#else
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_RESET);
=======
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI(Bench_Config.mcu.module)->PISEL), 0u);
#else
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_RESET);
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t2-tests-test-gen-py-1 t2-tests-test-gen-py-2 t2-tests-test-spi-c-1 t2-tests-test-spi-c-2 t2-tests-test-spi-c-3 t2-tests-test-spi-c-4
```

- [ ] **Step 2: Run the tests to see them fail**

The generator does not know the parameter, and `Spi_ConfigType` has no `Module`:

Run: `python tests/test_gen.py`
Expected:

```text
ERROR: test_device_on_another_qspi_than_the_module (__main__.InvalidSpiConfigurations.test_device_on_another_qspi_than_the_module)
ERROR: test_spi_module_missing_or_out_of_range (__main__.InvalidSpiConfigurations.test_spi_module_missing_or_out_of_range)
FAIL: test_spi_module_is_generated (__main__.ValidConfigurations.test_spi_module_is_generated)
Ran 60 tests in …s
FAILED (failures=1, errors=2)
```

Run: `python tools/build.py test --flavor aurix --ref --step 9`
Expected (then):

```text
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_spi.c:130:26: error: no member named 'Module' in 'Spi_ConfigType'
1 error generated.
```

- [ ] **Step 3: Add SpiLabModule to the driver, the generator and the configurations**

`config/aurix/Mcal.arxml` (1 edit):

```xml id=t2-config-aurix-mcal-arxml-1 replace=config/aurix/Mcal.arxml
<<<<<<< FIND
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
=======
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModule</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
>>>>>>> REPLACE
```

`config/spc58/Mcal.arxml` (1 edit):

```xml id=t2-config-spc58-mcal-arxml-1 replace=config/spc58/Mcal.arxml
<<<<<<< FIND
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
=======
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModule</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
>>>>>>> REPLACE
```

`mcal/include/Spi.h` (1 edit):

```c id=t2-mcal-include-spi-h-1 replace=mcal/include/Spi.h
<<<<<<< FIND
    uint8                               MisoSelect;   /* lab SpiLabMisoSelect: SPC58 IMCR SSS / AURIX PISEL.MRIS */
    uint8                               TimeQuantum;  /* AURIX GLOBALCON.TQ (shared by all devices); SPC58: 0 */
} Spi_ConfigType;

=======
    uint8                               MisoSelect;   /* lab SpiLabMisoSelect: SPC58 IMCR SSS / AURIX PISEL.MRIS */
    uint8                               TimeQuantum;  /* AURIX GLOBALCON.TQ (shared by all devices); SPC58: 0 */
    uint8                               Module;       /* lab SpiLabModule: AURIX n of QSPIn; SPC58: 0 (DSPI_0) */
} Spi_ConfigType;

>>>>>>> REPLACE
```

`mcal/reference/aurix/Spi_Hw.c` (3 edits):

```c id=t2-mcal-reference-aurix-spi-hw-c-1 replace=mcal/reference/aurix/Spi_Hw.c
<<<<<<< FIND
/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPI0 as master.
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
=======
/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPIn as master, n = cfg->Module (SpiLabModule).
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
>>>>>>> REPLACE
```

```c id=t2-mcal-reference-aurix-spi-hw-c-2 replace=mcal/reference/aurix/Spi_Hw.c
<<<<<<< FIND
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 ssoc = 0u;
    uint8 i;
    VMCU_WRITE32(QSPI0->PISEL, cfg->MisoSelect & QSPI_PISEL_MRIS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        const Spi_ExternalDeviceConfigType *d = &cfg->Devices[i];
        /* CPH = 1 latches on the leading edge: that is SPI CPHA 0 */
        VMCU_WRITE32(QSPI0->ECON[d->CsId], d->HwTiming | (d->Cpha == 0u ? QSPI_ECON_CPH : 0u) | (d->Cpol != 0u ? QSPI_ECON_CPOL : 0u));
        if (d->CsEnabled) ssoc |= QSPI_SSOC_OEN(d->CsId);
        if (d->CsActiveHigh) ssoc |= QSPI_SSOC_AOL(d->CsId);
    }
    VMCU_WRITE32(QSPI0->SSOC, ssoc);
    VMCU_WRITE32(QSPI0->GLOBALCON, QSPI_GLOBALCON_EN | ((uint32)cfg->TimeQuantum << QSPI_GLOBALCON_TQ_SHIFT));   /* MS = 0: master */
}

void Spi_Hw_DeInit(void)
{
    VMCU_WRITE32(QSPI0->GLOBALCON, 0u);
    VMCU_WRITE32(QSPI0->SSOC, 0u);
    VMCU_WRITE32(QSPI0->PISEL, 0u);
}

=======
#include "vmcu.h"

static Vmcu_QspiRegs *s_q = QSPI0;   /* the configured module, kept from Spi_Hw_Init for the calls without cfg */

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 ssoc = 0u;
    uint8 i;
    s_q = QSPI(cfg->Module);
    VMCU_WRITE32(s_q->PISEL, cfg->MisoSelect & QSPI_PISEL_MRIS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        const Spi_ExternalDeviceConfigType *d = &cfg->Devices[i];
        /* CPH = 1 latches on the leading edge: that is SPI CPHA 0 */
        VMCU_WRITE32(s_q->ECON[d->CsId], d->HwTiming | (d->Cpha == 0u ? QSPI_ECON_CPH : 0u) | (d->Cpol != 0u ? QSPI_ECON_CPOL : 0u));
        if (d->CsEnabled) ssoc |= QSPI_SSOC_OEN(d->CsId);
        if (d->CsActiveHigh) ssoc |= QSPI_SSOC_AOL(d->CsId);
    }
    VMCU_WRITE32(s_q->SSOC, ssoc);
    VMCU_WRITE32(s_q->GLOBALCON, QSPI_GLOBALCON_EN | ((uint32)cfg->TimeQuantum << QSPI_GLOBALCON_TQ_SHIFT));   /* MS = 0: master */
}

void Spi_Hw_DeInit(void)
{
    VMCU_WRITE32(s_q->GLOBALCON, 0u);
    VMCU_WRITE32(s_q->SSOC, 0u);
    VMCU_WRITE32(s_q->PISEL, 0u);
}

>>>>>>> REPLACE
```

```c id=t2-mcal-reference-aurix-spi-hw-c-3 replace=mcal/reference/aurix/Spi_Hw.c
<<<<<<< FIND
                   ((uint32)dev->CsId << QSPI_BACON_CS_SHIFT) | (ch->LsbFirst ? 0u : QSPI_BACON_MSB) |
                   (last ? QSPI_BACON_LAST : 0u);
    VMCU_WRITE32(QSPI0->BACONENTRY, bacon);
    VMCU_WRITE32(QSPI0->DATAENTRY, data);
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 status = VMCU_READ32(QSPI0->STATUS);
    if (((status >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK) == 0u) return FALSE;
    *rx = VMCU_READ32(QSPI0->RXEXIT);
    VMCU_WRITE32(QSPI0->FLAGSCLEAR, QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F);
    return TRUE;
}
=======
                   ((uint32)dev->CsId << QSPI_BACON_CS_SHIFT) | (ch->LsbFirst ? 0u : QSPI_BACON_MSB) |
                   (last ? QSPI_BACON_LAST : 0u);
    VMCU_WRITE32(s_q->BACONENTRY, bacon);
    VMCU_WRITE32(s_q->DATAENTRY, data);
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 status = VMCU_READ32(s_q->STATUS);
    if (((status >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK) == 0u) return FALSE;
    *rx = VMCU_READ32(s_q->RXEXIT);
    VMCU_WRITE32(s_q->FLAGSCLEAR, QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F);
    return TRUE;
}
>>>>>>> REPLACE
```

`mcal/src/aurix/Spi_Hw.c` (1 edit):

```c id=t2-mcal-src-aurix-spi-hw-c-1 replace=mcal/src/aurix/Spi_Hw.c
<<<<<<< FIND
/* aurix/Spi_Hw.c - SPI driver, AURIX part. YOUR CODE (exercise steps 9 and 10).
 * QSPI0 as master. Registers (vmcu/aurix/regs.h, QSPI_*):
 *   PISEL.MRIS       which pin is MISO: cfg->MisoSelect
 *   ECON[cs]         per chip select: the baud fields Q A B C (Spi_ExternalDeviceConfigType.HwTiming),
=======
/* aurix/Spi_Hw.c - SPI driver, AURIX part. YOUR CODE (exercise steps 9 and 10).
 * QSPIn as master, n = cfg->Module: QSPI(cfg->Module)->PISEL and so on; keep the pointer for the calls without cfg.
 * Registers (vmcu/aurix/regs.h, QSPI_*):
 *   PISEL.MRIS       which pin is MISO: cfg->MisoSelect
 *   ECON[cs]         per chip select: the baud fields Q A B C (Spi_ExternalDeviceConfigType.HwTiming),
>>>>>>> REPLACE
```

`tests/config/aurix/Mcal.arxml` (1 edit):

```xml id=t2-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>0</VALUE>
=======
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModule</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>0</VALUE>
>>>>>>> REPLACE
```

`tests/config/spc58/Mcal.arxml` (1 edit):

```xml id=t2-tests-config-spc58-mcal-arxml-1 replace=tests/config/spc58/Mcal.arxml
<<<<<<< FIND
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>2</VALUE>
=======
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModule</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>2</VALUE>
>>>>>>> REPLACE
```

`tools/gen_config.py` (7 edits):

```python id=t2-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, chip_nets, load_set, max_alt, pin_by_name

# ----------------------------------------------------------------------------- flavour data
=======

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, chip_nets, load_set, max_alt, pin_by_name, spi_module

# ----------------------------------------------------------------------------- flavour data
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-2 replace=tools/gen_config.py
<<<<<<< FIND
def spi_wiring_problems(modules, vs):
    """The configuration against the board of a variant set: every SPI output pin in its alternate
    function, MISO an input, SpiLabMisoSelect and SpiLabModuleClockHz as the MCU variant needs.
    Returns a list of problems (empty if the configuration fits)."""
    mcu = vs["mcu"]
=======
def spi_wiring_problems(modules, vs):
    """The configuration against the board of a variant set: every SPI output pin in its alternate
    function, MISO an input, SpiLabModule, SpiLabMisoSelect and SpiLabModuleClockHz as the MCU variant needs.
    Returns a list of problems (empty if the configuration fits)."""
    mcu = vs["mcu"]
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-3 replace=tools/gen_config.py
<<<<<<< FIND
        return problems
    drv = drivers[0]
    for param, want in (("SpiLabMisoSelect", pins["miso"]["select"]), ("SpiLabModuleClockHz", mcu["spiClockHz"])):
        got = first(drv, param)
        if got != str(want):
=======
        return problems
    drv = drivers[0]
    for param, want in (("SpiLabModule", spi_module(mcu)), ("SpiLabMisoSelect", pins["miso"]["select"]),
                        ("SpiLabModuleClockHz", mcu["spiClockHz"])):
        got = first(drv, param)
        if got != str(want):
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-4 replace=tools/gen_config.py
<<<<<<< FIND
        cancel_api = self.need_bool(g, "SpiCancelApi")
        miso = self.need_int(drv, "SpiLabMisoSelect")
        self.spi_clock_hz = self.need_int(drv, "SpiLabModuleClockHz")
        if self.spi_clock_hz is not None and not 1000000 <= self.spi_clock_hz <= 300000000:
            self.error(drv.path + "/SpiLabModuleClockHz", "%d Hz is outside 1 MHz..300 MHz" % self.spi_clock_hz)
            self.spi_clock_hz = None
        if self.spi_clock_hz is None:
            return
        miso_max = 7 if self.flavor == "aurix" else 15
        if miso is not None and not 0 <= miso <= miso_max:
            self.error(drv.path + "/SpiLabMisoSelect", "%d is outside 0..%d" % (miso, miso_max))
        unit_name = "QSPI0" if self.flavor == "aurix" else "DSPI_0"
        for kind in ("SpiChannel", "SpiJob", "SpiSequence"):
            if len(drv.children(kind)) > SPI_MAX_TABLE:
=======
        cancel_api = self.need_bool(g, "SpiCancelApi")
        miso = self.need_int(drv, "SpiLabMisoSelect")
        module = self.need_int(drv, "SpiLabModule")
        if module is not None and self.flavor == "aurix" and not 0 <= module <= 3:
            self.error(drv.path + "/SpiLabModule", "%d is outside 0..3" % module)
            module = None
        elif module is not None and self.flavor != "aurix" and module != 0:
            self.error(drv.path + "/SpiLabModule", "%d, SPC58 has DSPI_0 only" % module)
            module = None
        self.spi_clock_hz = self.need_int(drv, "SpiLabModuleClockHz")
        if self.spi_clock_hz is not None and not 1000000 <= self.spi_clock_hz <= 300000000:
            self.error(drv.path + "/SpiLabModuleClockHz", "%d Hz is outside 1 MHz..300 MHz" % self.spi_clock_hz)
            self.spi_clock_hz = None
        if self.spi_clock_hz is None or module is None:
            return
        miso_max = 7 if self.flavor == "aurix" else 15
        if miso is not None and not 0 <= miso <= miso_max:
            self.error(drv.path + "/SpiLabMisoSelect", "%d is outside 0..%d" % (miso, miso_max))
        unit_name = "QSPI%d" % module if self.flavor == "aurix" else "DSPI_0"
        for kind in ("SpiChannel", "SpiJob", "SpiSequence"):
            if len(drv.children(kind)) > SPI_MAX_TABLE:
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-5 replace=tools/gen_config.py
<<<<<<< FIND
        if self.errors:
            return
        self.write_spi(devices, channels, jobs, seqs, miso, level, buffers, inter_ok, hw_api, cancel_api)

    def spi_timing(self, d):
=======
        if self.errors:
            return
        self.write_spi(devices, channels, jobs, seqs, miso, module, level, buffers, inter_ok, hw_api, cancel_api)

    def spi_timing(self, d):
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-6 replace=tools/gen_config.py
<<<<<<< FIND
        return True

    def write_spi(self, devices, channels, jobs, seqs, miso, level, buffers, inter_ok, hw_api, cancel_api):
        onoff = lambda b: "STD_ON" if b else "STD_OFF"
        h = self.header("Spi_Cfg.h") + "#ifndef SPI_CFG_H\n#define SPI_CFG_H\n\n"
=======
        return True

    def write_spi(self, devices, channels, jobs, seqs, miso, module, level, buffers, inter_ok, hw_api, cancel_api):
        onoff = lambda b: "STD_ON" if b else "STD_OFF"
        h = self.header("Spi_Cfg.h") + "#ifndef SPI_CFG_H\n#define SPI_CFG_H\n\n"
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-7 replace=tools/gen_config.py
<<<<<<< FIND
        c += "    Spi_Channels, %du, Spi_Jobs, %du, Spi_Sequences, %du, Spi_Devices, %du,\n" % (
            len(channels), len(jobs), len(seqs), len(devices))
        c += "    %du,   /* SpiLabMisoSelect */\n    0u,    /* %s */\n};\n" % (
            miso, "GLOBALCON.TQ" if self.flavor == "aurix" else "unused on SPC58")
        self.files["Spi_Cfg.h"] = h
        self.files["Spi_PBcfg.c"] = c
=======
        c += "    Spi_Channels, %du, Spi_Jobs, %du, Spi_Sequences, %du, Spi_Devices, %du,\n" % (
            len(channels), len(jobs), len(seqs), len(devices))
        c += "    %du,   /* SpiLabMisoSelect */\n    0u,    /* %s */\n    %du,   /* SpiLabModule: %s */\n};\n" % (
            miso, "GLOBALCON.TQ" if self.flavor == "aurix" else "unused on SPC58", module, "QSPI%d" % module if self.flavor == "aurix" else "DSPI_0")
        self.files["Spi_Cfg.h"] = h
        self.files["Spi_PBcfg.c"] = c
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t2-config-aurix-mcal-arxml-1 t2-config-spc58-mcal-arxml-1 t2-mcal-include-spi-h-1 t2-mcal-reference-aurix-spi-hw-c-1 t2-mcal-reference-aurix-spi-hw-c-2 t2-mcal-reference-aurix-spi-hw-c-3 t2-mcal-src-aurix-spi-hw-c-1 t2-tests-config-aurix-mcal-arxml-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t2-tests-config-spc58-mcal-arxml-1 t2-tools-gen-config-py-1 t2-tools-gen-config-py-2 t2-tools-gen-config-py-3 t2-tools-gen-config-py-4 t2-tools-gen-config-py-5 t2-tools-gen-config-py-6 t2-tools-gen-config-py-7
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_gen.py`
Expected:

```text
Ran 60 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref --step 9`
Expected:

```text
RESULT (aurix, reference): 437/437 passed
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 454/454 passed` and `RESULT (spc58, reference): 441/441 passed`.

- [ ] **Step 5: Commit**

```bash
git add config/aurix/Mcal.arxml config/spc58/Mcal.arxml mcal/include/Spi.h mcal/reference/aurix/Spi_Hw.c mcal/src/aurix/Spi_Hw.c tests/config/aurix/Mcal.arxml tests/config/spc58/Mcal.arxml tests/test_gen.py tests/test_spi.c tools/gen_config.py
git commit -m "feat(mcal-lab): SpiLabModule picks the QSPI module of the Spi driver" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: Fixture boards on QSPI1-3 and build.py test --test-mcu

**Files:**
- Create: `tests/devices/mcu/aurix-fx-q1.json`, `tests/devices/mcu/aurix-fx-q2.json`, `tests/devices/mcu/aurix-fx-q3.json`
- Modify: `tools/variants.py`, `tools/refcfg.py`, `tools/build.py`, `tests/config/aurix/Mcal.arxml`, `README.md`
- Test: `tests/test_variants.py`

**Interfaces:**
- Consumes: Task 1's `spi_module`, Task 2's `SpiLabModule`.
- Produces: in `variants`: `FIXTURE_DEVICES` (`tests/devices`, searched by `load` when `devices/` has no such name, never listed), `QSPI_MODULES = ["QSPI0", "QSPI1", "QSPI2", "QSPI3"]`; in `refcfg`: `_fit_mcu(root, vs)` (SPI pins and ALTs, `SpiLabModule`, `SpiLabMisoSelect`, `SpiLabModuleClockHz`, each device's `SpiHwUnit`), `_xml(root) -> str`, `fixture_arxml(vs) -> str`; in `build.py`: `test_set(flavor, test_mcu)`, `test_arxml(flavor, test_mcu)` (writes `build/<flavor>/test-mcu/Mcal.arxml`), `gen(..., arxml=None)`, the option `--test-mcu NAME` (test command only). The three boards use the pins of the spec's table and `aurix-1`'s side pins, straps and `BrakeSw` switch.

The test fixture's Dio bus moves from P02.0–P02.3 to P23.0–P23.3 (`PortPinId` 368–371, `DioPortId` 23), because QSPI3's only SLSO1 pin on a modelled port is P02.0.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py` (2 edits):

```python id=t3-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
                    "board.pins.l9966Int[1]: P33.3 is already used by board.pins.l9966Int[0]")

    def test_one_qspi_module_in_this_version(self):
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.qspi: 'QSPI2' is not one of QSPI0")

    def test_sensor_kinds_of_this_version(self):
        self.expect(lambda b: b["sensors"][0].update(kind="ntc"), "board.sensors[0].kind: 'ntc' is not one of switch")


=======
                    "board.pins.l9966Int[1]: P33.3 is already used by board.pins.l9966Int[0]")

    def test_qspi_modules_0_to_3(self):
        self.expect(lambda b: b.update(qspi="QSPI4"), "board.qspi: 'QSPI4' is not one of QSPI0, QSPI1, QSPI2, QSPI3")

    def test_pins_of_another_module(self):
        # aurix-1's pins are QSPI0 pins: on QSPI2 the table has none of these functions for them
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.sclk: P20.11 has no QSPI2_SCLK output (TC36x Table 2-9, page 63)")

    def test_sensor_kinds_of_this_version(self):
        self.expect(lambda b: b["sensors"][0].update(kind="ntc"), "board.sensors[0].kind: 'ntc' is not one of switch")


class FixtureBoards(unittest.TestCase):
    """The test-only boards in tests/devices/mcu: one on each of QSPI1..QSPI3, real TC36x pin options."""
    WANT = {   # module, pins (sclk, mosi, miso, cs0, cs1), ALTs (sclk, mosi, cs0, cs1), MRST letter as the MISO select
        "aurix-fx-q1": ("QSPI1", ("P10.2", "P10.3", "P10.1", "P20.8", "P20.9"), (3, 3, 4, 4), 0),   # MRSTA
        "aurix-fx-q2": ("QSPI2", ("P15.3", "P15.5", "P15.7", "P15.2", "P14.2"), (3, 3, 3, 3), 1),   # MRSTB
        "aurix-fx-q3": ("QSPI3", ("P02.7", "P02.6", "P22.1", "P02.4", "P02.0"), (3, 3, 3, 3), 3),   # MRSTD
    }

    def test_each_fixture_board_loads_with_its_module(self):
        for name, (q, pins, alts, select) in self.WANT.items():
            m = variants.load("mcu", name)
            self.assertEqual(m["spiUnit"], q, name)
            self.assertEqual(tuple(m["pins"][s]["pin"] for s in ("sclk", "mosi", "miso", "cs0", "cs1")), pins, name)
            self.assertEqual(tuple(m["pins"][s]["alt"] for s in ("sclk", "mosi", "cs0", "cs1")), alts, name)
            self.assertEqual(m["pins"]["miso"]["select"], select, name)
            self.assertEqual(variants.spi_module(m), int(q[-1]), name)

    def test_fixture_boards_are_not_listed(self):
        with self.assertRaises(variants.VariantError) as e:
            variants.load("mcu", "no-such-board")
        self.assertNotIn("aurix-fx", str(e.exception))

    def test_bench_names_the_module(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-fx-q2"))
        self.assertIn("{ 243u, 245u, 247u, { 242u, 226u }, 3u, 3u, { 3u, 3u }, 1u, VMCU_PULL_UP, 100000000u, 4u, 2u },", c)

    def test_each_fixture_board_is_solvable(self):
        for name in self.WANT:
            self.assertEqual(refcfg.solve(variants.load_set("SBC-A,EE-A," + name)), [], name)

    def test_the_moved_fixture_fits_its_board(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-fx-q3")
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
            with open(path, "w", encoding="utf-8") as f:
                f.write(refcfg.fixture_arxml(vs))
            m = gen_config.read_arxml(path)
        self.assertEqual(gen_config.spi_wiring_problems(m, vs), [])
        self.assertEqual(port_pin(m, "Bus0").value("PortPinId"), "368")   # the Dio test bus stays, on P23.0


>>>>>>> REPLACE
```

```python id=t3-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND
            self.assertEqual(gen_config.spi_wiring_problems(fixture(fl), variants.load_set(variants.default_set(fl))), [])

    def test_other_board_needs_other_pins_select_and_clock(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
=======
            self.assertEqual(gen_config.spi_wiring_problems(fixture(fl), variants.load_set(variants.default_set(fl))), [])

    def test_board_on_another_module_needs_spi_lab_module(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-fx-q2"))
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModule: 0, aurix-fx-q2 needs 2", p)

    def test_other_board_needs_other_pins_select_and_clock(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t3-tests-test-variants-py-1 t3-tests-test-variants-py-2
```

- [ ] **Step 2: Run the tests to see them fail**

There are no fixture boards and no `fixture_arxml` yet:

Run: `python tests/test_variants.py`
Expected:

```text
ERROR: test_bench_names_the_module (__main__.FixtureBoards.test_bench_names_the_module)
ERROR: test_each_fixture_board_is_solvable (__main__.FixtureBoards.test_each_fixture_board_is_solvable)
ERROR: test_each_fixture_board_loads_with_its_module (__main__.FixtureBoards.test_each_fixture_board_loads_with_its_module)
ERROR: test_the_moved_fixture_fits_its_board (__main__.FixtureBoards.test_the_moved_fixture_fits_its_board)
ERROR: test_board_on_another_module_needs_spi_lab_module (__main__.SpiWiring.test_board_on_another_module_needs_spi_lab_module)
FAIL: test_pins_of_another_module (__main__.BoardVariants.test_pins_of_another_module)
FAIL: test_qspi_modules_0_to_3 (__main__.BoardVariants.test_qspi_modules_0_to_3)
Ran 64 tests in …s
FAILED (failures=2, errors=5)
```

- [ ] **Step 3: Add the fixture boards, fixture_arxml and --test-mcu; move the Dio bus**

`README.md` (4 edits):

```markdown id=t3-readme-md-1 replace=README.md
<<<<<<< FIND
A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

**QSPI0** (master only; fQSPI is fixed by the MCU variant):

| Register | Meaning |
=======
A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

**QSPI0..QSPI3** (master only; fQSPI is fixed by the MCU variant). `QSPI(n)` is module n; only the board's module is on the wire (`SpiLabModule`), and a write to another one warns once:

| Register | Meaning |
>>>>>>> REPLACE
```

```markdown id=t3-readme-md-2 replace=README.md
<<<<<<< FIND
The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; and a module clock or MISO select out of range.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `aurix-1` is a real board: a TC36x whose pins come from its data sheet, with a TCAN2451 and three L9966 beside the bench; until the switch-over only the L9966 side pins (RST, SYNC, INT) and a switch on an L9966 IO pin are wired. `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.
=======
The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; a module clock or MISO select out of range; and an `SpiLabModule` outside 0..3 (SPC58: other than 0, DSPI_0 only), whose `QSPIn` every `SpiHwUnit` must name.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `aurix-1` is a real board: a TC36x whose pins come from its data sheet, with a TCAN2451 and three L9966 beside the bench; until the switch-over only the L9966 side pins (RST, SYNC, INT) and a switch on an L9966 IO pin are wired. `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.
>>>>>>> REPLACE
```

```markdown id=t3-readme-md-3 replace=README.md
<<<<<<< FIND
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S \| --seed N]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, `tests/test_datasheet.py`, (step 7) `tests/test_gen.py` and (step 8) the SPI wiring check of `config/F` against the variant set |
| `python tools/build.py app --variant SBC-B,EE-B,aurix-2` | build the app for another SPI variant set (the MCU variant picks the flavour); `--seed N --flavor F` for a random set |
| `python tools/build.py sheets --flavor F [--variant S \| --seed N] [--out DIR]` | write the datasheets of the set to `build/F/datasheet/` (or to `--out DIR`) |
=======
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S \| --seed N]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, `tests/test_datasheet.py`, (step 7) `tests/test_gen.py` and (step 8) the SPI wiring check of `config/F` against the variant set |
| `python tools/build.py test --ref --test-mcu aurix-fx-q2` | the whole suite on a test-only board (`tests/devices/mcu/`: `aurix-fx-q1..q3` on QSPI1..QSPI3), with the fixture config moved onto its pins |
| `python tools/build.py app --variant SBC-B,EE-B,aurix-2` | build the app for another SPI variant set (the MCU variant picks the flavour); `--seed N --flavor F` for a random set |
| `python tools/build.py sheets --flavor F [--variant S \| --seed N] [--out DIR]` | write the datasheets of the set to `build/F/datasheet/` (or to `--out DIR`) |
>>>>>>> REPLACE
```

```markdown id=t3-readme-md-4 replace=README.md
<<<<<<< FIND
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- SPI: one unit (QSPI0 or DSPI_0), master only, two CS lines, no DMA and no interrupts yet (milestone 3). The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0; DSPI has no EOQ queues and no continuous SCK.
- TCAN2451-Q1 model (`vmcu/dev_tcan2451.c`, real-board track R1, tested by `tests/test_dev_tcan2451.c`; not on the lab board until R3): a driver-focused subset of TI SLLSFO8C. Where the datasheet is silent or the model is simpler: a frame that breaks a timing limit (SCLK, tnCSS, tnCSH, tnCSD) is ignored and sets INT_3.SPIERR; watchdog times are nominal (no oscillator tolerance); the Q&A watchdog (WD_CONFIG = 11b) behaves as disabled; a write other than FFh to WD_INPUT_TRIG (15h) is ignored; every Restart holds nRST low for 2 ms (typical tNRST_TOG); there is no fail-safe mode, so a restart count past RSRT_CNTR_SEL sets INT_3.RSRT_CNT and the chip goes to Sleep. The watchdog periods follow Table 8-16 as printed, including its uneven WD_TIMER = 011b row (256/384/512/768 ms) and 20240 ms at WD_TIMER = 110b, WD_PRE = 01b; reserved entries run as 256 ms. SBC_CONFIG reads back the current mode in SBC_MODE_SEL.
- TCAN2451 datasheet inconsistency: §8.4 says the modes are selected in 8'h10[2:0], but §9.1.6 places SBC_MODE_SEL in SBC_CONFIG (0Ch) bits [3:2], and 10h is CAN_CNTRL_1. The model follows the register table.
=======
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- SPI: one unit on the wire (the board's QSPIn, or DSPI_0), master only, two CS lines, no DMA and no interrupts yet (milestone 3). The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0; DSPI has no EOQ queues and no continuous SCK.
- TCAN2451-Q1 model (`vmcu/dev_tcan2451.c`, real-board track R1, tested by `tests/test_dev_tcan2451.c`; not on the lab board until R3): a driver-focused subset of TI SLLSFO8C. Where the datasheet is silent or the model is simpler: a frame that breaks a timing limit (SCLK, tnCSS, tnCSH, tnCSD) is ignored and sets INT_3.SPIERR; watchdog times are nominal (no oscillator tolerance); the Q&A watchdog (WD_CONFIG = 11b) behaves as disabled; a write other than FFh to WD_INPUT_TRIG (15h) is ignored; every Restart holds nRST low for 2 ms (typical tNRST_TOG); there is no fail-safe mode, so a restart count past RSRT_CNTR_SEL sets INT_3.RSRT_CNT and the chip goes to Sleep. The watchdog periods follow Table 8-16 as printed, including its uneven WD_TIMER = 011b row (256/384/512/768 ms) and 20240 ms at WD_TIMER = 110b, WD_PRE = 01b; reserved entries run as 256 ms. SBC_CONFIG reads back the current mode in SBC_MODE_SEL.
- TCAN2451 datasheet inconsistency: §8.4 says the modes are selected in 8'h10[2:0], but §9.1.6 places SBC_MODE_SEL in SBC_CONFIG (0Ch) bits [3:2], and 10h is CAN_CNTRL_1. The model follows the register table.
>>>>>>> REPLACE
```

`tests/config/aurix/Mcal.arxml` (5 edits):

```xml id=t3-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>32</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>368</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t3-tests-config-aurix-mcal-arxml-2 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>33</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>369</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t3-tests-config-aurix-mcal-arxml-3 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>34</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>370</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t3-tests-config-aurix-mcal-arxml-4 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>35</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>371</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t3-tests-config-aurix-mcal-arxml-5 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
=======
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>23</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
>>>>>>> REPLACE
```

`tests/devices/mcu/aurix-fx-q1.json`:

```json id=t3-tests-devices-mcu-aurix-fx-q1-json create=tests/devices/mcu/aurix-fx-q1.json
{
  "name": "aurix-fx-q1",
  "flavor": "aurix",
  "chip": "tc36x",
  "spiClockHz": 100000000,
  "fifoDepth": 4,
  "board": {
    "qspi": "QSPI1",
    "sclk": "P10.2",
    "mtsr": "P10.3",
    "mrst": "P10.1",
    "cs": {
      "tcan": "P20.8",
      "l9966Pair": "P20.9",
      "l9966C": "P20.13"
    },
    "pins": {
      "l9966Rst": [
        "P33.0",
        "P33.0",
        "P33.1"
      ],
      "l9966Sync": "P33.2",
      "l9966Int": [
        "P33.3",
        "P33.5",
        "P33.6"
      ]
    },
    "l9966": [
      {
        "ctrlCfg": "LOW"
      },
      {
        "ctrlCfg": "HIGH"
      },
      {
        "ctrlCfg": "OPEN"
      }
    ],
    "sensors": [
      {
        "chip": 0,
        "io": 3,
        "kind": "switch",
        "to": "BAT",
        "name": "BrakeSw",
        "closed": false
      }
    ],
    "misoPull": "UP"
  }
}
```

`tests/devices/mcu/aurix-fx-q2.json`:

```json id=t3-tests-devices-mcu-aurix-fx-q2-json create=tests/devices/mcu/aurix-fx-q2.json
{
  "name": "aurix-fx-q2",
  "flavor": "aurix",
  "chip": "tc36x",
  "spiClockHz": 100000000,
  "fifoDepth": 4,
  "board": {
    "qspi": "QSPI2",
    "sclk": "P15.3",
    "mtsr": "P15.5",
    "mrst": "P15.7",
    "cs": {
      "tcan": "P15.2",
      "l9966Pair": "P14.2",
      "l9966C": "P14.6"
    },
    "pins": {
      "l9966Rst": [
        "P33.0",
        "P33.0",
        "P33.1"
      ],
      "l9966Sync": "P33.2",
      "l9966Int": [
        "P33.3",
        "P33.5",
        "P33.6"
      ]
    },
    "l9966": [
      {
        "ctrlCfg": "LOW"
      },
      {
        "ctrlCfg": "HIGH"
      },
      {
        "ctrlCfg": "OPEN"
      }
    ],
    "sensors": [
      {
        "chip": 0,
        "io": 3,
        "kind": "switch",
        "to": "BAT",
        "name": "BrakeSw",
        "closed": false
      }
    ],
    "misoPull": "UP"
  }
}
```

`tests/devices/mcu/aurix-fx-q3.json`:

```json id=t3-tests-devices-mcu-aurix-fx-q3-json create=tests/devices/mcu/aurix-fx-q3.json
{
  "name": "aurix-fx-q3",
  "flavor": "aurix",
  "chip": "tc36x",
  "spiClockHz": 100000000,
  "fifoDepth": 4,
  "board": {
    "qspi": "QSPI3",
    "sclk": "P02.7",
    "mtsr": "P02.6",
    "mrst": "P22.1",
    "cs": {
      "tcan": "P02.4",
      "l9966Pair": "P02.0",
      "l9966C": "P02.1"
    },
    "pins": {
      "l9966Rst": [
        "P33.0",
        "P33.0",
        "P33.1"
      ],
      "l9966Sync": "P33.2",
      "l9966Int": [
        "P33.3",
        "P33.5",
        "P33.6"
      ]
    },
    "l9966": [
      {
        "ctrlCfg": "LOW"
      },
      {
        "ctrlCfg": "HIGH"
      },
      {
        "ctrlCfg": "OPEN"
      }
    ],
    "sensors": [
      {
        "chip": 0,
        "io": 3,
        "kind": "switch",
        "to": "BAT",
        "name": "BrakeSw",
        "closed": false
      }
    ],
    "misoPull": "UP"
  }
}
```

`tools/build.py` (10 edits):

```python id=t3-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND
set seed:N:<flavor> instead. The tests always use the default set of their flavour; the step 8 check holds
config/<flavor>/Mcal.arxml against --variant or --seed (with --ref: the fixture configuration against the
default set). 'app' and 'sheets' write the set's datasheets to build/<flavor>/datasheet/ (open index.html); 'sheets --out DIR' writes them to DIR instead.
Needs clang and Python 3 (standard library only).
"""
=======
set seed:N:<flavor> instead. The tests always use the default set of their flavour; the step 8 check holds
config/<flavor>/Mcal.arxml against --variant or --seed (with --ref: the fixture configuration against the
default set). 'test --test-mcu NAME' runs the tests on MCU variant NAME instead of the default one (a test-only
board such as aurix-fx-q2 in tests/devices/mcu/), with the fixture configuration moved onto its pins
(tools/refcfg.py fixture_arxml); with --ref the step 8 check then holds that configuration against that board. 'app' and 'sheets' write the set's datasheets to build/<flavor>/datasheet/ (open index.html); 'sheets --out DIR' writes them to DIR instead.
Needs clang and Python 3 (standard library only).
"""
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-2 replace=tools/build.py
<<<<<<< FIND
import datasheet  # noqa: E402
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402

=======
import datasheet  # noqa: E402
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from refcfg import fixture_arxml  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402

>>>>>>> REPLACE
```

```python id=t3-tools-build-py-3 replace=tools/build.py
<<<<<<< FIND


def gen(flavor, kind, variant):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor>."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
    out = os.path.join(ROOT, "build", flavor, "gen", kind)
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", os.path.join(src, "Mcal.arxml"), "--board", os.path.join(src, "board.json"),
                        "--out", out, "--variant", variant])
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(os.path.join(src, "Mcal.arxml")))
    return out


=======


def gen(flavor, kind, variant, arxml=None):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor> (or arxml)."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
    arxml = arxml or os.path.join(src, "Mcal.arxml")
    out = os.path.join(ROOT, "build", flavor, "gen", kind)
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", arxml, "--board", os.path.join(src, "board.json"),
                        "--out", out, "--variant", variant])
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(arxml))
    return out


def test_set(flavor, test_mcu):
    """The variant set of the tests: the default one, or its SBC and EEPROM with MCU variant test_mcu."""
    return default_set(flavor) if test_mcu is None else ",".join(default_set(flavor).split(",")[:2] + [test_mcu])


def test_arxml(flavor, test_mcu):
    """The configuration of the tests: the fixture, or (test_mcu) the fixture moved onto that board."""
    if test_mcu is None:
        return os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml")
    path = os.path.join(ROOT, "build", flavor, "test-mcu", "Mcal.arxml")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(fixture_arxml(load_set(test_set(flavor, test_mcu))))
    return path


>>>>>>> REPLACE
```

```python id=t3-tools-build-py-4 replace=tools/build.py
<<<<<<< FIND


def build_tests(flavor, ref):
    gendir = gen(flavor, "test", default_set(flavor))
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
=======


def build_tests(flavor, ref, test_mcu=None):
    gendir = gen(flavor, "test", test_set(flavor, test_mcu), test_arxml(flavor, test_mcu))
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-5 replace=tools/build.py
<<<<<<< FIND


def check_spi_wiring(flavor, variant, ref):
    """Step 8: the configuration routes the SPI pins of the board and selects its MISO pin."""
    if ref:
        arxml, vs = os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml"), load_set(default_set(flavor))
    else:
        arxml, vs = os.path.join(ROOT, "config", flavor, "Mcal.arxml"), load_set(variant)
=======


def check_spi_wiring(flavor, variant, ref, test_mcu=None):
    """Step 8: the configuration routes the SPI pins of the board and selects its MISO pin."""
    if ref:
        arxml, vs = test_arxml(flavor, test_mcu), load_set(test_set(flavor, test_mcu))
    else:
        arxml, vs = os.path.join(ROOT, "config", flavor, "Mcal.arxml"), load_set(variant)
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-6 replace=tools/build.py
<<<<<<< FIND


def run_checks(step, ref, flavor, variant):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
=======


def run_checks(step, ref, flavor, variant, test_mcu=None):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-7 replace=tools/build.py
<<<<<<< FIND
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    if step >= 8:
        checks.append((8, "config_routes_the_spi_pins_of_the_variant", check_spi_wiring(flavor, variant, ref)))
    passed = 0
    for s, name, problems in checks:
=======
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    if step >= 8:
        checks.append((8, "config_routes_the_spi_pins_of_the_variant", check_spi_wiring(flavor, variant, ref, test_mcu)))
    passed = 0
    for s, name, problems in checks:
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-8 replace=tools/build.py
<<<<<<< FIND
# ----------------------------------------------------------------------------- commands
def cmd_test(args):
    exe = build_tests(args.flavor, args.ref)
    passed = total = 0
    why = None   # why the test program did not finish
=======
# ----------------------------------------------------------------------------- commands
def cmd_test(args):
    exe = build_tests(args.flavor, args.ref, args.test_mcu)
    passed = total = 0
    why = None   # why the test program did not finish
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-9 replace=tools/build.py
<<<<<<< FIND
        print("RESULT (%s%s): incomplete, the test program stopped in %s" % (args.flavor, ", reference" if args.ref else "", stuck))
        return 1
    p, t = run_checks(args.step, args.ref, args.flavor, args.variant)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
=======
        print("RESULT (%s%s): incomplete, the test program stopped in %s" % (args.flavor, ", reference" if args.ref else "", stuck))
        return 1
    p, t = run_checks(args.step, args.ref, args.flavor, args.variant, args.test_mcu)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
>>>>>>> REPLACE
```

```python id=t3-tools-build-py-10 replace=tools/build.py
<<<<<<< FIND
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    args = ap.parse_args()
    if args.seed is not None:
        if args.variant is not None:
=======
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    ap.add_argument("--test-mcu", help="'test' only: run the tests on this MCU variant, e.g. aurix-fx-q2")
    args = ap.parse_args()
    if args.test_mcu is not None:
        if args.command != "test":
            sys.exit("ERROR --test-mcu belongs to the 'test' command")
        try:
            vs = load_set(test_set(args.flavor or "aurix", args.test_mcu))
        except VariantError as e:
            sys.exit("ERROR " + str(e).replace("\n", "\nERROR "))
        if args.flavor is not None and args.flavor != vs["flavor"]:
            sys.exit("ERROR --flavor %s disagrees with the MCU variant %s (%s)" % (args.flavor, args.test_mcu, vs["flavor"]))
        args.flavor = vs["flavor"]
    if args.seed is not None:
        if args.variant is not None:
>>>>>>> REPLACE
```

`tools/refcfg.py` (5 edits):

```python id=t3-tools-refcfg-py-1 replace=tools/refcfg.py
<<<<<<< FIND

    python tools/refcfg.py SBC-B,EE-A,spc58-2 [--out FILE]     check the set; --out also writes its ARXML

The reference configuration is the test fixture tests/config/<flavor>/Mcal.arxml with what the set's
=======

    python tools/refcfg.py SBC-B,EE-A,spc58-2 [--out FILE]     check the set; --out also writes its ARXML

fixture_arxml(vs) is the test fixture moved onto the board of vs (its SPI module, pins, MISO select and
module clock), everything else kept: build.py test --test-mcu runs the whole suite on a fixture board with it.

The reference configuration is the test fixture tests/config/<flavor>/Mcal.arxml with what the set's
>>>>>>> REPLACE
```

```python id=t3-tools-refcfg-py-2 replace=tools/refcfg.py
<<<<<<< FIND
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import Gen, read_arxml, spi_wiring_problems, strip_ns  # noqa: E402
from variants import VariantError, load_set, pin_by_name  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
=======
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import Gen, read_arxml, spi_wiring_problems, strip_ns  # noqa: E402
from variants import VariantError, load_set, pin_by_name, spi_module  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
>>>>>>> REPLACE
```

```python id=t3-tools-refcfg-py-3 replace=tools/refcfg.py
<<<<<<< FIND


def reference_arxml(vs):
    """ARXML text of the reference configuration of variant set vs (from variants.load_set)."""
=======


def _fit_mcu(root, vs):
    """Moves the fixture configuration root onto the MCU board of vs: the SPI pins and their alternate functions,
    the SPI module (SpiLabModule and each device's SpiHwUnit), the MISO select and the module clock."""
    mcu, fl = vs["mcu"], vs["flavor"]
    port = _module(root, "Port")
    for sig, cname in PIN_CONTAINERS.items():
        c = _container(port, cname)
        _set(c, "PortPinId", pin_by_name(fl, mcu["pins"][sig]["pin"]))
        if sig != "miso":
            for param in ("PortPinMode", "PortPinInitialMode"):
                _set(c, param, "PORT_PIN_MODE_ALT%d" % mcu["pins"][sig]["alt"])
    spi = _module(root, "Spi")
    drv = _container(spi, "SpiDriver")
    _set(drv, "SpiLabModule", spi_module(mcu))
    _set(drv, "SpiLabMisoSelect", mcu["pins"]["miso"]["select"])
    _set(drv, "SpiLabModuleClockHz", mcu["spiClockHz"])
    for cname in ("Sbc", "Eeprom"):
        _set(_container(spi, cname), "SpiHwUnit", mcu["spiUnit"])


def _xml(root):
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def fixture_arxml(vs):
    """ARXML text of the test fixture moved onto the MCU board of vs; the chips stay those of the fixture."""
    ET.register_namespace("", NS)
    root = ET.parse(os.path.join(fixture_dir(vs["flavor"]), "Mcal.arxml")).getroot()
    _fit_mcu(root, vs)
    return _xml(root)


def reference_arxml(vs):
    """ARXML text of the reference configuration of variant set vs (from variants.load_set)."""
>>>>>>> REPLACE
```

```python id=t3-tools-refcfg-py-4 replace=tools/refcfg.py
<<<<<<< FIND
        _remove(port, "PortContainer_L9966")
        _remove(_module(root, "Dio"), "L9966Port")
    for sig, cname in PIN_CONTAINERS.items():
        c = _container(port, cname)
        _set(c, "PortPinId", pin_by_name(fl, mcu["pins"][sig]["pin"]))
        if sig != "miso":
            for param in ("PortPinMode", "PortPinInitialMode"):
                _set(c, param, "PORT_PIN_MODE_ALT%d" % mcu["pins"][sig]["alt"])
    spi = _module(root, "Spi")
    drv = _container(spi, "SpiDriver")
    _set(drv, "SpiLabMisoSelect", mcu["pins"]["miso"]["select"])
    _set(drv, "SpiLabModuleClockHz", mcu["spiClockHz"])
    for cname, chip, cs in (("Sbc", vs["sbc"], mcu["board"]["sbcCs"]), ("Eeprom", vs["eeprom"], mcu["board"]["eepromCs"])):
        c = _container(spi, cname)
=======
        _remove(port, "PortContainer_L9966")
        _remove(_module(root, "Dio"), "L9966Port")
    _fit_mcu(root, vs)
    spi = _module(root, "Spi")
    for cname, chip, cs in (("Sbc", vs["sbc"], mcu["board"]["sbcCs"]), ("Eeprom", vs["eeprom"], mcu["board"]["eepromCs"])):
        c = _container(spi, cname)
>>>>>>> REPLACE
```

```python id=t3-tools-refcfg-py-5 replace=tools/refcfg.py
<<<<<<< FIND
            _set(c, param, value)
    _set(_container(spi, "SbcFrame"), "SpiDataWidth", vs["sbc"]["frameBits"])
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


=======
            _set(c, param, value)
    _set(_container(spi, "SbcFrame"), "SpiDataWidth", vs["sbc"]["frameBits"])
    return _xml(root)


>>>>>>> REPLACE
```

`tools/variants.py` (4 edits):

```python id=t3-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND
board.eepromCs) the rest of the tools read, with the ALT numbers and the MISO select looked up there. A random set `seed:N:<flavor>`
draws every parameter from the ranges of the shipped files with a generator seeded by N, then proves
the set solvable (refcfg.solve); a set that is not is drawn again. Standard library only.
"""
import json
=======
board.eepromCs) the rest of the tools read, with the ALT numbers and the MISO select looked up there. A random set `seed:N:<flavor>`
draws every parameter from the ranges of the shipped files with a generator seeded by N, then proves
the set solvable (refcfg.solve); a set that is not is drawn again. Test-only boards (fixtures, such as
aurix-fx-q2 on QSPI2) live in tests/devices/<kind>/: load() finds them by name, the listings leave them out.
Standard library only.
"""
import json
>>>>>>> REPLACE
```

```python id=t3-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVICES = os.path.join(ROOT, "devices")
KINDS = ("sbc", "eeprom", "mcu")

=======
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVICES = os.path.join(ROOT, "devices")
FIXTURE_DEVICES = os.path.join(ROOT, "tests", "devices")   # test-only variants, found by name only
KINDS = ("sbc", "eeprom", "mcu")

>>>>>>> REPLACE
```

```python id=t3-tools-variants-py-3 replace=tools/variants.py
<<<<<<< FIND

# ----------------------------------------------------------------------------- format 2: a board of real parts
QSPI_MODULES = ["QSPI0"]                           # the model has one QSPI unit; QSPI1-3 come with the QSPI array
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10b, else 11b
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
=======

# ----------------------------------------------------------------------------- format 2: a board of real parts
QSPI_MODULES = ["QSPI0", "QSPI1", "QSPI2", "QSPI3"]
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10b, else 11b
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
>>>>>>> REPLACE
```

```python id=t3-tools-variants-py-4 replace=tools/variants.py
<<<<<<< FIND
    path = os.path.join(DEVICES, kind, name + ".json")
    rel = "devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path):
        have = sorted(f[:-5] for f in os.listdir(os.path.join(DEVICES, kind)) if f.endswith(".json"))
=======
    path = os.path.join(DEVICES, kind, name + ".json")
    rel = "devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path) and os.path.isfile(os.path.join(FIXTURE_DEVICES, kind, name + ".json")):
        path = os.path.join(FIXTURE_DEVICES, kind, name + ".json")
        rel = "tests/devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path):
        have = sorted(f[:-5] for f in os.listdir(os.path.join(DEVICES, kind)) if f.endswith(".json"))
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t3-readme-md-1 t3-readme-md-2 t3-readme-md-3 t3-readme-md-4 t3-tests-config-aurix-mcal-arxml-1 t3-tests-config-aurix-mcal-arxml-2 t3-tests-config-aurix-mcal-arxml-3 t3-tests-config-aurix-mcal-arxml-4
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t3-tests-config-aurix-mcal-arxml-5 t3-tests-devices-mcu-aurix-fx-q1-json t3-tests-devices-mcu-aurix-fx-q2-json t3-tests-devices-mcu-aurix-fx-q3-json t3-tools-build-py-1 t3-tools-build-py-2 t3-tools-build-py-3 t3-tools-build-py-4
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t3-tools-build-py-5 t3-tools-build-py-6 t3-tools-build-py-7 t3-tools-build-py-8 t3-tools-build-py-9 t3-tools-build-py-10 t3-tools-refcfg-py-1 t3-tools-refcfg-py-2
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t3-tools-refcfg-py-3 t3-tools-refcfg-py-4 t3-tools-refcfg-py-5 t3-tools-variants-py-1 t3-tools-variants-py-2 t3-tools-variants-py-3 t3-tools-variants-py-4
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_variants.py`
Expected:

```text
Ran 64 tests in …s
OK
```

Then each fixture board end to end:

Run: `python tools/build.py test --ref --test-mcu aurix-fx-q1`
Expected:

```text
RESULT (aurix, reference): 461/461 passed
```

Run: `python tools/build.py test --ref --test-mcu aurix-fx-q2`
Expected:

```text
RESULT (aurix, reference): 461/461 passed
```

Run: `python tools/build.py test --ref --test-mcu aurix-fx-q3`
Expected:

```text
RESULT (aurix, reference): 461/461 passed
```


Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 461/461 passed` and `RESULT (spc58, reference): 448/448 passed`.

- [ ] **Step 5: Commit**

```bash
git add README.md tests/config/aurix/Mcal.arxml tests/devices/mcu/aurix-fx-q1.json tests/devices/mcu/aurix-fx-q2.json tests/devices/mcu/aurix-fx-q3.json tests/test_variants.py tools/build.py tools/refcfg.py tools/variants.py
git commit -m "feat(mcal-lab): fixture boards on QSPI1-3 and build.py test --test-mcu" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: NTC and pot sensors on the L9966 IO pins; aurix-1 has one of each

**Files:**
- Modify: `vmcu/vmcu.h`, `vmcu/board.c`, `vmcu/dev_l9966.h`, `vmcu/dev_l9966.c`, `tools/variants.py`, `tools/datasheet.py`, `devices/mcu/aurix-1.json`, `README.md`
- Test: `tests/test_board_aurix.c`, `tests/test_variants.py`, `tests/test_datasheet.py`

**Interfaces:**
- Consumes: the R3a-0 chip board (`Vmcu_BoardSensor`, `Board_SetSensor`, `apply_sensor`), the L9966 IO hooks (`DevL9966_SetIo`, `L9966_IO_RESISTOR`, `L9966_IO_VOLTAGE`).
- Produces: `VMCU_SENSOR_NTC` (1u), `VMCU_SENSOR_POT` (2u); `Vmcu_BoardSensor` gains `uint32_t r25Ohm;` and `uint16_t betaK;` (0 for other kinds); `int Board_SensorRange(const char *name, int32_t *lo, int32_t *hi);` (0 if no such sensor); `Board_SetSensor` returns 0 and changes nothing outside the range; `uint32_t DevL9966_IoLoad(uint8_t idx, uint8_t io, uint8_t *kind);`. In `variants`: `SENSOR_KINDS = ["switch", "ntc", "pot"]`, `SENSOR_FIELDS`, `SENSOR_RANGE`, `SENSOR_CODE`, `sensor_value(s)`, `sensor_row(s)`. In `datasheet`: `sensor_cells(s)`, `ohms(n)`, a six-column sensor table. `aurix-1`: `CoolantTemp` (L9966 B IO4, r25 10000, β 3435, 25 °C) and `PedalPos` (L9966 C IO5, 2500 mV).

The C test checks the resistances against constants (10000, 1451 and 248277 Ω) through `DevL9966_IoLoad`, and the pot through `DevL9966_IoMv`.

- [ ] **Step 1: Write the failing tests**

`tests/test_board_aurix.c` (4 edits):

```c id=t4-tests-test-board-aurix-c-1 replace=tests/test_board_aurix.c
<<<<<<< FIND
/* test_board_aurix.c - step 0: the chips beside the SPI bench (vmcu/board.c). Three L9966 wired to P33 pins:
 * RST_AB on P33.0 (L9966 0 and 1), RST_C on P33.1, SYNC on P33.2 (all three), INT on P33.3, P33.5, P33.6;
 * a switch to BAT on L9966 0 IO3. The chips are not on the SPI wire unless a test puts one there. */
#include "spi_test.h"
#include "board.h"
=======
/* test_board_aurix.c - step 0: the chips beside the SPI bench (vmcu/board.c). Three L9966 wired to P33 pins:
 * RST_AB on P33.0 (L9966 0 and 1), RST_C on P33.1, SYNC on P33.2 (all three), INT on P33.3, P33.5, P33.6;
 * a switch to BAT on L9966 0 IO3, an NTC (10 kOhm, B 3435 K) on L9966 1 IO4, a pot on L9966 2 IO5.
 * The chips are not on the SPI wire unless a test puts one there. */
#include "spi_test.h"
#include "board.h"
>>>>>>> REPLACE
```

```c id=t4-tests-test-board-aurix-c-2 replace=tests/test_board_aurix.c
<<<<<<< FIND
};
static const Vmcu_BoardSensor s_sensors[] = {
    { "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0 },
};
static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 1u };
static Vmcu_SpiBench s_bench;

=======
};
static const Vmcu_BoardSensor s_sensors[] = {
    { "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0, 0u, 0u },
    { "CoolantTemp", 1u, 4u, VMCU_SENSOR_NTC, 0u, 25, 10000u, 3435u },
    { "PedalPos", 2u, 5u, VMCU_SENSOR_POT, 0u, 2500, 0u, 0u },
};
static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u };
static Vmcu_SpiBench s_bench;

>>>>>>> REPLACE
```

```c id=t4-tests-test-board-aurix-c-3 replace=tests/test_board_aurix.c
<<<<<<< FIND
}

static void a_bench_without_chips_has_no_board(void)
{
=======
}

/* what the board wired to an L9966 IO pin: the hook kind and its value */
static uint32_t load(uint8_t chip, uint8_t io, uint8_t *kind) { return DevL9966_IoLoad(chip, io, kind); }

static void an_ntc_is_a_resistor_that_follows_the_temperature(void)
{
    uint8_t kind;
    /* R = 10000 * exp(3435 * (1/T - 1/298.15 K)), worked out by hand: 25 C -> 10000, 85 C -> 1451.35, -40 C -> 248276.5 */
    EXPECT_EQ(load(1u, 4u, &kind), 10000u);
    EXPECT_EQ(kind, L9966_IO_RESISTOR);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", 85), 1);
    EXPECT_EQ(load(1u, 4u, &kind), 1451u);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", -40), 1);
    EXPECT_EQ(load(1u, 4u, &kind), 248277u);
}

static void a_pot_drives_its_wiper_voltage(void)
{
    uint8_t kind;
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 2500u);
    EXPECT_EQ(Board_SetSensor("PedalPos", 4100), 1);
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 4100u);
    EXPECT_EQ(load(2u, 5u, &kind), 4100u);
    EXPECT_EQ(kind, L9966_IO_VOLTAGE);
}

static void values_outside_the_range_change_nothing(void)
{
    uint8_t kind;
    EXPECT_EQ(Board_SetSensor("CoolantTemp", 151), 0);
    EXPECT_EQ(Board_SetSensor("CoolantTemp", -41), 0);
    EXPECT_EQ(load(1u, 4u, &kind), 10000u);
    EXPECT_EQ(Board_SetSensor("PedalPos", 5001), 0);
    EXPECT_EQ(Board_SetSensor("PedalPos", -1), 0);
    EXPECT_EQ(DevL9966_IoMv(2u, 5u), 2500u);
    EXPECT_EQ(Board_SetSensor("BrakeSw", 2), 0);
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);
}

static void a_bench_without_chips_has_no_board(void)
{
>>>>>>> REPLACE
```

```c id=t4-tests-test-board-aurix-c-4 replace=tests/test_board_aurix.c
<<<<<<< FIND
    TLIB_CASE(0, sync_reaches_every_chip),
    TLIB_CASE(0, a_switch_sensor_drives_its_io_pin),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
};
=======
    TLIB_CASE(0, sync_reaches_every_chip),
    TLIB_CASE(0, a_switch_sensor_drives_its_io_pin),
    TLIB_CASE(0, an_ntc_is_a_resistor_that_follows_the_temperature),
    TLIB_CASE(0, a_pot_drives_its_wiper_voltage),
    TLIB_CASE(0, values_outside_the_range_change_nothing),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
};
>>>>>>> REPLACE
```

`tests/test_variants.py` (2 edits):

```python id=t4-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
                     '{ 531u, VMCU_NET_L9966_INT, 0x1u, "L9966_INT_A" },   /* P33.3 */',
                     '{ 534u, VMCU_NET_L9966_INT, 0x4u, "L9966_INT_C" },   /* P33.6 */',
                     '{ "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0 },   /* L9966 A IO3, switch to BAT, open at reset */',
                     "static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 1u };   /* CTRL_CFG LOW, HIGH, OPEN */",
                     "    &s_chips,\n};"):
            self.assertIn(want, c)
=======
                     '{ 531u, VMCU_NET_L9966_INT, 0x1u, "L9966_INT_A" },   /* P33.3 */',
                     '{ 534u, VMCU_NET_L9966_INT, 0x4u, "L9966_INT_C" },   /* P33.6 */',
                     '{ "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0, 0u, 0u },   /* L9966 A IO3, switch to BAT, open at reset */',
                     '{ "CoolantTemp", 1u, 4u, VMCU_SENSOR_NTC, 0u, 25, 10000u, 3435u },   '
                     '/* L9966 B IO4, NTC to GND, R25 10000 ohm, beta 3435 K, 25 deg C at reset */',
                     '{ "PedalPos", 2u, 5u, VMCU_SENSOR_POT, 0u, 2500, 0u, 0u },   /* L9966 C IO5, pot, 2500 mV at reset */',
                     "static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u };   /* CTRL_CFG LOW, HIGH, OPEN */",
                     "    &s_chips,\n};"):
            self.assertIn(want, c)
>>>>>>> REPLACE
```

```python id=t4-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.sclk: P20.11 has no QSPI2_SCLK output (TC36x Table 2-9, page 63)")

    def test_sensor_kinds_of_this_version(self):
        self.expect(lambda b: b["sensors"][0].update(kind="ntc"), "board.sensors[0].kind: 'ntc' is not one of switch")


=======
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.sclk: P20.11 has no QSPI2_SCLK output (TC36x Table 2-9, page 63)")

    def test_sensor_kinds(self):
        self.expect(lambda b: b["sensors"][0].update(kind="lamp"), "board.sensors[0].kind: 'lamp' is not one of switch, ntc, pot")

    def test_ntc_fields(self):
        self.expect(lambda b: b["sensors"][1].pop("beta"), "board.sensors[1].beta: missing")
        self.expect(lambda b: b["sensors"][1].update(r25=0), "board.sensors[1].r25: 0 is outside 1..10000000")
        self.expect(lambda b: b["sensors"][1].update(beta=70000), "board.sensors[1].beta: 70000 is outside 1..65535")
        self.expect(lambda b: b["sensors"][1].update(celsius=151), "board.sensors[1].celsius: 151 is outside -40..150")

    def test_pot_fields(self):
        self.expect(lambda b: b["sensors"][2].pop("mv"), "board.sensors[2].mv: missing")
        self.expect(lambda b: b["sensors"][2].update(mv=5001), "board.sensors[2].mv: 5001 is outside 0..5000")

    def test_a_field_of_another_kind(self):
        self.expect(lambda b: b["sensors"][1].update(mv=100), "board.sensors[1].mv: is not a field of a sensor of kind ntc")
        self.expect(lambda b: b["sensors"][0].update(celsius=20), "board.sensors[0].celsius: is not a field of a sensor of kind switch")


>>>>>>> REPLACE
```

`tests/test_datasheet.py` (1 edit):

```python id=t4-tests-test-datasheet-py-1 replace=tests/test_datasheet.py
<<<<<<< FIND
                     "L9966_INT_C P33.6 in L9966 C INT 10 kΩ to VDD", "the TCAN2451's nINT and nRST are wired at the switch-over",
                     "L9966 A LOW 10b P20.9, shared with L9966 B",
                     "L9966 C OPEN 11b P20.13", "BrakeSw L9966 A IO3 switch to battery (12 V) open",
                     "the MCU, TCAN2451 and L9966 are real parts"):
            self.assertIn(want, t)
=======
                     "L9966_INT_C P33.6 in L9966 C INT 10 kΩ to VDD", "the TCAN2451's nINT and nRST are wired at the switch-over",
                     "L9966 A LOW 10b P20.9, shared with L9966 B",
                     "L9966 C OPEN 11b P20.13", "BrakeSw L9966 A IO3 switch to battery (12 V) – open, closed open",
                     "CoolantTemp L9966 B IO4 NTC thermistor to GND R25 10 kΩ, β 3435 K −40 to 150 °C 25 °C",
                     "PedalPos L9966 C IO5 potentiometer (wiper voltage) – 0 to 5000 mV 2500 mV",
                     "the MCU, TCAN2451 and L9966 are real parts"):
            self.assertIn(want, t)
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t4-tests-test-board-aurix-c-1 t4-tests-test-board-aurix-c-2 t4-tests-test-board-aurix-c-3 t4-tests-test-board-aurix-c-4 t4-tests-test-variants-py-1 t4-tests-test-variants-py-2 t4-tests-test-datasheet-py-1
```

- [ ] **Step 2: Run the tests to see them fail**

The sensor kinds, the accessor and the new variant rows do not exist yet:

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:27:30: error: use of undeclared identifier 'VMCU_SENSOR_NTC'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:28:27: error: use of undeclared identifier 'VMCU_SENSOR_POT'
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:152:72: error: call to undeclared function 'DevL9966_IoLoad'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
3 errors generated.
```

Run: `python tests/test_variants.py`
Expected (then):

```text
ERROR: test_a_field_of_another_kind (__main__.BoardVariants.test_a_field_of_another_kind)
ERROR: test_ntc_fields (__main__.BoardVariants.test_ntc_fields)
ERROR: test_pot_fields (__main__.BoardVariants.test_pot_fields)
FAIL: test_chips_beside_the_bench (__main__.BenchFile.test_chips_beside_the_bench)
FAIL: test_sensor_kinds (__main__.BoardVariants.test_sensor_kinds)
Ran 67 tests in …s
FAILED (failures=2, errors=3)
```

Run: `python tests/test_datasheet.py`
Expected (then):

```text
FAIL: test_other_chips_of_a_real_board (__main__.Board.test_other_chips_of_a_real_board)
Ran 33 tests in …s
FAILED (failures=1)
```

- [ ] **Step 3: Add the NTC and pot kinds to the model, the tools and aurix-1**

`README.md` (1 edit):

```markdown id=t4-readme-md-1 replace=README.md
<<<<<<< FIND
For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; a module clock or MISO select out of range; and an `SpiLabModule` outside 0..3 (SPC58: other than 0, DSPI_0 only), whose `QSPIn` every `SpiHwUnit` must name.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `aurix-1` is a real board: a TC36x whose pins come from its data sheet, with a TCAN2451 and three L9966 beside the bench; until the switch-over only the L9966 side pins (RST, SYNC, INT) and a switch on an L9966 IO pin are wired. `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

**Random sets.** `--seed N` (with `--flavor`) draws a whole set, `seed:N:<flavour>`, from the ranges of the shipped files: SPI mode, frame size and CRC, maximum SCLK and CS times of both chips, the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).
=======
For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; a module clock or MISO select out of range; and an `SpiLabModule` outside 0..3 (SPC58: other than 0, DSPI_0 only), whose `QSPIn` every `SpiHwUnit` must name.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `aurix-1` is a real board: a TC36x whose pins come from its data sheet, with a TCAN2451 and three L9966 beside the bench; until the switch-over only the L9966 side pins (RST, SYNC, INT) and three sensors on L9966 IO pins (a switch, an NTC thermistor and a pot) are wired. `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

**Random sets.** `--seed N` (with `--flavor`) draws a whole set, `seed:N:<flavour>`, from the ranges of the shipped files: SPI mode, frame size and CRC, maximum SCLK and CS times of both chips, the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).
>>>>>>> REPLACE
```

`devices/mcu/aurix-1.json` (1 edit):

```json id=t4-devices-mcu-aurix-1-json-1 replace=devices/mcu/aurix-1.json
<<<<<<< FIND
    ],
    "sensors": [
      { "chip": 0, "io": 3, "kind": "switch", "to": "BAT", "name": "BrakeSw", "closed": false }
    ],
    "misoPull": "UP"
=======
    ],
    "sensors": [
      { "chip": 0, "io": 3, "kind": "switch", "to": "BAT", "name": "BrakeSw", "closed": false },
      { "chip": 1, "io": 4, "kind": "ntc", "name": "CoolantTemp", "r25": 10000, "beta": 3435, "celsius": 25 },
      { "chip": 2, "io": 5, "kind": "pot", "name": "PedalPos", "mv": 2500 }
    ],
    "misoPull": "UP"
>>>>>>> REPLACE
```

`tools/datasheet.py` (2 edits):

```python id=t4-tools-datasheet-py-1 replace=tools/datasheet.py
<<<<<<< FIND


def chip_board(vs):
    """§4 of the board page: the chips beside the SPI bench, their side nets, straps and sensors."""
=======


def sensor_cells(s):
    """Kind, part values, range and power-up value of one sensor, for the board page."""
    if s["kind"] == "switch":
        return ["switch to %s" % ("battery (12 V)" if s["to"] == "BAT" else "GND"), "–", "open, closed",
                "closed" if s["closed"] else "open"]
    if s["kind"] == "ntc":
        return ["NTC thermistor to GND", "R25 %s, β %d K" % (ohms(s["r25"]), s["beta"]), "−40 to 150 °C", "%d °C" % s["celsius"]]
    return ["potentiometer (wiper voltage)", "–", "0 to 5000 mV", "%d mV" % s["mv"]]


def ohms(r):
    return "%g kΩ" % (r / 1000.0) if r >= 1000 else "%d Ω" % r


def chip_board(vs):
    """§4 of the board page: the chips beside the SPI bench, their side nets, straps and sensors."""
>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-2 replace=tools/datasheet.py
<<<<<<< FIND
             "pins the chips use from the switch-over:</p>\n")
    body += table(["Chip", "CTRL_CFG", "Address", "Chip select"], straps)
    sensors = [[e(s["name"]), "L9966 %s IO%d" % (L9966_NAMES[s["chip"]], s["io"]),
                "switch to %s" % ("battery (12 V)" if s["to"] == "BAT" else "GND"), "closed" if s["closed"] else "open"]
               for s in b["sensors"]]
    body += "<p>Sensors on the L9966 inputs:</p>\n" + table(["Name", "Pin", "Kind", "At power-up"], sensors)
    return body

=======
             "pins the chips use from the switch-over:</p>\n")
    body += table(["Chip", "CTRL_CFG", "Address", "Chip select"], straps)
    sensors = [[e(s["name"]), "L9966 %s IO%d" % (L9966_NAMES[s["chip"]], s["io"])] + sensor_cells(s) for s in b["sensors"]]
    body += ("<p>Sensors on the L9966 inputs. An NTC is a resistor to GND, R = R25 · e<sup>β (1/T − 1/298.15 K)</sup>; "
             "a pot's wiper is a voltage source. The dashboard changes each one within its range.</p>\n")
    body += table(["Name", "Pin", "Kind", "Part", "Range", "At power-up"], sensors)
    return body

>>>>>>> REPLACE
```

`tools/variants.py` (4 edits):

```python id=t4-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND
QSPI_MODULES = ["QSPI0", "QSPI1", "QSPI2", "QSPI3"]
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10b, else 11b
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
L9966_IO_MAX = 12                                  # sensors on IO1..IO12
L9966_NAMES = "ABC"                                # the board's names of L9966 0, 1, 2
=======
QSPI_MODULES = ["QSPI0", "QSPI1", "QSPI2", "QSPI3"]
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10b, else 11b
SENSOR_KINDS = ["switch", "ntc", "pot"]
SENSOR_FIELDS = {"switch": ("to", "closed"), "ntc": ("r25", "beta", "celsius"), "pot": ("mv",)}
SENSOR_RANGE = {"switch": (0, 1), "ntc": (-40, 150), "pot": (0, 5000)}   # Board_SetSensor's ranges (vmcu/board.c)
SENSOR_CODE = {"switch": "VMCU_SENSOR_SWITCH", "ntc": "VMCU_SENSOR_NTC", "pot": "VMCU_SENSOR_POT"}
L9966_IO_MAX = 12                                  # sensors on IO1..IO12
L9966_NAMES = "ABC"                                # the board's names of L9966 0, 1, 2
>>>>>>> REPLACE
```

```python id=t4-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
            c.need(s, "chip", lo=0, hi=2, prefix=pre)
            c.need(s, "io", lo=1, hi=L9966_IO_MAX, prefix=pre)
            c.need(s, "kind", str, choices=SENSOR_KINDS, prefix=pre)
            c.need(s, "to", str, choices=["BAT", "GND"], prefix=pre)
            c.need(s, "closed", bool, prefix=pre)
            name = c.need(s, "name", str, prefix=pre)
            if name in names:
=======
            c.need(s, "chip", lo=0, hi=2, prefix=pre)
            c.need(s, "io", lo=1, hi=L9966_IO_MAX, prefix=pre)
            kind = c.need(s, "kind", str, choices=SENSOR_KINDS, prefix=pre)
            if kind == "switch":
                c.need(s, "to", str, choices=["BAT", "GND"], prefix=pre)
                c.need(s, "closed", bool, prefix=pre)
            elif kind == "ntc":
                c.need(s, "r25", lo=1, hi=10000000, prefix=pre)
                c.need(s, "beta", lo=1, hi=65535, prefix=pre)
                c.need(s, "celsius", lo=SENSOR_RANGE["ntc"][0], hi=SENSOR_RANGE["ntc"][1], prefix=pre)
            elif kind == "pot":
                c.need(s, "mv", lo=SENSOR_RANGE["pot"][0], hi=SENSOR_RANGE["pot"][1], prefix=pre)
            if kind is not None:
                for k in sorted(f for fs in SENSOR_FIELDS.values() for f in fs):
                    if k in s and k not in SENSOR_FIELDS[kind]:
                        c.bad(pre + k, "is not a field of a sensor of kind %s" % kind)
            name = c.need(s, "name", str, prefix=pre)
            if name in names:
>>>>>>> REPLACE
```

```python id=t4-tools-variants-py-3 replace=tools/variants.py
<<<<<<< FIND


def chip_board_c(mcu):
    """The C lines of the Vmcu_ChipBoard of a format-2 board (s_chips), before Bench_Config."""
=======


def sensor_value(s):
    """The sensor's value at reset as Board_SetSensor takes it: 0/1 for a switch, deg C for an NTC, mV for a pot."""
    return {"switch": lambda: 1 if s["closed"] else 0, "ntc": lambda: s["celsius"], "pot": lambda: s["mv"]}[s["kind"]]()


def sensor_row(s):
    """One Vmcu_BoardSensor initializer: name, chip, io, kind, arg, value, r25Ohm, betaK, and a comment."""
    where = "L9966 %s IO%d" % (L9966_NAMES[s["chip"]], s["io"])
    if s["kind"] == "switch":
        arg, r25, beta = 1 if s["to"] == "BAT" else 0, 0, 0
        what = "switch to %s, %s at reset" % (s["to"], "closed" if s["closed"] else "open")
    elif s["kind"] == "ntc":
        arg, r25, beta = 0, s["r25"], s["beta"]
        what = "NTC to GND, R25 %d ohm, beta %d K, %d deg C at reset" % (s["r25"], s["beta"], s["celsius"])
    else:
        arg, r25, beta = 0, 0, 0
        what = "pot, %d mV at reset" % s["mv"]
    return '    { "%s", %du, %du, %s, %du, %d, %du, %du },   /* %s, %s */' % (
        s["name"], s["chip"], s["io"], SENSOR_CODE[s["kind"]], arg, sensor_value(s), r25, beta, where, what)


def chip_board_c(mcu):
    """The C lines of the Vmcu_ChipBoard of a format-2 board (s_chips), before Bench_Config."""
>>>>>>> REPLACE
```

```python id=t4-tools-variants-py-4 replace=tools/variants.py
<<<<<<< FIND
    if sensors:
        lines.append("static const Vmcu_BoardSensor s_sensors[] = {")
        lines += ['    { "%s", %du, %du, VMCU_SENSOR_SWITCH, %du, %d },   /* L9966 %s IO%d, switch to %s, %s at reset */' % (
            s["name"], s["chip"], s["io"], 1 if s["to"] == "BAT" else 0, 1 if s["closed"] else 0,
            L9966_NAMES[s["chip"]], s["io"], s["to"], "closed" if s["closed"] else "open") for s in sensors]
        lines.append("};")
    lines.append("static const Vmcu_ChipBoard s_chips = { 3u, { %s }, s_nets, %du, %s, %du };   /* CTRL_CFG %s */" % (
=======
    if sensors:
        lines.append("static const Vmcu_BoardSensor s_sensors[] = {")
        lines += [sensor_row(s) for s in sensors]
        lines.append("};")
    lines.append("static const Vmcu_ChipBoard s_chips = { 3u, { %s }, s_nets, %du, %s, %du };   /* CTRL_CFG %s */" % (
>>>>>>> REPLACE
```

`vmcu/board.c` (4 edits):

```c id=t4-vmcu-board-c-1 replace=vmcu/board.c
<<<<<<< FIND
 * Vmcu_ChipBoard (generated Bench_Cfg.c), and the sensors on their IO pins.
 * CHIP IN nets (RST, SYNC): the MCU pin's level, a floating pin read through the board's pull-down, goes to the chip pins.
 * CHIP OUT nets (INT): the chip's open-drain output pulls the MCU pin low; the board's pull-up makes a released line 1. */
#include "board.h"
#include "dev_l9966.h"
#include <string.h>

=======
 * Vmcu_ChipBoard (generated Bench_Cfg.c), and the sensors on their IO pins.
 * CHIP IN nets (RST, SYNC): the MCU pin's level, a floating pin read through the board's pull-down, goes to the chip pins.
 * CHIP OUT nets (INT): the chip's open-drain output pulls the MCU pin low; the board's pull-up makes a released line 1.
 * Sensors use the L9966 IO hooks: a switch is 12 V (to BAT) or 0 ohm (to GND) when closed and nothing when open, an NTC
 * a resistor to GND (R = r25 * exp(beta * (1/T - 1/298.15 K)), whole ohms), a pot a voltage source (its value in mV). */
#include "board.h"
#include "dev_l9966.h"
#include <math.h>
#include <string.h>

>>>>>>> REPLACE
```

```c id=t4-vmcu-board-c-2 replace=vmcu/board.c
<<<<<<< FIND
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */

static void apply_sensor(uint8_t i)
{
=======
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */

static uint32_t ntc_ohm(const Vmcu_BoardSensor *s, int32_t celsius)
{
    double t = (double)celsius + 273.15;
    return (uint32_t)((double)s->r25Ohm * exp((double)s->betaK * (1.0 / t - 1.0 / 298.15)) + 0.5);
}

static int in_range(const Vmcu_BoardSensor *s, int32_t v)
{
    switch (s->kind) {
    case VMCU_SENSOR_SWITCH: return v == 0 || v == 1;
    case VMCU_SENSOR_NTC:    return v >= -40 && v <= 150;
    case VMCU_SENSOR_POT:    return v >= 0 && v <= 5000;
    default:                 return 0;
    }
}

static void apply_sensor(uint8_t i)
{
>>>>>>> REPLACE
```

```c id=t4-vmcu-board-c-3 replace=vmcu/board.c
<<<<<<< FIND
        else if (s->arg) DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, 12000u);   /* closed to BAT */
        else DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, 0u);                  /* closed to GND */
    }
}
=======
        else if (s->arg) DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, 12000u);   /* closed to BAT */
        else DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, 0u);                  /* closed to GND */
    } else if (s->kind == VMCU_SENSOR_NTC) {
        DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, ntc_ohm(s, s_value[i]));
    } else if (s->kind == VMCU_SENSOR_POT) {
        DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, (uint32_t)s_value[i]);
    }
}
>>>>>>> REPLACE
```

```c id=t4-vmcu-board-c-4 replace=vmcu/board.c
<<<<<<< FIND
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        s_value[i] = value;
        apply_sensor(i);
=======
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        if (!in_range(&s_cb->sensors[i], value)) return 0;
        s_value[i] = value;
        apply_sensor(i);
>>>>>>> REPLACE
```

`vmcu/dev_l9966.c` (1 edit):

```c id=t4-vmcu-dev-l9966-c-1 replace=vmcu/dev_l9966.c
<<<<<<< FIND
}

int DevL9966_Int(uint8_t idx) { return idx < DEVL9966_COUNT ? !s_chip[idx].intLow : 1; }

=======
}

uint32_t DevL9966_IoLoad(uint8_t idx, uint8_t io, uint8_t *kind)
{
    if (idx >= DEVL9966_COUNT || io < 1u || io > 15u) {
        *kind = L9966_IO_OPEN;
        return 0u;
    }
    *kind = s_chip[idx].ioKind[io];
    return s_chip[idx].ioValue[io];
}

int DevL9966_Int(uint8_t idx) { return idx < DEVL9966_COUNT ? !s_chip[idx].intLow : 1; }

>>>>>>> REPLACE
```

`vmcu/dev_l9966.h` (1 edit):

```c id=t4-vmcu-dev-l9966-h-1 replace=vmcu/dev_l9966.h
<<<<<<< FIND
void     DevL9966_SetIo(uint8_t idx, uint8_t io, uint8_t kind, uint32_t value);   /* io 1..15 */
uint16_t DevL9966_IoMv(uint8_t idx, uint8_t io);    /* pin voltage the model computes, mV */
void     DevL9966_SetSync(uint8_t idx, int level);  /* SYNC pin */
int      DevL9966_Int(uint8_t idx);                 /* INT pin: 1 idle, 0 during a 16 us pulse */
=======
void     DevL9966_SetIo(uint8_t idx, uint8_t io, uint8_t kind, uint32_t value);   /* io 1..15 */
uint16_t DevL9966_IoMv(uint8_t idx, uint8_t io);    /* pin voltage the model computes, mV */
uint32_t DevL9966_IoLoad(uint8_t idx, uint8_t io, uint8_t *kind);   /* tests: what DevL9966_SetIo wired to io (kind, value) */
void     DevL9966_SetSync(uint8_t idx, int level);  /* SYNC pin */
int      DevL9966_Int(uint8_t idx);                 /* INT pin: 1 idle, 0 during a 16 us pulse */
>>>>>>> REPLACE
```

`vmcu/vmcu.h` (3 edits):

```c id=t4-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
} Vmcu_BoardNet;

#define VMCU_SENSOR_SWITCH 0u   /* arg: 1 = closes to BAT, 0 = closes to GND; value: 1 = closed */
typedef struct {
    const char *name;
=======
} Vmcu_BoardNet;

#define VMCU_SENSOR_SWITCH 0u   /* arg: 1 = closes to BAT, 0 = closes to GND; value: 1 = closed, 0 = open */
#define VMCU_SENSOR_NTC    1u   /* thermistor to GND: r25Ohm, betaK; value: deg C, -40..150 */
#define VMCU_SENSOR_POT    2u   /* potentiometer wiper: value: mV, 0..5000 */
typedef struct {
    const char *name;
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-h-2 replace=vmcu/vmcu.h
<<<<<<< FIND
    uint8_t     arg;
    int32_t     value;                   /* at reset */
} Vmcu_BoardSensor;

=======
    uint8_t     arg;
    int32_t     value;                   /* at reset */
    uint32_t    r25Ohm;                  /* NTC: resistance at 25 deg C; 0 for other kinds */
    uint16_t    betaK;                   /* NTC: B constant in K; 0 for other kinds */
} Vmcu_BoardSensor;

>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-h-3 replace=vmcu/vmcu.h
<<<<<<< FIND
} Vmcu_ChipBoard;

int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 if there is no such sensor */

typedef struct {
=======
} Vmcu_ChipBoard;

int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 (no change) if there is no
                                                          such sensor or the value is outside its kind's range */

typedef struct {
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t4-readme-md-1 t4-devices-mcu-aurix-1-json-1 t4-tools-datasheet-py-1 t4-tools-datasheet-py-2 t4-tools-variants-py-1 t4-tools-variants-py-2 t4-tools-variants-py-3 t4-tools-variants-py-4
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t4-vmcu-board-c-1 t4-vmcu-board-c-2 t4-vmcu-board-c-3 t4-vmcu-board-c-4 t4-vmcu-dev-l9966-c-1 t4-vmcu-dev-l9966-h-1 t4-vmcu-vmcu-h-1 t4-vmcu-vmcu-h-2
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t4-vmcu-vmcu-h-3
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
RESULT (aurix, reference): 333/333 passed
```

Run: `python tests/test_variants.py`
Expected:

```text
Ran 67 tests in …s
OK
```

Run: `python tests/test_datasheet.py`
Expected:

```text
Ran 33 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 467/467 passed` and `RESULT (spc58, reference): 451/451 passed`.

- [ ] **Step 5: Commit**

```bash
git add README.md devices/mcu/aurix-1.json tests/test_board_aurix.c tests/test_datasheet.py tests/test_variants.py tools/datasheet.py tools/variants.py vmcu/board.c vmcu/dev_l9966.c vmcu/dev_l9966.h vmcu/vmcu.h
git commit -m "feat(mcal-lab): NTC and pot sensors on the L9966 IO pins; aurix-1 has one of each" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 5: Chips and sensors as events, and the sensor command

**Files:**
- Modify: `vmcu/vmcu.h`, `vmcu/vmcu.c`, `vmcu/board.h`, `vmcu/board.c`
- Test: `tests/test_board_aurix.c`

**Interfaces:**
- Consumes: Task 4's sensors and `Board_SensorRange`; the event writer of `vmcu.c` (`Vmcu_EventsOn`, the `switch` command on stdin).
- Produces: `void Vmcu_SetEventHook(void (*hook)(const char *line));` (NULL ends it; `Vmcu_EventsOn()` is true while a hook is set); in `board.h`: `void Board_EmitInfo(void);` (the `chips` event, then one `sensor` and one `chip` event each; nothing when the bench has no chips) and `void Board_Emit(void);` (a `chip` event for each chip whose mode, RST, SYNC or INT changed since it was last shown). Events: `{{"type":"chips","chips":[{{"name":"L9966 A","addr":"10b"}},…],"sensors":[{{"name","chip","io","kind","min","max"[,"to"|"r25","beta"]}}]}}`, `{{"type":"chip","t":…,"idx":0,"mode":"NORMAL","rst":1,"sync":0,"int":1}}` (mode `WAKE`, `RST_ACTIVE`, `INIT`, `NORMAL`), `{{"type":"sensor","t":…,"name":"CoolantTemp","value":25}}`; the stdin command `{{"cmd":"sensor","name":…,"value":…}}` with the three warnings of the Global Constraints.

`vmcu.c` calls `Board_EmitInfo()` after `meta`, and `Board_Emit()` after reset, after every timeline event and after every pin change, so the 16 µs INT pulse shows as `int:0` then `int:1`.

- [ ] **Step 1: Write the failing tests**

`tests/test_board_aurix.c` (5 edits):

```c id=t5-tests-test-board-aurix-c-1 replace=tests/test_board_aurix.c
<<<<<<< FIND
static Vmcu_SpiBench s_bench;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_chips;
=======
static Vmcu_SpiBench s_bench;

/* the "chip" and "sensor" lines the board emits, through the vmcu's event hook */
static char   s_events[8192];
static size_t s_eventsLen;

static void collect(const char *line)
{
    size_t n = strlen(line);
    if (strstr(line, "\"type\":\"chip") == NULL && strstr(line, "\"type\":\"sensor\"") == NULL) return;
    if (s_eventsLen + n + 2u >= sizeof s_events) return;
    memcpy(s_events + s_eventsLen, line, n);
    s_eventsLen += n;
    s_events[s_eventsLen++] = '\n';
    s_events[s_eventsLen] = '\0';
}

static void setup(void)
{
    Vmcu_SetEventHook(NULL);
    s_eventsLen = 0u;
    s_events[0] = '\0';
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_chips;
>>>>>>> REPLACE
```

```c id=t5-tests-test-board-aurix-c-2 replace=tests/test_board_aurix.c
<<<<<<< FIND
}

/* L9966 0 on CS1 of the wire for this test: a single conversion ends with an INT pulse of 16 us (14.3) */
static void an_int_pulse_shows_on_the_mcu_pin_while_it_lasts(void)
{
    SpiWire_Frame f;
    uint16_t ins = L9966_INSTR(0u, 1u, 1u, L9966_REG_SC_CONF), d = (uint16_t)(L9966_SC_ADC_RUN | (1u << L9966_SC_MUX_SHIFT) | 1u);
    unsigned n = 0u, b;
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    SpiWire_Attach(1u, Board_Chip(0u));
    SpiTest_RoutePins();
=======
}

/* L9966 0 on CS1 of the wire: one frame starts a single conversion, which ends 41.5 us later with an INT pulse of 16 us (14.3) */
static void start_a_conversion_on_chip_0(void)
{
    SpiWire_Frame f;
    uint16_t ins = L9966_INSTR(0u, 1u, 1u, L9966_REG_SC_CONF), d = (uint16_t)(L9966_SC_ADC_RUN | (1u << L9966_SC_MUX_SHIFT) | 1u);
    unsigned n = 0u, b;
    SpiWire_Attach(1u, Board_Chip(0u));
    SpiTest_RoutePins();
>>>>>>> REPLACE
```

```c id=t5-tests-test-board-aurix-c-3 replace=tests/test_board_aurix.c
<<<<<<< FIND
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
    Vmcu_RunFor(45u * US);                           /* the conversion takes 41.5 us */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
=======
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
}

static void an_int_pulse_shows_on_the_mcu_pin_while_it_lasts(void)
{
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    start_a_conversion_on_chip_0();
    Vmcu_RunFor(45u * US);                           /* the conversion takes 41.5 us */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
>>>>>>> REPLACE
```

```c id=t5-tests-test-board-aurix-c-4 replace=tests/test_board_aurix.c
<<<<<<< FIND
}

static void a_bench_without_chips_has_no_board(void)
{
=======
}

static void chip_events_follow_mode_rst_and_int(void)
{
    const char *wake, *init, *normal, *low, *high;
    Vmcu_SetEventHook(collect);
    Board_EmitInfo();                                /* what Vmcu_Start emits after meta */
    drive(0u, 1);
    Vmcu_RunFor(200u * US);
    start_a_conversion_on_chip_0();
    Vmcu_RunFor(70u * US);                           /* conversion 41.5 us, then the 16 us pulse */
    Vmcu_SetEventHook(NULL);
    wake = strstr(s_events, "\"idx\":0,\"mode\":\"WAKE\",\"rst\":0,\"sync\":0,\"int\":1}");
    init = strstr(s_events, "\"idx\":0,\"mode\":\"INIT\",\"rst\":1,\"sync\":0,\"int\":1}");
    normal = strstr(s_events, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":1}");
    low = strstr(s_events, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":0}");
    high = low != NULL ? strstr(low, "\"idx\":0,\"mode\":\"NORMAL\",\"rst\":1,\"sync\":0,\"int\":1}") : NULL;
    EXPECT_TRUE(wake != NULL && init > wake && normal > init && low > normal && high > low);
    EXPECT_TRUE(strstr(s_events, "\"idx\":2,\"mode\":\"WAKE\",\"rst\":0,\"sync\":0,\"int\":1}") != NULL);
    EXPECT_TRUE(strstr(s_events, "\"idx\":2,\"mode\":\"INIT\"") == NULL);   /* RST_C stayed low */
}

static void sensor_events_at_start_and_on_each_change(void)
{
    Vmcu_SetEventHook(collect);
    Board_EmitInfo();
    EXPECT_TRUE(strstr(s_events, "\"name\":\"CoolantTemp\",\"value\":25}") != NULL);
    EXPECT_EQ(Board_SetSensor("PedalPos", 1200), 1);
    EXPECT_TRUE(strstr(s_events, "\"name\":\"PedalPos\",\"value\":1200}") != NULL);
    EXPECT_EQ(Board_SetSensor("PedalPos", 9000), 0);
    EXPECT_TRUE(strstr(s_events, "\"value\":9000") == NULL);
    Vmcu_SetEventHook(NULL);
}

static void sensor_ranges_by_kind(void)
{
    int32_t lo, hi;
    EXPECT_EQ(Board_SensorRange("BrakeSw", &lo, &hi), 1);
    EXPECT_TRUE(lo == 0 && hi == 1);
    EXPECT_EQ(Board_SensorRange("CoolantTemp", &lo, &hi), 1);
    EXPECT_TRUE(lo == -40 && hi == 150);
    EXPECT_EQ(Board_SensorRange("PedalPos", &lo, &hi), 1);
    EXPECT_TRUE(lo == 0 && hi == 5000);
    EXPECT_EQ(Board_SensorRange("NoSuchSensor", &lo, &hi), 0);
}

static void a_bench_without_chips_has_no_board(void)
{
>>>>>>> REPLACE
```

```c id=t5-tests-test-board-aurix-c-5 replace=tests/test_board_aurix.c
<<<<<<< FIND
    TLIB_CASE(0, a_pot_drives_its_wiper_voltage),
    TLIB_CASE(0, values_outside_the_range_change_nothing),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
};
=======
    TLIB_CASE(0, a_pot_drives_its_wiper_voltage),
    TLIB_CASE(0, values_outside_the_range_change_nothing),
    TLIB_CASE(0, chip_events_follow_mode_rst_and_int),
    TLIB_CASE(0, sensor_events_at_start_and_on_each_change),
    TLIB_CASE(0, sensor_ranges_by_kind),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
};
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t5-tests-test-board-aurix-c-1 t5-tests-test-board-aurix-c-2 t5-tests-test-board-aurix-c-3 t5-tests-test-board-aurix-c-4 t5-tests-test-board-aurix-c-5
```

- [ ] **Step 2: Run the tests to see them fail**

The hook and the emitters do not exist yet:

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:50:5: error: call to undeclared function 'Vmcu_SetEventHook'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:215:5: error: call to undeclared function 'Vmcu_SetEventHook'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:216:5: error: call to undeclared function 'Board_EmitInfo'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:234:5: error: call to undeclared function 'Vmcu_SetEventHook'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:235:5: error: call to undeclared function 'Board_EmitInfo'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:247:15: error: call to undeclared function 'Board_SensorRange'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:249:15: error: call to undeclared function 'Board_SensorRange'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:251:15: error: call to undeclared function 'Board_SensorRange'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:253:15: error: call to undeclared function 'Board_SensorRange'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
9 errors generated.
```

- [ ] **Step 3: Emit the chip and sensor events and read the sensor command**

`vmcu/board.c` (6 edits):

```c id=t5-vmcu-board-c-1 replace=vmcu/board.c
<<<<<<< FIND
#include "dev_l9966.h"
#include <math.h>
#include <string.h>

=======
#include "dev_l9966.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

>>>>>>> REPLACE
```

```c id=t5-vmcu-board-c-2 replace=vmcu/board.c
<<<<<<< FIND
static int32_t               s_value[255];          /* sensor values now */
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */

static uint32_t ntc_ohm(const Vmcu_BoardSensor *s, int32_t celsius)
=======
static int32_t               s_value[255];          /* sensor values now */
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */
static int8_t                s_rst[VMCU_L9966_MAX], s_sync[VMCU_L9966_MAX];   /* levels the chip pins see */
static int8_t                s_shown[VMCU_L9966_MAX][4];   /* mode, RST, SYNC, INT last emitted; -1 = not yet */

static const char *const s_modeNames[] = { "WAKE", "RST_ACTIVE", "INIT", "NORMAL" };

static uint32_t ntc_ohm(const Vmcu_BoardSensor *s, int32_t celsius)
>>>>>>> REPLACE
```

```c id=t5-vmcu-board-c-3 replace=vmcu/board.c
<<<<<<< FIND
}

static void apply_sensor(uint8_t i)
{
=======
}

static void sensor_range(const Vmcu_BoardSensor *s, int32_t *lo, int32_t *hi)
{
    *lo = s->kind == VMCU_SENSOR_NTC ? -40 : 0;
    *hi = s->kind == VMCU_SENSOR_NTC ? 150 : s->kind == VMCU_SENSOR_POT ? 5000 : 1;
}

static void emit_sensor(uint8_t i)
{
    Vmcu_Emitf("{\"type\":\"sensor\",\"t\":%llu,\"name\":\"%s\",\"value\":%ld}", (unsigned long long)Vmcu_Now(),
               s_cb->sensors[i].name, (long)s_value[i]);
}

static void apply_sensor(uint8_t i)
{
>>>>>>> REPLACE
```

```c id=t5-vmcu-board-c-4 replace=vmcu/board.c
<<<<<<< FIND
    s_cb = b != NULL ? b->chips : NULL;
    memset(s_chip, 0, sizeof s_chip);
    if (s_cb == NULL) return;
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++) {
=======
    s_cb = b != NULL ? b->chips : NULL;
    memset(s_chip, 0, sizeof s_chip);
    memset(s_rst, 0, sizeof s_rst);
    memset(s_sync, 0, sizeof s_sync);
    memset(s_shown, -1, sizeof s_shown);
    if (s_cb == NULL) return;
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++) {
>>>>>>> REPLACE
```

```c id=t5-vmcu-board-c-5 replace=vmcu/board.c
<<<<<<< FIND
        for (i = 0u; i < VMCU_L9966_MAX; i++) {
            if (!(net->chips & (1u << i)) || s_chip[i] == NULL) continue;
            if (net->kind == VMCU_NET_L9966_RST) DevL9966_SetRst(i, level);
            else DevL9966_SetSync(i, level);
        }
    }
=======
        for (i = 0u; i < VMCU_L9966_MAX; i++) {
            if (!(net->chips & (1u << i)) || s_chip[i] == NULL) continue;
            if (net->kind == VMCU_NET_L9966_RST) {
                DevL9966_SetRst(i, level);
                s_rst[i] = (int8_t)level;
            } else {
                DevL9966_SetSync(i, level);
                s_sync[i] = (int8_t)level;
            }
        }
    }
>>>>>>> REPLACE
```

```c id=t5-vmcu-board-c-6 replace=vmcu/board.c
<<<<<<< FIND
        s_value[i] = value;
        apply_sensor(i);
        return 1;
    }
    return 0;
}
=======
        s_value[i] = value;
        apply_sensor(i);
        if (Vmcu_EventsOn()) emit_sensor(i);
        return 1;
    }
    return 0;
}

int Board_SensorRange(const char *name, int32_t *lo, int32_t *hi)
{
    uint8_t i;
    if (s_cb == NULL || name == NULL) return 0;
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        sensor_range(&s_cb->sensors[i], lo, hi);
        return 1;
    }
    return 0;
}

void Board_Emit(void)
{
    uint8_t i;
    if (s_cb == NULL || !Vmcu_EventsOn()) return;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        int8_t now[4];
        uint8_t mode;
        if (s_chip[i] == NULL) continue;
        mode = DevL9966_Mode(i);
        now[0] = (int8_t)mode;
        now[1] = s_rst[i];
        now[2] = s_sync[i];
        now[3] = (int8_t)DevL9966_Int(i);
        if (memcmp(now, s_shown[i], sizeof now) == 0) continue;
        memcpy(s_shown[i], now, sizeof now);
        Vmcu_Emitf("{\"type\":\"chip\",\"t\":%llu,\"idx\":%u,\"mode\":\"%s\",\"rst\":%d,\"sync\":%d,\"int\":%d}",
                   (unsigned long long)Vmcu_Now(), (unsigned)i, mode < 4u ? s_modeNames[mode] : "?", now[1], now[2], now[3]);
    }
}

void Board_EmitInfo(void)
{
    static const char *const kinds[] = { "switch", "ntc", "pot" };
    static char buf[2048];
    size_t n = 0u;
    uint8_t i;
    if (s_cb == NULL || !Vmcu_EventsOn()) return;
    n += (size_t)snprintf(buf + n, sizeof buf - n, "{\"type\":\"chips\",\"chips\":[");
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++)
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s{\"name\":\"L9966 %c\",\"addr\":\"%s\"}", i ? "," : "",
                              'A' + i, s_cb->ctrlCfgHigh[i] ? "11b" : "10b");
    n += (size_t)snprintf(buf + n, sizeof buf - n, "],\"sensors\":[");
    for (i = 0u; i < s_cb->sensorCount && n < sizeof buf; i++) {
        const Vmcu_BoardSensor *s = &s_cb->sensors[i];
        int32_t lo, hi;
        sensor_range(s, &lo, &hi);
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s{\"name\":\"%s\",\"chip\":%u,\"io\":%u,\"kind\":\"%s\",\"min\":%ld,\"max\":%ld",
                              i ? "," : "", s->name, s->chip, s->io, s->kind < 3u ? kinds[s->kind] : "?", (long)lo, (long)hi);
        if (n >= sizeof buf) break;
        if (s->kind == VMCU_SENSOR_SWITCH) n += (size_t)snprintf(buf + n, sizeof buf - n, ",\"to\":\"%s\"", s->arg ? "BAT" : "GND");
        else if (s->kind == VMCU_SENSOR_NTC) n += (size_t)snprintf(buf + n, sizeof buf - n, ",\"r25\":%lu,\"beta\":%u",
                                                                  (unsigned long)s->r25Ohm, s->betaK);
        if (n < sizeof buf) n += (size_t)snprintf(buf + n, sizeof buf - n, "}");
    }
    if (n < sizeof buf) (void)snprintf(buf + n, sizeof buf - n, "]}");
    Vmcu_Emitf("%s", buf);
    for (i = 0u; i < s_cb->sensorCount; i++) emit_sensor(i);
    Board_Emit();
}
>>>>>>> REPLACE
```

`vmcu/board.h` (1 edit):

```c id=t5-vmcu-board-h-1 replace=vmcu/board.h
<<<<<<< FIND
uint64_t Board_NextEvent(void);                    /* UINT64_MAX if none */
void     Board_ProcessEvent(uint64_t t);

/* tests: the chip model of L9966 idx, to put it on the wire; NULL if the board has none */
=======
uint64_t Board_NextEvent(void);                    /* UINT64_MAX if none */
void     Board_ProcessEvent(uint64_t t);
void     Board_EmitInfo(void);                     /* events: the chips and sensors, then their state (after meta) */
void     Board_Emit(void);                         /* events: a "chip" line for each chip whose mode, RST, SYNC or INT changed */

/* tests: the chip model of L9966 idx, to put it on the wire; NULL if the board has none */
>>>>>>> REPLACE
```

`vmcu/vmcu.c` (5 edits):

```c id=t5-vmcu-vmcu-c-1 replace=vmcu/vmcu.c
<<<<<<< FIND

/* ---------------------------------------------------------------- events */
int Vmcu_EventsOn(void) { return s_events; }

void Vmcu_Emitf(const char *fmt, ...)
{
    va_list ap;
    if (!s_events) return;
    va_start(ap, fmt);
=======

/* ---------------------------------------------------------------- events */
static void (*s_hook)(const char *line);

int Vmcu_EventsOn(void) { return s_events || s_hook != NULL; }

void Vmcu_SetEventHook(void (*hook)(const char *line)) { s_hook = hook; }

void Vmcu_Emitf(const char *fmt, ...)
{
    va_list ap;
    if (s_hook != NULL) {
        static char line[1024];
        va_start(ap, fmt);
        vsnprintf(line, sizeof line, fmt, ap);
        va_end(ap);
        s_hook(line);
    }
    if (!s_events) return;
    va_start(ap, fmt);
>>>>>>> REPLACE
```

```c id=t5-vmcu-vmcu-c-2 replace=vmcu/vmcu.c
<<<<<<< FIND
        SpiWire_ProcessEvent(s_now);
        Board_ProcessEvent(s_now);
        emit_clock();
    }
=======
        SpiWire_ProcessEvent(s_now);
        Board_ProcessEvent(s_now);
        Board_Emit();
        emit_clock();
    }
>>>>>>> REPLACE
```

```c id=t5-vmcu-vmcu-c-3 replace=vmcu/vmcu.c
<<<<<<< FIND
    Vmcu_PinCfg c;
    Board_PinsChanged();   /* the chips' input pins follow the MCU pins, events or not */
    if (!s_events) return;
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
=======
    Vmcu_PinCfg c;
    Board_PinsChanged();   /* the chips' input pins follow the MCU pins, events or not */
    Board_Emit();
    if (!s_events) return;
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
>>>>>>> REPLACE
```

```c id=t5-vmcu-vmcu-c-4 replace=vmcu/vmcu.c
<<<<<<< FIND
static int apply_command(const char *line)
{
    char cmd[16], pin[16];
    if (json_str(line, "cmd", cmd, sizeof cmd) == NULL) return 0;
    if (strcmp(cmd, "switch") == 0 && json_str(line, "pin", pin, sizeof pin) != NULL) {
        int id = VmcuF_PinByName(pin);
=======
static int apply_command(const char *line)
{
    char cmd[16], pin[16], name[32];
    if (json_str(line, "cmd", cmd, sizeof cmd) == NULL) return 0;
    if (strcmp(cmd, "sensor") == 0 && json_str(line, "name", name, sizeof name) != NULL) {
        const char *x = strstr(line, "\"value\":");
        int32_t v = x != NULL ? (int32_t)atol(x + 8) : 0, lo, hi;
        if (!Board_SensorRange(name, &lo, &hi)) Vmcu_Warn("sensor %s: the board has no such sensor", name);
        else if (x == NULL) Vmcu_Warn("sensor %s: the command has no value", name);
        else if (v < lo || v > hi) Vmcu_Warn("sensor %s: %ld is outside %ld..%ld", name, (long)v, (long)lo, (long)hi);
        else (void)Board_SetSensor(name, v);
        return 1;
    }
    if (strcmp(cmd, "switch") == 0 && json_str(line, "pin", pin, sizeof pin) != NULL) {
        int id = VmcuF_PinByName(pin);
>>>>>>> REPLACE
```

```c id=t5-vmcu-vmcu-c-5 replace=vmcu/vmcu.c
<<<<<<< FIND
    if (s_events) {
        VmcuF_EmitMeta();
        emit_clock();
        Vmcu_PinsChanged();
=======
    if (s_events) {
        VmcuF_EmitMeta();
        Board_EmitInfo();
        emit_clock();
        Vmcu_PinsChanged();
>>>>>>> REPLACE
```

`vmcu/vmcu.h` (2 edits):

```c id=t5-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 (no change) if there is no
                                                          such sensor or the value is outside its kind's range */

typedef struct {
=======
int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 (no change) if there is no
                                                          such sensor or the value is outside its kind's range */
int Board_SensorRange(const char *name, int32_t *lo, int32_t *hi);   /* the values Board_SetSensor takes; 0 if no such sensor */

typedef struct {
>>>>>>> REPLACE
```

```c id=t5-vmcu-vmcu-h-2 replace=vmcu/vmcu.h
<<<<<<< FIND
uint32_t    Vmcu_WarnCount(void);
const char *Vmcu_LastWarn(void);
int         Vmcu_EventsOn(void);
void        Vmcu_Emitf(const char *fmt, ...);   /* emits one JSON line when events are on */

/* ---------- register log (used by tests) ---------- */
=======
uint32_t    Vmcu_WarnCount(void);
const char *Vmcu_LastWarn(void);
int         Vmcu_EventsOn(void);                /* --events, or a test's event hook */
void        Vmcu_Emitf(const char *fmt, ...);   /* emits one JSON line when events are on */
void        Vmcu_SetEventHook(void (*hook)(const char *line));   /* tests: each emitted line goes to hook; NULL ends it */

/* ---------- register log (used by tests) ---------- */
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t5-vmcu-board-c-1 t5-vmcu-board-c-2 t5-vmcu-board-c-3 t5-vmcu-board-c-4 t5-vmcu-board-c-5 t5-vmcu-board-c-6 t5-vmcu-board-h-1 t5-vmcu-vmcu-c-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t5-vmcu-vmcu-c-2 t5-vmcu-vmcu-c-3 t5-vmcu-vmcu-c-4 t5-vmcu-vmcu-c-5 t5-vmcu-vmcu-h-1 t5-vmcu-vmcu-h-2
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
RESULT (aurix, reference): 336/336 passed
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 470/470 passed` and `RESULT (spc58, reference): 451/451 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_board_aurix.c vmcu/board.c vmcu/board.h vmcu/vmcu.c vmcu/vmcu.h
git commit -m "feat(mcal-lab): chips and sensors as events, and the sensor command" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 6: Dashboard chips panel with the L9966 states and the sensor controls

**Files:**
- Modify: `tools/dashboard.mjs`, `tools/dashboard.html`, `README.md`
- Test: `tests/test_dashboard.mjs`

**Interfaces:**
- Consumes: Task 5's `chips`, `chip` and `sensor` events and the `sensor` command.
- Produces: `dashboard.mjs` passes `{{"cmd":"sensor"}}` only with a `name` of 1–31 letters, digits or `_` and an integer `value` (else HTTP 400), and keeps the `chips` event and the last `chip` and `sensor` event of each chip and sensor for a page that joins late (sent right after `meta`). `dashboard.html`: on the Board tab, below the LED and door switch, one card per L9966 (name, address, mode, RST, SYNC and INT lamps; INT stays lit 300 ms after a pulse) and one row per sensor (switch toggle, NTC slider −40..150 °C, pot slider 0..5000 mV, sent on release, current value shown); `chip` (off by default) and `sensor` (on) in the event-log kinds.

The dashboard test starts the app on `aurix-1`; the SPC58 lab board sends no `chips`.

- [ ] **Step 1: Write the failing tests**

`tests/test_dashboard.mjs` (4 edits):

```js id=t6-tests-test-dashboard-mjs-1 replace=tests/test_dashboard.mjs
<<<<<<< FIND
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, an unknown command, the datasheet pages and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
=======
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, the chips panel data and the sensor command (aurix-1), an unknown command,
// the datasheet pages and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
>>>>>>> REPLACE
```

```js id=t6-tests-test-dashboard-mjs-2 replace=tests/test_dashboard.mjs
<<<<<<< FIND
const meta = await waitFor((e) => e.type === 'meta');
check('sends the register and pin metadata', meta && meta.flavor === flavor && meta.periphs.length > 0 && meta.pins.length > 0);
const gpt = await waitFor((e) => e.type === 'gpt');
check('relays Gpt notifications (paced at x1)', gpt && gpt.t >= 10e6);

const sw = meta.board.find((x) => x.kind === 'switch');
=======
const meta = await waitFor((e) => e.type === 'meta');
check('sends the register and pin metadata', meta && meta.flavor === flavor && meta.periphs.length > 0 && meta.pins.length > 0);
const early = [];   // what comes between meta and the first Gpt notification: the board's chips and their state
const gpt = await waitFor((e) => { early.push(e); return e.type === 'gpt'; });
check('relays Gpt notifications (paced at x1)', gpt && gpt.t >= 10e6);

const chips = early.find((e) => e.type === 'chips');
if (flavor === 'aurix') {
  check('sends the three L9966 and the three sensors of aurix-1', chips && chips.chips.length === 3 && chips.sensors.length === 3 &&
        chips.chips.map((c) => c.addr).join() === '10b,11b,11b' &&
        chips.sensors.map((s) => `${s.name}:${s.kind}:${s.min}..${s.max}`).join() === 'BrakeSw:switch:0..1,CoolantTemp:ntc:-40..150,PedalPos:pot:0..5000',
        JSON.stringify(chips));
  const states = early.filter((e) => e.type === 'chip');
  check('sends each chip waiting in WAKE with RST low', states.length === 3 &&
        states.every((s) => s.mode === 'WAKE' && s.rst === 0 && s.sync === 0 && s.int === 1), JSON.stringify(states));
  const temp = early.find((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sends each sensor value at the start', temp && temp.value === 25);
  const r = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 85 }) });
  const set = await waitFor((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sensor command changes the sensor', r.status === 204 && set && set.value === 85);
  await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 200 }) });
  const w = await waitFor((e) => e.type === 'warn' && e.text.startsWith('sensor CoolantTemp'));
  check('a value outside the range is refused with a warning', w && w.text === 'sensor CoolantTemp: 200 is outside -40..150', w && w.text);
} else {
  check('a lab board sends no chips', chips === undefined);
}

const sw = meta.board.find((x) => x.kind === 'switch');
>>>>>>> REPLACE
```

```js id=t6-tests-test-dashboard-mjs-3 replace=tests/test_dashboard.mjs
<<<<<<< FIND
try { alive = (await fetch(url, { signal: AbortSignal.timeout(3000) })).status === 200; } catch { /* bridge is gone */ }
check('bridge still answers after the bad body', alive);
for (const body of ['3', '"x"', '[]', '{"cmd":"switch","pin":"","closed":true}', '{"cmd":"speed","x":-1}']) {
  const r = await fetch(url + 'cmd', { method: 'POST', body }).catch(() => ({ status: 'no answer' }));
  check(`bad command ${body} is refused`, r.status === 400, `got ${r.status}`);
=======
try { alive = (await fetch(url, { signal: AbortSignal.timeout(3000) })).status === 200; } catch { /* bridge is gone */ }
check('bridge still answers after the bad body', alive);
for (const body of ['3', '"x"', '[]', '{"cmd":"switch","pin":"","closed":true}', '{"cmd":"speed","x":-1}',
                    '{"cmd":"sensor","name":"PedalPos","value":1.5}', '{"cmd":"sensor","name":"a b","value":1}']) {
  const r = await fetch(url + 'cmd', { method: 'POST', body }).catch(() => ({ status: 'no answer' }));
  check(`bad command ${body} is refused`, r.status === 400, `got ${r.status}`);
>>>>>>> REPLACE
```

```js id=t6-tests-test-dashboard-mjs-4 replace=tests/test_dashboard.mjs
<<<<<<< FIND
  late.cancel();
  check('late-joining page gets meta first and a history', types[0] === 'meta' && types.includes('history'), types.join(','));
}

=======
  late.cancel();
  check('late-joining page gets meta first and a history', types[0] === 'meta' && types.includes('history'), types.join(','));
  if (flavor === 'aurix') check('late-joining page gets the chips right after meta', types[1] === 'chips', types.join(','));
}

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t6-tests-test-dashboard-mjs-1 t6-tests-test-dashboard-mjs-2 t6-tests-test-dashboard-mjs-3 t6-tests-test-dashboard-mjs-4
```

- [ ] **Step 2: Run the tests to see them fail**

The server neither passes the command nor keeps the new events for a late joiner (the test then waits for events that never come):

Run: `node tests/test_dashboard.mjs --flavor aurix`
Expected:

```text
FAIL  dashboard sends the three L9966 and the three sensors of aurix-1 
FAIL  dashboard sends each chip waiting in WAKE with RST low []
FAIL  dashboard sends each sensor value at the start 
FAIL  dashboard timed out
```

- [ ] **Step 3: Pass the sensor command, keep the chip state, draw the panel**

`README.md` (1 edit):

```markdown id=t6-readme-md-1 replace=README.md
<<<<<<< FIND
`node tools/dashboard.mjs --flavor aurix [--variant S | --seed N] [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only). The **Datasheets** link in the header opens the datasheets of the variant set.

- **Board**: the LEDs light up; click a switch to close or open it.
- **Pins**: every pin's level (high, low, floating), direction and alternate function.
- **Registers**: pick a peripheral to see each register with decoded fields and the `function:line` of the last write.
=======
`node tools/dashboard.mjs --flavor aurix [--variant S | --seed N] [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only). The **Datasheets** link in the header opens the datasheets of the variant set.

- **Board**: the LEDs light up; click a switch to close or open it. On a real board (`aurix-1`) each L9966 shows its mode and its RST, SYNC and INT levels (an INT pulse lasts 16 µs; its lamp holds it for 300 ms), and each sensor has a control: a toggle for a switch, a °C slider for an NTC, an mV slider for a pot.
- **Pins**: every pin's level (high, low, floating), direction and alternate function.
- **Registers**: pick a peripheral to see each register with decoded fields and the `function:line` of the last write.
>>>>>>> REPLACE
```

`tools/dashboard.html` (8 edits):

```html id=t6-tools-dashboard-html-1 replace=tools/dashboard.html
<<<<<<< FIND
  .switch { min-width: 92px; }
  .switch.closed { background: var(--accent); color: #fff; border-color: var(--accent); }
  /* clock */
  #clock { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; }
=======
  .switch { min-width: 92px; }
  .switch.closed { background: var(--accent); color: #fff; border-color: var(--accent); }
  /* chips beside the bench */
  #chips:empty { display: none; }
  #chips { margin-top: 12px; border-top: 1px solid var(--line); padding-top: 12px; }
  .cards { display: flex; flex-wrap: wrap; gap: 10px; margin-bottom: 10px; }
  .chip { gap: 14px; }
  .chip .mode { font-family: ui-monospace, Consolas, monospace; font-size: 12px; font-weight: 600; }
  .sig { display: flex; flex-direction: column; align-items: center; font-size: 11px; color: var(--muted); gap: 2px; }
  .dot { width: 14px; height: 14px; border-radius: 50%; background: var(--low); border: 1px solid #11151d; }
  .dot.on { background: var(--high); }
  .dot.pulse { background: var(--bad); box-shadow: 0 0 10px var(--bad); }
  .sensors { display: grid; grid-template-columns: max-content max-content 1fr max-content; gap: 6px 12px; align-items: center; font-size: 13px; }
  .sensors small { color: var(--muted); }
  .sensors input[type=range] { width: 100%; }
  .sensors .val { font-family: ui-monospace, Consolas, monospace; min-width: 70px; text-align: right; }
  /* clock */
  #clock { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; }
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-2 replace=tools/dashboard.html
<<<<<<< FIND
  .k { display: inline-block; width: 52px; font-weight: 600; }
  .k-det { color: var(--bad); } .k-warn { color: var(--warn); } .k-gpt { color: #22a553; } .k-irq { color: #7b52c7; } .k-reg { color: var(--accent); } .k-switch { color: #0f8a8a; }
  /* scope */
  .scope-bar { display: flex; gap: 8px 12px; flex-wrap: wrap; align-items: center; margin-bottom: 8px; font-size: 13px; }
=======
  .k { display: inline-block; width: 52px; font-weight: 600; }
  .k-det { color: var(--bad); } .k-warn { color: var(--warn); } .k-gpt { color: #22a553; } .k-irq { color: #7b52c7; } .k-reg { color: var(--accent); } .k-switch { color: #0f8a8a; }
  .k-chip { color: #8a5a0f; } .k-sensor { color: #0f6a8a; }
  /* scope */
  .scope-bar { display: flex; gap: 8px 12px; flex-wrap: wrap; align-items: center; margin-bottom: 8px; font-size: 13px; }
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-3 replace=tools/dashboard.html
<<<<<<< FIND
<main>
  <div class="col">
    <section><h2>Board</h2><div id="board"></div></section>
    <section><h2>Oscilloscope</h2>
      <div class="scope-bar" id="scopeChans"></div>
=======
<main>
  <div class="col">
    <section><h2>Board</h2><div id="board"></div><div id="chips"></div></section>
    <section><h2>Oscilloscope</h2>
      <div class="scope-bar" id="scopeChans"></div>
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-4 replace=tools/dashboard.html
<<<<<<< FIND
<script>
const $ = (id) => document.getElementById(id);
const KINDS = ['gpt', 'irq', 'det', 'warn', 'switch', 'reg'];
const shown = new Set(['gpt', 'det', 'warn', 'switch']);
let meta = null, regs = new Map(), pins = new Map(), switches = new Map(), paused = false, ended = false;

=======
<script>
const $ = (id) => document.getElementById(id);
const KINDS = ['gpt', 'irq', 'det', 'warn', 'switch', 'sensor', 'chip', 'reg'];
const shown = new Set(['gpt', 'det', 'warn', 'switch', 'sensor']);
let meta = null, regs = new Map(), pins = new Map(), switches = new Map(), paused = false, ended = false;

>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-5 replace=tools/dashboard.html
<<<<<<< FIND
}

function drawSwitch(pin) {
  const b = $('sw-' + pin);
=======
}

// ---------------------------------------------------------------- chips beside the bench (L9966) and their sensors
let chipInfo = null;
const chipState = new Map(), sensorVals = new Map(), intTimers = new Map();
const unit = (s) => s.kind === 'ntc' ? ' °C' : s.kind === 'pot' ? ' mV' : '';
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };

function onChips(ev) {
  chipInfo = ev;
  const box = $('chips');
  box.innerHTML = '';
  const cards = el('div', 'cards');
  ev.chips.forEach((c, i) => {
    const d = el('div', 'item chip');
    const name = el('div');
    name.append(el('b', '', c.name), el('small', '', `address ${c.addr}`), el('span', 'mode', '–'));
    name.lastChild.id = `chip-${i}-mode`;
    d.append(name);
    for (const s of ['rst', 'sync', 'int']) {
      const sig = el('span', 'sig');
      const dot = el('i', 'dot');
      dot.id = `chip-${i}-${s}`;
      sig.append(dot, s.toUpperCase());
      d.append(sig);
    }
    cards.append(d);
  });
  box.append(cards);
  const grid = el('div', 'sensors');
  for (const s of ev.sensors) {
    const where = `${ev.chips[s.chip] ? ev.chips[s.chip].name : 'L9966'} IO${s.io}`;
    const label = el('div');
    label.append(el('span', '', s.name), el('small', '', ` ${where}`));
    const kind = el('small', '', s.kind === 'switch' ? `switch to ${s.to}` : s.kind === 'ntc' ? `NTC ${s.r25 / 1000} kΩ, β ${s.beta} K` : 'pot');
    let control;
    if (s.kind === 'switch') {
      control = el('button', 'switch');
      control.onclick = () => post({ cmd: 'sensor', name: s.name, value: sensorVals.get(s.name) ? 0 : 1 });
    } else {
      control = el('input');
      Object.assign(control, { type: 'range', min: s.min, max: s.max, step: 1 });
      control.oninput = () => { $(`sensor-${s.name}-val`).textContent = control.value + unit(s); };
      control.onchange = () => post({ cmd: 'sensor', name: s.name, value: Number(control.value) });
    }
    control.id = `sensor-${s.name}`;
    const val = el('span', 'val', '–');
    val.id = `sensor-${s.name}-val`;
    grid.append(label, kind, control, val);
  }
  box.append(grid);
  for (const i of chipState.keys()) drawChip(i);
  for (const name of sensorVals.keys()) drawSensor(name);
}

function drawChip(i) {
  const st = chipState.get(i), mode = $(`chip-${i}-mode`);
  if (!st || !mode) return;
  mode.textContent = st.mode;
  $(`chip-${i}-rst`).classList.toggle('on', st.rst === 1);
  $(`chip-${i}-sync`).classList.toggle('on', st.sync === 1);
  $(`chip-${i}-int`).classList.toggle('on', st.int === 1);
}

// INT pulses last 16 us: the lamp holds each one for 300 ms so it can be seen
function flashInt(i) {
  const dot = $(`chip-${i}-int`);
  if (!dot) return;
  dot.classList.add('pulse');
  clearTimeout(intTimers.get(i));
  intTimers.set(i, setTimeout(() => dot.classList.remove('pulse'), 300));
}

function drawSensor(name) {
  const s = chipInfo && chipInfo.sensors.find((x) => x.name === name), c = $(`sensor-${name}`), v = sensorVals.get(name);
  if (!s || !c) return;
  if (s.kind === 'switch') {
    c.classList.toggle('closed', v === 1);
    c.textContent = v === 1 ? 'closed' : 'open';
    $(`sensor-${name}-val`).textContent = '';
  } else {
    if (document.activeElement !== c) c.value = v;
    $(`sensor-${name}-val`).textContent = v + unit(s);
  }
}

function drawSwitch(pin) {
  const b = $('sw-' + pin);
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-6 replace=tools/dashboard.html
<<<<<<< FIND
    case 'warn': return ev.text;
    case 'switch': return `${ev.pin} ${ev.closed ? 'closed' : 'opened'}`;
    case 'reg': return `${ev.periph}.${ev.reg} = ${hex(ev.new)} (was ${hex(ev.old)}) by ${ev.func}:${ev.line}`;
    default: return '';
=======
    case 'warn': return ev.text;
    case 'switch': return `${ev.pin} ${ev.closed ? 'closed' : 'opened'}`;
    case 'chip': return `${chipInfo && chipInfo.chips[ev.idx] ? chipInfo.chips[ev.idx].name : 'L9966 ' + ev.idx}: ${ev.mode}, RST ${ev.rst}, SYNC ${ev.sync}, INT ${ev.int}`;
    case 'sensor': { const s = chipInfo && chipInfo.sensors.find((x) => x.name === ev.name); return `${ev.name} = ${ev.value}${s ? unit(s) : ''}`; }
    case 'reg': return `${ev.periph}.${ev.reg} = ${hex(ev.new)} (was ${hex(ev.old)}) by ${ev.func}:${ev.line}`;
    default: return '';
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-7 replace=tools/dashboard.html
<<<<<<< FIND
  switch (ev.type) {
    case 'meta': onMeta(ev); scopeOnMeta(ev); break;
    case 'clock':
      $('sys').textContent = mhz(ev.sysHz); $('tim').textContent = mhz(ev.timerHz);
=======
  switch (ev.type) {
    case 'meta': onMeta(ev); scopeOnMeta(ev); break;
    case 'chips': onChips(ev); break;
    case 'chip':
      chipState.set(ev.idx, ev); drawChip(ev.idx);
      if (ev.int === 0) flashInt(ev.idx);
      if (!ev.snap) { eventHistory.push(ev); log(ev); }
      break;
    case 'sensor': sensorVals.set(ev.name, ev.value); drawSensor(ev.name); if (!ev.snap) { eventHistory.push(ev); log(ev); } break;
    case 'clock':
      $('sys').textContent = mhz(ev.sysHz); $('tim').textContent = mhz(ev.timerHz);
>>>>>>> REPLACE
```

```html id=t6-tools-dashboard-html-8 replace=tools/dashboard.html
<<<<<<< FIND
    case 'restart':
      meta = null; regs = new Map(); pins = new Map(); switches = new Map(); eventHistory.length = 0;
      dirtyPins.clear(); dirtyRegs.clear(); newLog = [];
      traces.clear(); simNow = 0; scope.frozenNow = 0; scope.lastTrig = null; scope.markT = null; scope.dirty = true;
=======
    case 'restart':
      meta = null; regs = new Map(); pins = new Map(); switches = new Map(); eventHistory.length = 0;
      chipInfo = null; chipState.clear(); sensorVals.clear(); $('chips').innerHTML = '';
      dirtyPins.clear(); dirtyRegs.clear(); newLog = [];
      traces.clear(); simNow = 0; scope.frozenNow = 0; scope.lastTrig = null; scope.markT = null; scope.dirty = true;
>>>>>>> REPLACE
```

`tools/dashboard.mjs` (5 edits):

```js id=t6-tools-dashboard-mjs-1 replace=tools/dashboard.mjs
<<<<<<< FIND
let state;
function resetState() {
  state = { meta: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(), recent: [], ended: null };
}

=======
let state;
function resetState() {
  state = { meta: null, chips: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(),
            chipState: new Map(), sensors: new Map(), recent: [], ended: null };
}

>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-2 replace=tools/dashboard.mjs
<<<<<<< FIND
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
=======
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'chips': state.chips = ev; break;
    case 'chip': state.chipState.set(ev.idx, ev); break;
    case 'sensor': state.sensors.set(ev.name, ev); break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-3 replace=tools/dashboard.mjs
<<<<<<< FIND
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
=======
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch', 'chip', 'sensor'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-4 replace=tools/dashboard.mjs
<<<<<<< FIND
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.clock) out.push(state.clock);
  // reg/switch snapshot items only restore the page state; the history item fills the log
  for (const ev of [...state.regs.values(), ...state.switches.values()]) out.push({ ...ev, snap: true });
  out.push(...state.pins.values());
  out.push({ type: 'history', events: state.recent });
=======
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.chips) out.push(state.chips);
  if (state.clock) out.push(state.clock);
  // reg/switch/chip/sensor snapshot items only restore the page state; the history item fills the log
  for (const ev of [...state.regs.values(), ...state.switches.values(), ...state.chipState.values(), ...state.sensors.values()]) {
    out.push({ ...ev, snap: true });
  }
  out.push(...state.pins.values());
  out.push({ type: 'history', events: state.recent });
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-5 replace=tools/dashboard.mjs
<<<<<<< FIND
      if (!known('pin', 'closed') || typeof c.pin !== 'string' || !/^[A-Za-z0-9_.]{1,15}$/.test(c.pin) || typeof c.closed !== 'boolean') return null;
      return { cmd: 'switch', pin: c.pin, closed: c.closed };
    case 'speed':
      if (!known('x') || typeof c.x !== 'number' || !Number.isFinite(c.x) || c.x <= 0) return null;
=======
      if (!known('pin', 'closed') || typeof c.pin !== 'string' || !/^[A-Za-z0-9_.]{1,15}$/.test(c.pin) || typeof c.closed !== 'boolean') return null;
      return { cmd: 'switch', pin: c.pin, closed: c.closed };
    case 'sensor':
      if (!known('name', 'value') || typeof c.name !== 'string' || !/^[A-Za-z0-9_]{1,31}$/.test(c.name) ||
          !Number.isInteger(c.value) || Math.abs(c.value) > 1e7) return null;
      return { cmd: 'sensor', name: c.name, value: c.value };
    case 'speed':
      if (!known('x') || typeof c.x !== 'number' || !Number.isFinite(c.x) || c.x <= 0) return null;
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t6-readme-md-1 t6-tools-dashboard-html-1 t6-tools-dashboard-html-2 t6-tools-dashboard-html-3 t6-tools-dashboard-html-4 t6-tools-dashboard-html-5 t6-tools-dashboard-html-6 t6-tools-dashboard-html-7
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-r3a1-qspi-sensors-panel-plan.md . t6-tools-dashboard-html-8 t6-tools-dashboard-mjs-1 t6-tools-dashboard-mjs-2 t6-tools-dashboard-mjs-3 t6-tools-dashboard-mjs-4 t6-tools-dashboard-mjs-5
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `node tests/test_dashboard.mjs --flavor aurix`
Expected:

```text
RESULT dashboard (aurix): 29/29 passed
```

Run: `node tests/test_dashboard.mjs --flavor spc58`
Expected:

```text
RESULT dashboard (spc58): 24/24 passed
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 470/470 passed` and `RESULT (spc58, reference): 451/451 passed`.

- [ ] **Step 5: Commit**

```bash
git add README.md tests/test_dashboard.mjs tools/dashboard.html tools/dashboard.mjs
git commit -m "feat(mcal-lab): dashboard chips panel with the L9966 states and the sensor controls" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 7: Final verification

**Files:** none.

- [ ] **Step 1: Learner builds**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: `RESULT (aurix): 401/470 passed` and `RESULT (spc58): 382/451 passed`: the same 69 failures as before this plan (the step 8 check and the Spi cases of steps 9–12).

- [ ] **Step 2: Dashboard**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `RESULT dashboard (aurix): 29/29 passed` and `RESULT dashboard (spc58): 24/24 passed`.

- [ ] **Step 3: The app on the real board**

Run: `python tools/build.py run --flavor aurix --ref --ms 200`
Expected (last line):

```text
ran 200 ms of virtual time: 19 Gpt notifications, 117 pin changes, 0 DET reports, 0 warnings
```

- [ ] **Step 4: The pages and the panel**

Run: `python tools/build.py sheets --flavor aurix` and open `build/aurix/datasheet/index.html`.
Expected: the Board page lists three sensors with IO pin, kind, part values and range: `BrakeSw` (L9966 A IO3, switch to battery (12 V), open), `CoolantTemp` (L9966 B IO4, NTC thermistor to GND, R25 10 kΩ, β 3435 K, −40 to 150 °C, 25 °C), `PedalPos` (L9966 C IO5, potentiometer (wiper voltage), 0 to 5000 mV, 2500 mV).

Run: `node tools/dashboard.mjs --flavor aurix --ref` and open the address it prints.
Expected: the Board tab shows three L9966 cards in `WAKE` with RST low (the app never releases RST), the BrakeSw toggle and two sliders; moving the CoolantTemp slider to 85 and releasing it logs a `sensor` event with value 85.

- [ ] **Step 5: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output, apart from files that were untracked before Task 1.

## What comes next

The rest of R3a-1, each its own slice: the TC33x table and `aurix-2` on it, seeded boards, the full step 8 check of every side pin, the Requirements page, format 1 retired for AURIX, the page refactor, the input-only pin flag and ports P12/P32. Then R3b: the TCAN2451 and the L9966s on the wire, steps 9–12 on the new chips, step 13, and LSBC and LEE25 retired.
