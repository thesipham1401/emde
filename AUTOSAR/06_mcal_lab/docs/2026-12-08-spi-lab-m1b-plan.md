# MCAL Lab, Sub-project 2, Milestone 1b: Spi driver, variants and exercise steps 8–12 — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Put an AUTOSAR R4.4 SPI handler/driver (level 2: synchronous and asynchronous polling) on top of the M1a SPI bench: the SPI module clock fixed by an MCU variant, variant files for the SBC, EEPROM and MCU board with a generated `Bench_Cfg.c`, the Spi module in the ARXML and the generator, a check that the configuration wires the board's SPI pins (step 8), the reference and skeleton drivers with tests for exercise steps 9–12, and the README section.

**Architecture:** As every lab driver, `Spi.c` is generic (DET checks, buffers, job and sequence engine) and `<flavour>/Spi_Hw.c` touches the registers, joined by four functions in `Mcal_Hw.h`: `Spi_Hw_Init`, `Spi_Hw_DeInit`, `Spi_Hw_StartFrame(dev, ch, data, last)` and `Spi_Hw_FrameDone(&rx)`. The engine moves one frame at a time: `Spi_SyncTransmit` polls each frame to its end; in polling mode `Spi_MainFunction_Handling` advances by at most one frame per call. `tools/variants.py` reads `devices/<kind>/<name>.json` and writes the `Vmcu_SpiBench` the vmcu models use; `tools/gen_config.py` turns the Spi module into `Spi_Cfg.h`/`Spi_PBcfg.c`, computing the DSPI `CTAR` and QSPI `ECON`/`BACON` prescalers from `SpiBaudrate` and the CS times.

**Tech Stack:** C99 compiled by clang (as sub-project 1); Python 3 standard library for the tools; Node 22 for the dashboard smoke test.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-08-spi-lab-design.md` (§6 variants, §7 driver, §8 configuration, §10 exercise steps, §14 "Driver", "Generator", "Variants"). Follows `docs/2026-12-08-spi-lab-m1a-plan.md` (done: commits up to 926661f).

**How this plan was made:** every block below was built and run before the plan was written, and the plan was then replayed from a clean copy of the lab (at 926661f) with the block tool. With the blocks exactly as given, the reference builds pass `RESULT (aurix, reference): 232/232 passed` and `RESULT (spc58, reference): 233/233 passed`, and the dashboard smoke test passes 17/17 on both flavours. If your result differs from an "Expected" line, the transcription differs from the plan: compare before changing code.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`. Start from a clean working tree at 926661f (untracked files outside the paths below do not matter).
- Toolchain as sub-project 1: `clang -std=c99 -Wall -Wextra`, `-Werror` for reference builds (an unused static function or variable stops the build). Python 3 standard library only. Node 22, no npm packages.
- Register access only through `VMCU_READ32`, `VMCU_WRITE32`, `VMCU_MODIFY32`, `VMCU_READ8`, `VMCU_WRITE8` (tests included). The source check enforces it for drivers.
- Drivers and `app/` must not include `vmcu/spi_wire.h`; tests may.
- Chips stay lab parts (`LSBC`, `LEE25`); copy no real datasheet text.
- The C tests always use the default variant set of their flavour, `SBC-A,EE-A,<flavour>-1`; `--variant` changes the app build and the step 8 check only.
- Text files use LF line endings (the block tool writes LF).
- Commit messages: English, `feat(mcal-lab): ...`, ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec (decided while pre-building)

- **SPI module clock.** The SPI unit runs from a fixed frequency per MCU variant (`Vmcu_SpiBenchMcu.clockHz`, which replaces `clockDiv`; 0 = the chip's own clock), not from the clock tree. The generator reads it from the lab parameter `SpiLabModuleClockHz` of `SpiDriver`, not from a reference to an Mcu clock setting; step 8 checks that it matches the board.
- **MISO select** is the lab parameter `SpiLabMisoSelect` of `SpiDriver` (not a Port input-mux parameter). `Spi_Hw_Init` writes it to `SIUL2_IMCR[40]` (SPC58) or `QSPI0_PISEL.MRIS` (AURIX).
- `Spi_DataBufferType` is `uint32`: one buffer element per frame, frames up to 32 bits.
- A job lists its channels with repeated `SpiChannelAssignment` references in transmission order (no channel-list container).
- AURIX `GLOBALCON.TQ` stays 0 (`Spi_ConfigType.TimeQuantum`).
- DSPI frames are 4..16 bits: a 20..32-bit channel is sent as two frames in one CS window, the high (width − 16) bits with `CTAR1` and the low 16 bits with `CTAR0`; LSB first sends the low part first. Allowed widths: DSPI 4..16 and 20..32, QSPI 2..32.
- `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` returns `E_NOT_OK` until Milestone 3.
- `Spi_SyncTransmit` calls no notifications. It gives up on a frame after 100000 status polls (`SPI_LAB_SYNC_POLLS`, about 1 ms of virtual time): job and sequence `FAILED`, `E_NOT_OK`. It reports `SPI_E_SEQ_IN_PROCESS` while an asynchronous sequence is pending.
- `Spi_Cancel`: the job on the unit finishes, then the sequence is `SPI_SEQ_CANCELED` without its notification; jobs never sent go back to `SPI_JOB_OK`.
- Job arbitration: a started non-interruptible sequence keeps the unit; otherwise the highest job priority among the next jobs of the pending sequences wins, the earliest started on a tie.
- Exercise steps: 8 wiring (Port pins + `SpiLabMisoSelect` + clock, checked by `build.py` against `--variant`; with `--ref` the fixture against the default set), 9 init, 10 one synchronous frame, 11 channels/jobs/sequences, 12 asynchronous polling. The test runner now runs steps up to 12.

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
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `vmcu/vmcu.h`, `vmcu/aurix/qspi.c`, `vmcu/spc58/dspi.c` | SPI module clock from the bench (`clockHz`) | 1 |
| `devices/sbc/*.json`, `devices/eeprom/*.json`, `devices/mcu/*.json` | the shipped variants | 2 |
| `tools/variants.py` | load and check variant files; write `Bench_Cfg.c|h` | 2 |
| `tools/gen_config.py` | `--variant`; Spi module → `Spi_Cfg.h`, `Spi_PBcfg.c`; `spi_wiring_problems` | 2, 3, 4 |
| `tools/build.py` | `--variant`, Python test files, suite order, step 8 check | 2, 3, 4 |
| `app/main.c` | registers the generated bench | 2 |
| `mcal/include/Spi.h`, `det/Det.c` | Spi API and types; Spi names in DET output | 3 |
| `config/<flavour>/Mcal.arxml`, `tests/config/<flavour>/Mcal.arxml` | Spi module in the learner and fixture configurations; SPI pins in the fixture | 3, 4 |
| `mcal/include/Mcal_Hw.h` | `Spi_Hw_*` functions | 5 |
| `mcal/reference/Spi.c`, `mcal/reference/<flavour>/Spi_Hw.c` | reference driver | 5, 6, 7 |
| `mcal/src/Spi.c`, `mcal/src/<flavour>/Spi_Hw.c` | learner skeletons with TODOs for steps 9–12 | 5 |
| `tests/test_variants.py`, `tests/test_gen.py`, `tests/test_spi.c`, `tests/lab_test.h`, `tests/test_main.c`, `tests/spi_test.h`, `tests/test_*_spc58.c|aurix.c` | tests | 1–7 |
| `README.md` | SPI section | 7 |

---
### Task 1: SPI module clock fixed by the MCU variant

**Files:**
- Modify: `vmcu/vmcu.h`, `vmcu/aurix/qspi.c`, `vmcu/spc58/dspi.c`
- Test: `tests/spi_test.h`, `tests/test_qspi_aurix.c`, `tests/test_dspi_spc58.c`

**Interfaces:**
- Consumes: M1a's `Vmcu_SpiBench`, `VmcuF_SysClockHz()` (AURIX fSOURCE), `VmcuF_TimerClockHz()` (SPC58 fPER).
- Produces: `Vmcu_SpiBenchMcu.clockHz` (`uint32_t`, in the place of `clockDiv`): the SPI module clock in Hz, 0 = the chip's own clock. `T_CLOCK_HZ` in `spi_test.h` (100 MHz AURIX, 16 MHz SPC58).

The variant's board fixes fQSPI / fPER of the SPI, so that the baud rates in the spec (4 MHz SBC, 5 MHz EEPROM) are reachable on both chips whatever the PLL does. The new tests copy the fixture bench at twice the clock and expect a frame to take half the time.

- [ ] **Step 1: Write the failing tests**

`tests/spi_test.h` (3 edits):

```c id=t1-tests-spi-test-h-1 replace=tests/spi_test.h
<<<<<<< FIND
#define T_ALT1  3u
#define T_MISO_SELECT 0u
#define T_CLOCK_DIV   1u   /* fQSPI = fSOURCE = 100 MHz after reset */
#else
#define T_SCLK  VMCU_PIN_ID(1u, 2u)    /* PB2 */
=======
#define T_ALT1  3u
#define T_MISO_SELECT 0u
#define T_CLOCK_HZ    100000000u   /* fQSPI 100 MHz */
#else
#define T_SCLK  VMCU_PIN_ID(1u, 2u)    /* PB2 */
>>>>>>> REPLACE
```

```c id=t1-tests-spi-test-h-2 replace=tests/spi_test.h
<<<<<<< FIND
#define T_ALT1  2u
#define T_MISO_SELECT 2u
#define T_CLOCK_DIV   1u
#endif

=======
#define T_ALT1  2u
#define T_MISO_SELECT 2u
#define T_CLOCK_HZ    16000000u    /* fPER 16 MHz */
#endif

>>>>>>> REPLACE
```

```c id=t1-tests-spi-test-h-3 replace=tests/spi_test.h
<<<<<<< FIND
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, { T_CS0, T_CS1 }, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_DIV, 4u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
=======
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, { T_CS0, T_CS1 }, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_HZ, 4u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
>>>>>>> REPLACE
```

`tests/test_dspi_spc58.c` (4 edits):

```c id=t1-tests-test-dspi-spc58-c-1 replace=tests/test_dspi_spc58.c
<<<<<<< FIND
/* test_dspi_spc58.c - step 0: the DSPI_0 model with the SBC on CS0 and the EEPROM on CS1.
 * fPER after reset = 16 MHz (IRC, SC_DC0 divide by 1), clockDiv 1: one module clock = 62.5 ns. */
#include "spi_test.h"
#include <string.h>
=======
/* test_dspi_spc58.c - step 0: the DSPI_0 model with the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fPER at 16 MHz: one module clock = 62.5 ns. */
#include "spi_test.h"
#include <string.h>
>>>>>>> REPLACE
```

```c id=t1-tests-test-dspi-spc58-c-2 replace=tests/test_dspi_spc58.c
<<<<<<< FIND
#define TO_EE(b, c)  (DSPI_PUSHR_PCS(1u) | (1u << DSPI_PUSHR_CTAS_SHIFT) | ((c) ? DSPI_PUSHR_CONT : 0u) | (b))

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], T_MISO_SELECT);
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC);
    VMCU_WRITE32(DSPI_0->CTAR[1], CTAR_EE);
}

=======
#define TO_EE(b, c)  (DSPI_PUSHR_PCS(1u) | (1u << DSPI_PUSHR_CTAS_SHIFT) | ((c) ? DSPI_PUSHR_CONT : 0u) | (b))

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], T_MISO_SELECT);
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC);
    VMCU_WRITE32(DSPI_0->CTAR[1], CTAR_EE);
}

static void setup(void)
{
    SpiTest_Fresh();
    setup_registers();
}

>>>>>>> REPLACE
```

```c id=t1-tests-test-dspi-spc58-c-3 replace=tests/test_dspi_spc58.c
<<<<<<< FIND
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
=======
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void module_clock_comes_from_the_variant(void)
{
    /* the same registers with fPER = 32 MHz: every time halves */
    static Vmcu_SpiBench fast;
    fast = SpiTest_Bench;
    fast.mcu.clockHz = 32000000u;
    Vmcu_SetSpiBench(&fast);
    Vmcu_Reset();
    setup_registers();
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS / 2u - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
>>>>>>> REPLACE
```

```c id=t1-tests-test-dspi-spc58-c-4 replace=tests/test_dspi_spc58.c
<<<<<<< FIND
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, baud_follows_pbr_br_and_dbr),
    TLIB_CASE(0, eoq_stops_the_queue_until_eoqf_is_cleared),
=======
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, module_clock_comes_from_the_variant),
    TLIB_CASE(0, baud_follows_pbr_br_and_dbr),
    TLIB_CASE(0, eoq_stops_the_queue_until_eoqf_is_cleared),
>>>>>>> REPLACE
```

`tests/test_qspi_aurix.c` (5 edits):

```c id=t1-tests-test-qspi-aurix-c-1 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
/* test_qspi_aurix.c - step 0: the QSPI0 model with the SBC on CS0 and the EEPROM on CS1.
 * fQSPI = 100 MHz after reset (back-up clock, clockDiv 1). TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
#include "spi_test.h"
#include <string.h>
=======
/* test_qspi_aurix.c - step 0: the QSPI0 model with the SBC on CS0 and the EEPROM on CS1.
 * the fixture bench fixes fQSPI at 100 MHz. TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
#include "spi_test.h"
#include <string.h>
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-2 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
=======
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static void setup_registers(void)
{
    SpiTest_RoutePins();
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-3 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
    VMCU_WRITE32(QSPI0->ECON[1], ECON_EE);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

=======
    VMCU_WRITE32(QSPI0->ECON[1], ECON_EE);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
}

static void setup(void)
{
    SpiTest_Fresh();
    setup_registers();
}

>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-4 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
=======
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void module_clock_comes_from_the_variant(void)
{
    /* the same registers with fQSPI = 200 MHz: every time halves */
    static Vmcu_SpiBench fast;
    fast = SpiTest_Bench;
    fast.mcu.clockHz = 200000000u;
    Vmcu_SetSpiBench(&fast);
    Vmcu_Reset();
    setup_registers();
    start();
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS / 2u - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
>>>>>>> REPLACE
```

```c id=t1-tests-test-qspi-aurix-c-5 replace=tests/test_qspi_aurix.c
<<<<<<< FIND
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, baud_follows_tq_q_and_abc),
    TLIB_CASE(0, full_tx_fifo_sets_the_overflow_flag),
=======
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, module_clock_comes_from_the_variant),
    TLIB_CASE(0, baud_follows_tq_q_and_abc),
    TLIB_CASE(0, full_tx_fifo_sets_the_overflow_flag),
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t1-tests-spi-test-h-1 t1-tests-spi-test-h-2 t1-tests-spi-test-h-3 t1-tests-test-dspi-spc58-c-1 t1-tests-test-dspi-spc58-c-2 t1-tests-test-dspi-spc58-c-3 t1-tests-test-dspi-spc58-c-4 t1-tests-test-qspi-aurix-c-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t1-tests-test-qspi-aurix-c-2 t1-tests-test-qspi-aurix-c-3 t1-tests-test-qspi-aurix-c-4 t1-tests-test-qspi-aurix-c-5
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the compile stops with `tests\spi_test.h:34:111: error: implicit conversion from 'unsigned int' to 'uint8_t' (aka 'unsigned char') changes value from 100000000 to 0 [-Werror,-Wconstant-conversion]` (the fixture's 100 MHz lands in a `uint8_t` field: `clockHz` does not exist yet)

- [ ] **Step 3: Use the bench clock in both SPI units**

`vmcu/aurix/qspi.c` (1 edit):

```c id=t1-vmcu-aurix-qspi-c-1 replace=vmcu/aurix/qspi.c
<<<<<<< FIND
}

/* the module clock: fSOURCE / clockDiv of the MCU variant */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t div = (b != NULL && b->mcu.clockDiv > 0u) ? b->mcu.clockDiv : 1u;
    return VmcuF_SysClockHz() / div;
}

=======
}

/* the module clock fQSPI: fixed by the MCU variant (lab); without one, the system clock */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    return (b != NULL && b->mcu.clockHz > 0u) ? b->mcu.clockHz : VmcuF_SysClockHz();
}

>>>>>>> REPLACE
```

`vmcu/spc58/dspi.c` (1 edit):

```c id=t1-vmcu-spc58-dspi-c-1 replace=vmcu/spc58/dspi.c
<<<<<<< FIND
}

/* the module clock the DSPI divides: fPER / clockDiv of the MCU variant */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t div = (b != NULL && b->mcu.clockDiv > 0u) ? b->mcu.clockDiv : 1u;
    return VmcuF_TimerClockHz() / div;
}

=======
}

/* the module clock fPER the DSPI divides: fixed by the MCU variant (lab); without one, the peripheral clock */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    return (b != NULL && b->mcu.clockHz > 0u) ? b->mcu.clockHz : VmcuF_TimerClockHz();
}

>>>>>>> REPLACE
```

`vmcu/vmcu.h` (1 edit):

```c id=t1-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
    uint8_t  misoSelect;                 /* SPC58 IMCR / AURIX PISEL.MRIS value that selects the MISO pin */
    uint8_t  misoBoardPull;              /* VMCU_PULL_*: resistor on the board's MISO net */
    uint8_t  clockDiv;                   /* SPI module clock = AURIX fSOURCE / clockDiv, SPC58 fPER / clockDiv */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
} Vmcu_SpiBenchMcu;
=======
    uint8_t  misoSelect;                 /* SPC58 IMCR / AURIX PISEL.MRIS value that selects the MISO pin */
    uint8_t  misoBoardPull;              /* VMCU_PULL_*: resistor on the board's MISO net */
    uint32_t clockHz;                    /* SPI module clock in Hz, fixed by the MCU variant (lab); 0 = the chip's own clock */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
} Vmcu_SpiBenchMcu;
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t1-vmcu-aurix-qspi-c-1 t1-vmcu-spc58-dspi-c-1 t1-vmcu-vmcu-h-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 152/152 passed` and `RESULT (spc58, reference): 153/153 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/spi_test.h tests/test_dspi_spc58.c tests/test_qspi_aurix.c vmcu/aurix/qspi.c vmcu/spc58/dspi.c vmcu/vmcu.h
git commit -m "feat(mcal-lab): run the SPI units from a module clock fixed by the MCU variant" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: Variant files and the generated bench

**Files:**
- Create: `devices/sbc/SBC-A.json`, `SBC-B.json`, `SBC-C.json`, `devices/eeprom/EE-A.json`, `EE-B.json`, `devices/mcu/aurix-1.json`, `aurix-2.json`, `spc58-1.json`, `spc58-2.json`, `tools/variants.py`
- Modify: `tools/gen_config.py`, `tools/build.py`, `app/main.c`
- Test: `tests/test_variants.py`

**Interfaces:**
- Consumes: `Vmcu_SpiBench` with `clockHz` (Task 1).
- Produces:
  - `tools/variants.py`: `VariantError`, `KINDS`, `DEVICES` (the `devices/` folder; tests patch it), `default_set(flavor) -> "SBC-A,EE-A,<flavor>-1"`, `pin_by_name(flavor, name)`, `max_alt(flavor, pin)`, `AURIX_PORTS`, `load(kind, name) -> dict`, `load_set(spec) -> {"name", "sbc", "eeprom", "mcu", "flavor"}`, `bench_c(vs)`, `bench_h(vs)`. Errors name the file as `devices/<kind>/<name>.json: <key>: <message>`.
  - `gen_config.py --variant SET` writes `Bench_Cfg.c` (`const Vmcu_SpiBench Bench_Config`) and `Bench_Cfg.h` (`BENCH_VARIANT`); a set of the other flavour stops with `ERROR variant <set>: <mcu> is a <fl> board; ...`.
  - `build.py`: `--variant` (app build; picks the flavour), `gen(flavor, kind, variant)`, test builds use `default_set(flavor)`; `PY_TESTS = [(0, "Variants", "test_variants.py"), (7, "Gen", "test_gen.py")]` run by `run_py_tests`.
  - `app/main.c` calls `Vmcu_SetSpiBench(&Bench_Config)`.

Variant contents (spec §6): SBC-A mode 1, 16-bit frames, DEV_ID 0xA1; SBC-B mode 0, 24-bit frames with CRC-8 (poly 0x1D, init 0xFF), DEV_ID 0xB2; SBC-C a tighter watchdog window. EE-A 2 address bytes, 32-byte pages; EE-B 3 address bytes. aurix-1: P15.3/5/7, CS0 P15.2, CS1 P15.1, ALT3, MRIS 1, 100 MHz, FIFO 4, SBC on CS0; aurix-2: P22.x, MRIS 2, 80 MHz, FIFO 6, SBC on CS1. spc58-1: PB2..PB6, IMCR 2, 80 MHz; spc58-2: PC0..PC4, IMCR 3, 40 MHz, SBC on CS1, no MISO pull.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py`:

```python id=t2-tests-test-variants-py create=tests/test_variants.py
#!/usr/bin/env python3
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use. Run:
    python tests/test_variants.py
"""
import contextlib
import copy
import io
import json
import os
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402
import variants  # noqa: E402

SHIPPED = {
    "sbc": ["SBC-A", "SBC-B", "SBC-C"],
    "eeprom": ["EE-A", "EE-B"],
    "mcu": ["aurix-1", "aurix-2", "spc58-1", "spc58-2"],
}


def shipped(kind, name):
    with open(os.path.join(ROOT, "devices", kind, name + ".json"), encoding="utf-8") as f:
        return json.load(f)


class Broken:
    """A copy of devices/ in a temporary folder with one variant file changed."""

    def __init__(self, kind, name, change):
        self.tmp = tempfile.TemporaryDirectory()
        for k, names in SHIPPED.items():
            os.makedirs(os.path.join(self.tmp.name, k))
            for n in names:
                d = shipped(k, n)
                if (k, n) == (kind, name):
                    change(d)
                with open(os.path.join(self.tmp.name, k, n + ".json"), "w", encoding="utf-8") as f:
                    json.dump(d, f)

    def __enter__(self):
        self.patch = mock.patch.object(variants, "DEVICES", self.tmp.name)
        self.patch.start()
        return self

    def __exit__(self, *exc):
        self.patch.stop()
        self.tmp.cleanup()


class ShippedVariants(unittest.TestCase):
    def test_every_shipped_file_is_valid(self):
        for kind, names in SHIPPED.items():
            for name in names:
                variants.load(kind, name)

    def test_every_combination_is_a_valid_set(self):
        for s in SHIPPED["sbc"]:
            for e in SHIPPED["eeprom"]:
                for m in SHIPPED["mcu"]:
                    vs = variants.load_set("%s,%s,%s" % (s, e, m))
                    self.assertEqual(vs["flavor"], m.split("-")[0])

    def test_default_set_per_flavor(self):
        self.assertEqual(variants.default_set("aurix"), "SBC-A,EE-A,aurix-1")
        self.assertEqual(variants.default_set("spc58"), "SBC-A,EE-A,spc58-1")


class BenchFile(unittest.TestCase):
    def test_aurix_default_set(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P15.3, P15.5, P15.7, CS0 P15.2, CS1 P15.1, ALT3, MRIS 1, pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 243u, 245u, 247u, { 242u, 241u }, 3u, 3u, { 3u, 3u }, 1u, VMCU_PULL_UP, 100000000u, 4u },", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
        self.assertIn("{ 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },", c)

    def test_crc_variant_and_swapped_chip_selects(self):
        c = variants.bench_c(variants.load_set("SBC-B,EE-B,spc58-2"))
        self.assertIn("{ 32u, 33u, 34u, { 35u, 36u }, 1u, 1u, { 2u, 2u }, 3u, VMCU_PULL_NONE, 40000000u, 5u },", c)
        self.assertIn("{ 0u, 0u, 24u, 1u, 0x1Du, 0xFFu, 0xB2u, 2u,", c)
        self.assertIn("    1u,   /* the board connects the SBC to CS1 */", c)
        self.assertIn("    0u,   /* the board connects the EEPROM to CS0 */", c)

    def test_generator_writes_the_bench_only_with_a_variant(self):
        for variant, expect in ((None, False), ("SBC-A,EE-A,aurix-1", True)):
            with tempfile.TemporaryDirectory() as tmp:
                argv = ["--flavor", "aurix", "--arxml", os.path.join(ROOT, "tests", "config", "aurix", "Mcal.arxml"),
                        "--board", os.path.join(ROOT, "tests", "config", "aurix", "board.json"), "--out", tmp]
                if variant:
                    argv += ["--variant", variant]
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(gen_config.main(argv), 0)
                self.assertEqual("Bench_Cfg.c" in os.listdir(tmp), expect)

    def test_generator_rejects_a_set_of_the_other_flavor(self):
        out = io.StringIO()
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(out):
            rc = gen_config.main(["--flavor", "aurix", "--arxml", os.path.join(ROOT, "tests", "config", "aurix", "Mcal.arxml"),
                                  "--board", os.path.join(ROOT, "tests", "config", "aurix", "board.json"), "--out", tmp,
                                  "--variant", "SBC-A,EE-A,spc58-1"])
        self.assertEqual(rc, 1)
        self.assertIn("ERROR variant SBC-A,EE-A,spc58-1: spc58-1 is a spc58 board", out.getvalue())


class BrokenVariants(unittest.TestCase):
    def expect(self, kind, name, change, message):
        with Broken(kind, name, change):
            with self.assertRaises(variants.VariantError) as e:
                variants.load(kind, name)
        self.assertIn(message, str(e.exception))

    def test_unknown_variant_lists_the_known_ones(self):
        with self.assertRaises(variants.VariantError) as e:
            variants.load_set("SBC-Z,EE-A,aurix-1")
        self.assertIn("devices/sbc/SBC-Z.json: no such sbc variant (have SBC-A, SBC-B, SBC-C)", str(e.exception))

    def test_set_needs_three_names(self):
        with self.assertRaises(variants.VariantError):
            variants.load_set("SBC-A,aurix-1")

    def test_missing_key(self):
        self.expect("sbc", "SBC-A", lambda d: d.pop("devId"), "devices/sbc/SBC-A.json: devId: missing")

    def test_spi_mode_out_of_range(self):
        self.expect("sbc", "SBC-A", lambda d: d.update(mode=4), "mode: 4 is outside 0..3")

    def test_24_bit_frame_needs_a_crc(self):
        self.expect("sbc", "SBC-A", lambda d: d.update(frameBits=24), "crc: a 24-bit frame needs {poly, init}")

    def test_watchdog_window_closes_before_it_opens(self):
        self.expect("sbc", "SBC-C", lambda d: d.update(wdOpenUs=20000), "wdCloseUs: the window closes (12000 us) before it opens (20000 us)")

    def test_size_not_a_whole_number_of_pages(self):
        self.expect("eeprom", "EE-A", lambda d: d.update(sizeBytes=8200), "sizeBytes: 8200 is not a whole number of 32-byte pages")

    def test_pin_that_does_not_exist(self):
        self.expect("mcu", "aurix-1", lambda d: d["pins"]["sclk"].update(pin="P16.3"), "pins.sclk.pin: 'P16.3' is not a pin of this aurix")

    def test_alternate_function_the_pin_does_not_have(self):
        self.expect("mcu", "spc58-2", lambda d: d["pins"]["cs0"].update(alt=5), "pins.cs0.alt: 5 is outside 1..4")

    def test_pin_used_twice(self):
        self.expect("mcu", "aurix-1", lambda d: d["pins"]["cs1"].update(pin="P15.2"), "pins.cs1.pin: P15.2 is already used by cs0")

    def test_both_chips_on_one_chip_select(self):
        self.expect("mcu", "spc58-1", lambda d: d["board"].update(eepromCs=0), "board.eepromCs: the SBC and the EEPROM cannot share CS0")

    def test_name_must_match_the_file(self):
        self.expect("eeprom", "EE-B", lambda d: d.update(name="EE-X"), "name: must be 'EE-B' (the file name)")


if __name__ == "__main__":
    unittest.main()
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t2-tests-test-variants-py
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_variants.py`
Expected: `ModuleNotFoundError: No module named 'variants'`

- [ ] **Step 3: Add the variants, the bench generator and the build option**

`app/main.c` (2 edits):

```c id=t2-app-main-c-1 replace=app/main.c
<<<<<<< FIND
#include "App.h"
#include "Board_Cfg.h"
#include "vmcu.h"

=======
#include "App.h"
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"

>>>>>>> REPLACE
```

```c id=t2-app-main-c-2 replace=app/main.c
<<<<<<< FIND
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_Start(argc, argv);
    App_Init();
=======
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(&Bench_Config);   /* the SPI chips of the variant set (build.py --variant) */
    Vmcu_Start(argc, argv);
    App_Init();
>>>>>>> REPLACE
```

`devices/eeprom/EE-A.json`:

```json id=t2-devices-eeprom-ee-a-json create=devices/eeprom/EE-A.json
{
  "name": "EE-A",
  "part": "LEE25",
  "addressBytes": 2,
  "pageSize": 32,
  "sizeBytes": 8192,
  "twcUs": 5000,
  "sclkMaxHz": 5000000,
  "csLeadMinNs": 100,
  "csTrailMinNs": 100,
  "csIdleMinNs": 100
}
```

`devices/eeprom/EE-B.json`:

```json id=t2-devices-eeprom-ee-b-json create=devices/eeprom/EE-B.json
{
  "name": "EE-B",
  "part": "LEE25",
  "addressBytes": 3,
  "pageSize": 64,
  "sizeBytes": 131072,
  "twcUs": 3000,
  "sclkMaxHz": 10000000,
  "csLeadMinNs": 50,
  "csTrailMinNs": 50,
  "csIdleMinNs": 100
}
```

`devices/mcu/aurix-1.json`:

```json id=t2-devices-mcu-aurix-1-json create=devices/mcu/aurix-1.json
{
  "name": "aurix-1",
  "flavor": "aurix",
  "spiUnit": "QSPI0",
  "spiClockHz": 100000000,
  "fifoDepth": 4,
  "pins": {
    "sclk": {
      "pin": "P15.3",
      "alt": 3
    },
    "mosi": {
      "pin": "P15.5",
      "alt": 3
    },
    "miso": {
      "pin": "P15.7",
      "select": 1
    },
    "cs0": {
      "pin": "P15.2",
      "alt": 3
    },
    "cs1": {
      "pin": "P15.1",
      "alt": 3
    }
  },
  "board": {
    "sbcCs": 0,
    "eepromCs": 1,
    "misoPull": "UP"
  }
}
```

`devices/mcu/aurix-2.json`:

```json id=t2-devices-mcu-aurix-2-json create=devices/mcu/aurix-2.json
{
  "name": "aurix-2",
  "flavor": "aurix",
  "spiUnit": "QSPI0",
  "spiClockHz": 80000000,
  "fifoDepth": 6,
  "pins": {
    "sclk": {
      "pin": "P22.3",
      "alt": 3
    },
    "mosi": {
      "pin": "P22.0",
      "alt": 3
    },
    "miso": {
      "pin": "P22.1",
      "select": 2
    },
    "cs0": {
      "pin": "P22.2",
      "alt": 3
    },
    "cs1": {
      "pin": "P22.4",
      "alt": 2
    }
  },
  "board": {
    "sbcCs": 1,
    "eepromCs": 0,
    "misoPull": "NONE"
  }
}
```

`devices/mcu/spc58-1.json`:

```json id=t2-devices-mcu-spc58-1-json create=devices/mcu/spc58-1.json
{
  "name": "spc58-1",
  "flavor": "spc58",
  "spiUnit": "DSPI_0",
  "spiClockHz": 80000000,
  "fifoDepth": 4,
  "pins": {
    "sclk": {
      "pin": "PB2",
      "alt": 1
    },
    "mosi": {
      "pin": "PB3",
      "alt": 1
    },
    "miso": {
      "pin": "PB4",
      "select": 2
    },
    "cs0": {
      "pin": "PB5",
      "alt": 1
    },
    "cs1": {
      "pin": "PB6",
      "alt": 2
    }
  },
  "board": {
    "sbcCs": 0,
    "eepromCs": 1,
    "misoPull": "UP"
  }
}
```

`devices/mcu/spc58-2.json`:

```json id=t2-devices-mcu-spc58-2-json create=devices/mcu/spc58-2.json
{
  "name": "spc58-2",
  "flavor": "spc58",
  "spiUnit": "DSPI_0",
  "spiClockHz": 40000000,
  "fifoDepth": 5,
  "pins": {
    "sclk": {
      "pin": "PC0",
      "alt": 1
    },
    "mosi": {
      "pin": "PC1",
      "alt": 1
    },
    "miso": {
      "pin": "PC2",
      "select": 3
    },
    "cs0": {
      "pin": "PC3",
      "alt": 2
    },
    "cs1": {
      "pin": "PC4",
      "alt": 2
    }
  },
  "board": {
    "sbcCs": 1,
    "eepromCs": 0,
    "misoPull": "NONE"
  }
}
```

`devices/sbc/SBC-A.json`:

```json id=t2-devices-sbc-sbc-a-json create=devices/sbc/SBC-A.json
{
  "name": "SBC-A",
  "part": "LSBC",
  "mode": 1,
  "frameBits": 16,
  "crc": null,
  "sclkMaxHz": 4000000,
  "csLeadMinNs": 250,
  "csTrailMinNs": 250,
  "csIdleMinNs": 1000,
  "wdOpenUs": 10000,
  "wdCloseUs": 30000,
  "wdFailLimit": 3,
  "devId": "0xA1"
}
```

`devices/sbc/SBC-B.json`:

```json id=t2-devices-sbc-sbc-b-json create=devices/sbc/SBC-B.json
{
  "name": "SBC-B",
  "part": "LSBC",
  "mode": 0,
  "frameBits": 24,
  "crc": {
    "poly": "0x1D",
    "init": "0xFF"
  },
  "sclkMaxHz": 2000000,
  "csLeadMinNs": 500,
  "csTrailMinNs": 500,
  "csIdleMinNs": 2000,
  "wdOpenUs": 15000,
  "wdCloseUs": 25000,
  "wdFailLimit": 2,
  "devId": "0xB2"
}
```

`devices/sbc/SBC-C.json`:

```json id=t2-devices-sbc-sbc-c-json create=devices/sbc/SBC-C.json
{
  "name": "SBC-C",
  "part": "LSBC",
  "mode": 3,
  "frameBits": 16,
  "crc": null,
  "sclkMaxHz": 5000000,
  "csLeadMinNs": 100,
  "csTrailMinNs": 100,
  "csIdleMinNs": 600,
  "wdOpenUs": 8000,
  "wdCloseUs": 12000,
  "wdFailLimit": 1,
  "devId": "0xC3"
}
```

`tools/build.py` (10 edits):

```python id=t2-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND
--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
Needs clang and Python 3 (standard library only).
"""
=======
--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
--variant SBC,EEPROM,MCU picks the SPI chips and board (devices/*.json) of the app build; the MCU variant
fixes the flavour, so --flavor may be left out. Default: SBC-A,EE-A,<flavor>-1. The tests always use the
default set of their flavour.
Needs clang and Python 3 (standard library only).
"""
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-2 replace=tools/build.py
<<<<<<< FIND
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if os.name == "nt" else ""
=======
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, default_set, load_set  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if os.name == "nt" else ""
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-3 replace=tools/build.py
<<<<<<< FIND


def gen(flavor, kind):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor>."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
=======


def gen(flavor, kind, variant):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor>."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-4 replace=tools/build.py
<<<<<<< FIND
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", os.path.join(src, "Mcal.arxml"), "--board", os.path.join(src, "board.json"),
                        "--out", out])
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(os.path.join(src, "Mcal.arxml")))
=======
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", os.path.join(src, "Mcal.arxml"), "--board", os.path.join(src, "board.json"),
                        "--out", out, "--variant", variant])
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(os.path.join(src, "Mcal.arxml")))
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-5 replace=tools/build.py
<<<<<<< FIND


def build_app(flavor, ref):
    gendir = gen(flavor, "app")
    sources, includes = common(flavor, ref, gendir)
    sources += sorted(glob.glob(os.path.join(ROOT, "app", "*.c")))
    out = os.path.join(ROOT, "build", flavor, "app" + EXE)
    compile_exe(flavor, ref, sources, includes, out)
    print("built %s" % rel(out))
    return out

=======


def build_app(flavor, ref, variant):
    gendir = gen(flavor, "app", variant)
    sources, includes = common(flavor, ref, gendir)
    sources += sorted(glob.glob(os.path.join(ROOT, "app", "*.c")))
    out = os.path.join(ROOT, "build", flavor, "app" + EXE)
    compile_exe(flavor, ref, sources, includes, out)
    print("built %s (variant set %s)" % (rel(out), variant))
    return out

>>>>>>> REPLACE
```

```python id=t2-tools-build-py-6 replace=tools/build.py
<<<<<<< FIND

def build_tests(flavor, ref):
    gendir = gen(flavor, "test")
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
=======

def build_tests(flavor, ref):
    gendir = gen(flavor, "test", default_set(flavor))
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-7 replace=tools/build.py
<<<<<<< FIND


# ----------------------------------------------------------------------------- commands
def cmd_test(args):
=======


# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (7, "Gen", "test_gen.py")]


def run_py_tests(step, name, script):
    """Runs one unittest file; prints its summary line in the test runner's format; returns (passed, total)."""
    g = subprocess.run([sys.executable, os.path.join(ROOT, "tests", script)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
    m = re.search(r"Ran (\d+) test", g.stderr)
    n = int(m.group(1)) if m else 0
    failed = len(re.findall(r"^(FAIL|ERROR):", g.stderr, re.M))
    if g.returncode != 0 and failed == 0:
        failed = max(1, n)
    print("Step %d · %s: %d/%d passed" % (step, name, n - failed, n))
    if g.returncode != 0:
        print(g.stderr)
    return n - failed, n


# ----------------------------------------------------------------------------- commands
def cmd_test(args):
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-8 replace=tools/build.py
<<<<<<< FIND
    p, t = run_checks(args.step, args.ref)
    passed, total = passed + p, total + t
    if args.step >= 7:
        g = subprocess.run([sys.executable, os.path.join(ROOT, "tests", "test_gen.py")], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
        m = re.search(r"Ran (\d+) test", g.stderr)
        n = int(m.group(1)) if m else 0
        failed = len(re.findall(r"^(FAIL|ERROR):", g.stderr, re.M))
        if g.returncode != 0 and failed == 0:
            failed = max(1, n)
        print("Step 7 · Gen: %d/%d passed" % (n - failed, n))
        if g.returncode != 0:
            print(g.stderr)
        passed, total = passed + n - failed, total + n
    print("RESULT (%s%s): %d/%d passed" % (args.flavor, ", reference" if args.ref else "", passed, total))
    return 0 if passed == total else 1
=======
    p, t = run_checks(args.step, args.ref)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
        if args.step >= step:
            p, t = run_py_tests(step, name, script)
            passed, total = passed + p, total + t
    print("RESULT (%s%s): %d/%d passed" % (args.flavor, ", reference" if args.ref else "", passed, total))
    return 0 if passed == total else 1
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-9 replace=tools/build.py
<<<<<<< FIND

def cmd_run(args):
    exe = build_app(args.flavor, args.ref)
    try:
        r = subprocess.run([exe, "--events", "--max-ms", str(args.ms)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
=======

def cmd_run(args):
    exe = build_app(args.flavor, args.ref, args.variant)
    try:
        r = subprocess.run([exe, "--events", "--max-ms", str(args.ms)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
>>>>>>> REPLACE
```

```python id=t2-tools-build-py-10 replace=tools/build.py
<<<<<<< FIND
    ap = argparse.ArgumentParser(description="MCAL lab build driver")
    ap.add_argument("command", choices=["test", "run", "gen", "app"])
    ap.add_argument("--flavor", choices=["aurix", "spc58"], default="aurix")
    ap.add_argument("--ref", action="store_true", help="link mcal/reference instead of mcal/src")
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    args = ap.parse_args()
    if args.command == "gen":
        gen(args.flavor, "app")
        gen(args.flavor, "test")
        return 0
    if args.command == "app":
        build_app(args.flavor, args.ref)
        return 0
    if args.command == "run":
=======
    ap = argparse.ArgumentParser(description="MCAL lab build driver")
    ap.add_argument("command", choices=["test", "run", "gen", "app"])
    ap.add_argument("--flavor", choices=["aurix", "spc58"])
    ap.add_argument("--variant", help="variant set SBC,EEPROM,MCU for the app build, e.g. SBC-B,EE-A,spc58-2")
    ap.add_argument("--ref", action="store_true", help="link mcal/reference instead of mcal/src")
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    args = ap.parse_args()
    if args.variant is None:
        args.flavor = args.flavor or "aurix"
        args.variant = default_set(args.flavor)
    else:
        try:
            vs = load_set(args.variant)
        except VariantError as e:
            sys.exit("ERROR " + str(e).replace("\n", "\nERROR "))
        if args.flavor is not None and args.flavor != vs["flavor"]:
            sys.exit("ERROR --flavor %s disagrees with the MCU variant %s (%s): leave --flavor out" % (
                args.flavor, vs["mcu"]["name"], vs["flavor"]))
        args.flavor = vs["flavor"]
    if args.command == "gen":
        gen(args.flavor, "app", args.variant)
        gen(args.flavor, "test", default_set(args.flavor))
        return 0
    if args.command == "app":
        build_app(args.flavor, args.ref, args.variant)
        return 0
    if args.command == "run":
>>>>>>> REPLACE
```

`tools/gen_config.py` (6 edits):

```python id=t2-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND
Usage:
    python tools/gen_config.py --flavor aurix --arxml config/aurix/Mcal.arxml \
        --board config/aurix/board.json --out build/aurix/gen/app

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
=======
Usage:
    python tools/gen_config.py --flavor aurix --arxml config/aurix/Mcal.arxml \
        --board config/aurix/board.json --out build/aurix/gen/app [--variant SBC-A,EE-A,aurix-1]

--variant also writes Bench_Cfg.c|h: the SPI chips and board wiring of that variant set (devices/*.json).

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-2 replace=tools/gen_config.py
<<<<<<< FIND
import xml.etree.ElementTree as ET

# ----------------------------------------------------------------------------- flavour data
AURIX_PORTS = [0, 2, 10, 11, 13, 14, 15, 20, 21, 22, 23, 33]
GPT_HW = {
    "aurix": ["STM0_CMP0", "STM0_CMP1", "STM1_CMP0", "STM1_CMP1"],
=======
import xml.etree.ElementTree as ET

from variants import AURIX_PORTS, VariantError, bench_c, bench_h, load_set, max_alt, pin_by_name

# ----------------------------------------------------------------------------- flavour data
GPT_HW = {
    "aurix": ["STM0_CMP0", "STM0_CMP1", "STM1_CMP0", "STM1_CMP1"],
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-3 replace=tools/gen_config.py
<<<<<<< FIND


def pin_by_name(flavor, name):
    try:
        if flavor == "aurix":
            port, idx = name[1:].split(".")
            port, idx = int(port), int(idx)
            if port in AURIX_PORTS and 0 <= idx <= 15:
                return port * 16 + idx
        else:
            port, idx = ord(name[1]) - ord("A"), int(name[2:])
            if name[0] == "P" and 0 <= port <= 7 and 0 <= idx <= 15:
                return port * 16 + idx
    except (ValueError, IndexError):
        pass
    return None


def pin_valid(flavor, pin):
    if flavor == "aurix":
        return 0 <= pin and pin // 16 in AURIX_PORTS
    return 0 <= pin < 128


def max_alt(flavor, pin):
    """Lab pin-capability table: highest alternate function the pin supports."""
    if flavor == "aurix":
        return 3 if pin // 16 in (0, 33) else 7
    return 4 if pin // 16 <= 3 else 2


=======


def pin_valid(flavor, pin):
    if flavor == "aurix":
        return 0 <= pin and pin // 16 in AURIX_PORTS
    return 0 <= pin < 128


>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-4 replace=tools/gen_config.py
<<<<<<< FIND
# ----------------------------------------------------------------------------- generator
class Gen:
    def __init__(self, flavor, arxml, board):
        self.flavor = flavor
        self.arxml = arxml
        self.board_path = board
        self.errors = []
        self.files = {}
=======
# ----------------------------------------------------------------------------- generator
class Gen:
    def __init__(self, flavor, arxml, board, variant=None):
        self.flavor = flavor
        self.arxml = arxml
        self.board_path = board
        self.variant = variant
        self.errors = []
        self.files = {}
>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-5 replace=tools/gen_config.py
<<<<<<< FIND
        self.gen_gpt(modules["Gpt"])
        self.gen_board()


=======
        self.gen_gpt(modules["Gpt"])
        self.gen_board()
        if self.variant is not None:
            self.gen_bench()

    # ---------------------------------------------------------------- SPI bench (variant set)
    def gen_bench(self):
        try:
            vs = load_set(self.variant)
        except VariantError as e:
            for line in str(e).splitlines():
                self.error("variant " + self.variant, line)
            return
        if vs["flavor"] != self.flavor:
            self.error("variant " + self.variant, "%s is a %s board; this configuration is for %s" % (vs["mcu"]["name"], vs["flavor"], self.flavor))
            return
        self.files["Bench_Cfg.h"] = bench_h(vs)
        self.files["Bench_Cfg.c"] = bench_c(vs)


>>>>>>> REPLACE
```

```python id=t2-tools-gen-config-py-6 replace=tools/gen_config.py
<<<<<<< FIND
    ap.add_argument("--board", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args(argv)
    g = Gen(args.flavor, args.arxml, args.board)
    g.run()
    if g.errors:
=======
    ap.add_argument("--board", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--variant", help="variant set SBC,EEPROM,MCU: also write Bench_Cfg.c|h")
    args = ap.parse_args(argv)
    g = Gen(args.flavor, args.arxml, args.board, args.variant)
    g.run()
    if g.errors:
>>>>>>> REPLACE
```

`tools/variants.py`:

```python id=t2-tools-variants-py create=tools/variants.py
#!/usr/bin/env python3
"""variants.py - the variant set: one SBC, one EEPROM and one MCU variant from devices/*/<name>.json.

    python tools/variants.py SBC-A,EE-A,aurix-1     validate a set and print its bench as C

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), and later the datasheets and the checker, all read it. Standard library only.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVICES = os.path.join(ROOT, "devices")
KINDS = ("sbc", "eeprom", "mcu")

AURIX_PORTS = [0, 2, 10, 11, 13, 14, 15, 20, 21, 22, 23, 33]
SPI_UNIT = {"aurix": "QSPI0", "spc58": "DSPI_0"}
FIFO_MAX = {"aurix": 7, "spc58": 16}
MISO_SELECT_MAX = {"aurix": 7, "spc58": 15}


class VariantError(Exception):
    """A variant file is missing, unreadable or invalid. str() is one line per problem."""


def default_set(flavor):
    return "SBC-A,EE-A,%s-1" % flavor


def pin_by_name(flavor, name):
    """Lab pin ID (port * 16 + pin) of 'P15.3' (AURIX) or 'PB2' (SPC58); None if the pin does not exist."""
    try:
        if flavor == "aurix":
            port, idx = name[1:].split(".")
            port, idx = int(port), int(idx)
            if name[0] == "P" and port in AURIX_PORTS and 0 <= idx <= 15:
                return port * 16 + idx
        else:
            port, idx = ord(name[1]) - ord("A"), int(name[2:])
            if name[0] == "P" and 0 <= port <= 7 and 0 <= idx <= 15:
                return port * 16 + idx
    except (ValueError, IndexError, TypeError):
        pass
    return None


def max_alt(flavor, pin):
    """Lab pin-capability table: highest alternate function the pin supports."""
    if flavor == "aurix":
        return 3 if pin // 16 in (0, 33) else 7
    return 4 if pin // 16 <= 3 else 2


def number(text):
    """'0xA1' or 161 -> 161."""
    return int(text, 0) if isinstance(text, str) else text


class Checker:
    def __init__(self, where):
        self.where = where
        self.problems = []

    def bad(self, key, msg):
        self.problems.append("%s: %s: %s" % (self.where, key, msg))

    def need(self, d, key, kind=int, lo=None, hi=None, choices=None, prefix=""):
        """d[key] checked for kind, range and choices; None (and a problem) if it fails. prefix names d."""
        if key not in d:
            self.bad(prefix + key, "missing")
            return None
        v = d[key]
        if kind is int:
            try:
                v = number(v)
            except ValueError:
                v = None
            if not isinstance(v, int) or isinstance(v, bool):
                self.bad(prefix + key, "must be an integer, got %r" % d[key])
                return None
            if (lo is not None and v < lo) or (hi is not None and v > hi):
                self.bad(prefix + key, "%d is outside %s..%s" % (v, lo, hi))
                return None
        elif not isinstance(v, kind):
            self.bad(prefix + key, "must be a %s, got %r" % (kind.__name__, v))
            return None
        if choices is not None and v not in choices:
            self.bad(prefix + key, "%r is not one of %s" % (v, ", ".join(str(c) for c in choices)))
            return None
        return v


def timing(c, d):
    c.need(d, "sclkMaxHz", lo=100000, hi=50000000)
    for k in ("csLeadMinNs", "csTrailMinNs", "csIdleMinNs"):
        c.need(d, k, lo=0, hi=100000)


def check_sbc(d, c):
    c.need(d, "part", str, choices=["LSBC"])
    c.need(d, "mode", lo=0, hi=3)
    bits = c.need(d, "frameBits", choices=[16, 24])
    crc = d.get("crc", "missing")
    if crc == "missing":
        c.bad("crc", "missing (null for no CRC)")
    elif bits == 24 and not isinstance(crc, dict):
        c.bad("crc", "a 24-bit frame needs {poly, init}")
    elif bits == 16 and crc is not None:
        c.bad("crc", "a 16-bit frame has no CRC: use null")
    elif isinstance(crc, dict):
        c.need(crc, "poly", lo=1, hi=255, prefix="crc.")
        c.need(crc, "init", lo=0, hi=255, prefix="crc.")
    timing(c, d)
    lo = c.need(d, "wdOpenUs", lo=0, hi=1000000)
    hi = c.need(d, "wdCloseUs", lo=1, hi=1000000)
    if lo is not None and hi is not None and lo >= hi:
        c.bad("wdCloseUs", "the window closes (%d us) before it opens (%d us)" % (hi, lo))
    c.need(d, "wdFailLimit", lo=1, hi=15)
    c.need(d, "devId", lo=0, hi=255)


def check_eeprom(d, c):
    c.need(d, "part", str, choices=["LEE25"])
    c.need(d, "addressBytes", choices=[2, 3])
    page = c.need(d, "pageSize", choices=[16, 32, 64, 128, 256])
    size = c.need(d, "sizeBytes", lo=1024, hi=131072)
    if page and size and size % page:
        c.bad("sizeBytes", "%d is not a whole number of %d-byte pages" % (size, page))
    c.need(d, "twcUs", lo=1, hi=20000)
    timing(c, d)


def check_mcu(d, c):
    flavor = c.need(d, "flavor", str, choices=["aurix", "spc58"])
    if flavor is None:
        return
    c.need(d, "spiUnit", str, choices=[SPI_UNIT[flavor]])
    c.need(d, "spiClockHz", lo=1000000, hi=300000000)
    c.need(d, "fifoDepth", lo=1, hi=FIFO_MAX[flavor])
    pins = d.get("pins")
    if not isinstance(pins, dict):
        c.bad("pins", "missing")
        return
    used = {}
    for sig in ("sclk", "mosi", "miso", "cs0", "cs1"):
        p = pins.get(sig)
        if not isinstance(p, dict):
            c.bad("pins." + sig, "missing")
            continue
        pin = pin_by_name(flavor, p.get("pin"))
        if pin is None:
            c.bad("pins.%s.pin" % sig, "%r is not a pin of this %s" % (p.get("pin"), flavor))
            continue
        if pin in used:
            c.bad("pins.%s.pin" % sig, "%s is already used by %s" % (p["pin"], used[pin]))
        used[pin] = sig
        if sig == "miso":
            c.need(p, "select", lo=0, hi=MISO_SELECT_MAX[flavor], prefix="pins.miso.")
        else:
            c.need(p, "alt", lo=1, hi=max_alt(flavor, pin), prefix="pins.%s." % sig)
    board = d.get("board")
    if not isinstance(board, dict):
        c.bad("board", "missing")
        return
    a = c.need(board, "sbcCs", choices=[0, 1], prefix="board.")
    b = c.need(board, "eepromCs", choices=[0, 1], prefix="board.")
    if a is not None and a == b:
        c.bad("board.eepromCs", "the SBC and the EEPROM cannot share CS%d" % a)
    c.need(board, "misoPull", str, choices=["NONE", "UP", "DOWN"], prefix="board.")


CHECK = {"sbc": check_sbc, "eeprom": check_eeprom, "mcu": check_mcu}


def load(kind, name):
    path = os.path.join(DEVICES, kind, name + ".json")
    rel = "devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path):
        have = sorted(f[:-5] for f in os.listdir(os.path.join(DEVICES, kind)) if f.endswith(".json"))
        raise VariantError("%s: no such %s variant (have %s)" % (rel, kind, ", ".join(have)))
    try:
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
    except ValueError as e:
        raise VariantError("%s: not valid JSON: %s" % (rel, e))
    c = Checker(rel)
    if d.get("name") != name:
        c.bad("name", "must be %r (the file name)" % name)
    CHECK[kind](d, c)
    if c.problems:
        raise VariantError("\n".join(c.problems))
    return d


def load_set(spec):
    """'SBC-A,EE-A,aurix-1' -> {'name', 'sbc', 'eeprom', 'mcu', 'flavor'}; raises VariantError."""
    names = [n.strip() for n in spec.split(",")]
    if len(names) != 3:
        raise VariantError("a variant set is SBC,EEPROM,MCU (for example %s), got %r" % (default_set("aurix"), spec))
    problems, parts = [], {}
    for kind, name in zip(KINDS, names):
        try:
            parts[kind] = load(kind, name)
        except VariantError as e:
            problems.append(str(e))
    if problems:
        raise VariantError("\n".join(problems))
    parts["name"] = ",".join(names)
    parts["flavor"] = parts["mcu"]["flavor"]
    return parts


def bench_c(vs):
    """Bench_Cfg.c: the Vmcu_SpiBench the vmcu models use for this variant set."""
    sbc, ee, mcu = vs["sbc"], vs["eeprom"], vs["mcu"]
    fl, pins, board = mcu["flavor"], mcu["pins"], mcu["board"]
    pid = {s: pin_by_name(fl, pins[s]["pin"]) for s in ("sclk", "mosi", "miso", "cs0", "cs1")}
    crc = sbc["crc"] or {"poly": 0, "init": 0}
    lines = [
        "/* Bench_Cfg.c - generated by tools/gen_config.py from the variant set %s. Do not edit. */" % vs["name"],
        '#include "Bench_Cfg.h"',
        "",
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
            sbc["mode"] >> 1, sbc["mode"] & 1, sbc["frameBits"], 1 if sbc["crc"] else 0, number(crc["poly"]),
            number(crc["init"]), number(sbc["devId"]), sbc["wdFailLimit"], sbc["sclkMaxHz"], sbc["csLeadMinNs"],
            sbc["csTrailMinNs"], sbc["csIdleMinNs"], sbc["wdOpenUs"], sbc["wdCloseUs"]),
        "    %du,   /* the board connects the SBC to CS%d */" % (board["sbcCs"], board["sbcCs"]),
        "    /* %s: address bytes, page, size, tWC (ns), fSCLK max, lead, trail, idle (ns) */" % ee["name"],
        "    { %du, %du, %du, %du, %du, %du, %du, %du }," % (
            ee["addressBytes"], ee["pageSize"], ee["sizeBytes"], ee["twcUs"] * 1000, ee["sclkMaxHz"], ee["csLeadMinNs"],
            ee["csTrailMinNs"], ee["csIdleMinNs"]),
        "    %du,   /* the board connects the EEPROM to CS%d */" % (board["eepromCs"], board["eepromCs"]),
        "};",
        "",
    ]
    return "\n".join(lines)


def bench_h(vs):
    return ("/* Bench_Cfg.h - generated by tools/gen_config.py. Do not edit. */\n"
            "#ifndef BENCH_CFG_H\n#define BENCH_CFG_H\n\n#include \"vmcu.h\"\n\n"
            "#define BENCH_VARIANT \"%s\"\n\n"
            "extern const Vmcu_SpiBench Bench_Config;   /* register it with Vmcu_SetSpiBench before Vmcu_Reset/Vmcu_Start */\n\n"
            "#endif\n" % vs["name"])


def main(argv):
    if len(argv) != 1:
        print(__doc__.strip())
        return 2
    try:
        vs = load_set(argv[0])
    except VariantError as e:
        print("ERROR " + str(e).replace("\n", "\nERROR "))
        return 1
    print(bench_c(vs))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t2-app-main-c-1 t2-app-main-c-2 t2-devices-eeprom-ee-a-json t2-devices-eeprom-ee-b-json t2-devices-mcu-aurix-1-json t2-devices-mcu-aurix-2-json t2-devices-mcu-spc58-1-json t2-devices-mcu-spc58-2-json
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t2-devices-sbc-sbc-a-json t2-devices-sbc-sbc-b-json t2-devices-sbc-sbc-c-json t2-tools-build-py-1 t2-tools-build-py-2 t2-tools-build-py-3 t2-tools-build-py-4 t2-tools-build-py-5
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t2-tools-build-py-6 t2-tools-build-py-7 t2-tools-build-py-8 t2-tools-build-py-9 t2-tools-build-py-10 t2-tools-gen-config-py-1 t2-tools-gen-config-py-2 t2-tools-gen-config-py-3
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t2-tools-gen-config-py-4 t2-tools-gen-config-py-5 t2-tools-gen-config-py-6 t2-tools-variants-py
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 0 · Variants: 19/19 passed`, then `RESULT (aurix, reference): 171/171 passed` and `RESULT (spc58, reference): 172/172 passed`.

Run: `python tools/build.py run --ref --variant SBC-B,EE-B,spc58-2 --ms 200`
Expected: the app runs with `0 DET reports, 0 warnings`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_variants.py app/main.c devices/eeprom/EE-A.json devices/eeprom/EE-B.json devices/mcu/aurix-1.json devices/mcu/aurix-2.json devices/mcu/spc58-1.json devices/mcu/spc58-2.json devices/sbc/SBC-A.json devices/sbc/SBC-B.json devices/sbc/SBC-C.json tools/build.py tools/gen_config.py tools/variants.py
git commit -m "feat(mcal-lab): add SBC, EEPROM and MCU variant files and generate the SPI bench from a variant set" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: Spi.h and the Spi configuration

**Files:**
- Create: `mcal/include/Spi.h`, `tests/test_spi.c`
- Modify: `tools/gen_config.py`, `tools/build.py`, `det/Det.c`, `config/aurix/Mcal.arxml`, `config/spc58/Mcal.arxml`
- Test: `tests/test_gen.py`, `tests/test_spi.c`, `tests/config/aurix/Mcal.arxml`, `tests/config/spc58/Mcal.arxml`

**Interfaces:**
- Consumes: Task 2 (`Bench_Cfg.h`, `pin_by_name`, variant sets).
- Produces:
  - `Spi.h`: `SPI_MODULE_ID` 83, `SPI_SID_*`, `SPI_E_*`, `Spi_ChannelType` (uint8), `Spi_JobType` (uint16), `Spi_SequenceType` (uint8), `Spi_HWUnitType`, `Spi_NumberOfDataType`, `Spi_DataBufferType` (uint32), `Spi_StatusType`, `Spi_JobResultType`, `Spi_SeqResultType`, `Spi_AsyncModeType`, `Spi_BufferType` (`SPI_IB`, `SPI_EB`), `Spi_ExternalDeviceConfigType {CsId, CsEnabled, CsActiveHigh, Cpol, Cpha, BaudrateHz, HwTiming, HwDelays}`, `Spi_ChannelConfigType {BufferType, DataWidth, LsbFirst, DefaultData, Length, IbOffset}`, `Spi_JobConfigType {Priority, Device, Channels, ChannelCount, EndNotification}`, `Spi_SequenceConfigType {Interruptible, Jobs, JobCount, EndNotification}`, `Spi_ConfigType {Channels, ChannelCount, Jobs, JobCount, Sequences, SequenceCount, Devices, DeviceCount, MisoSelect, TimeQuantum}`, `SPI_LAB_IB_POOL` 64, every R4.4 level-2 API and `Spi_Lab_Reset`.
  - Generated `Spi_Cfg.h`: `SpiConf_SpiExternalDevice_<Name>`, `SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`, notification prototypes, `extern const Spi_ConfigType Spi_Config`; `Spi_PBcfg.c`.
  - The fixture: devices `Sbc` (CS0, 4 MHz, LEADING, idle LOW) and `Eeprom` (CS1, 5 MHz, TRAILING); channels `SbcFrame` (IB 16 bits ×1), `EeCmd` (IB 8 ×3), `EeData` (EB 8, max 32, default 0xFF), `EeStatus` (IB 8 ×2), `EeWren` (IB 8 ×1, default 0x06); jobs `SbcJob` (priority 3, notification `Test_SpiSbcJobEnd`), `EeWrenJob` (1), `EeAccessJob` (1, [EeCmd, EeData]), `EeStatusJob` (0); sequences `SbcSeq` (non-interruptible, `Test_SpiSbcSeqEnd`), `EeWriteSeq` (interruptible, [EeWrenJob, EeAccessJob], `Test_SpiEeSeqEnd`), `EeReadSeq`, `EeStatusSeq`, `EeWriteLockedSeq` (non-interruptible, [EeWrenJob, EeAccessJob]).

Prescaler search (spec §8.3). DSPI: SCK = f(1+DBR)/(PBR·BR), PBR ∈ {2,3,5,7}, BR ∈ {2,4,6,8,16..32768}; the highest SCK not above `SpiBaudrate` wins (ties: DBR 0, then the lower PBR, then the lower BR); each delay is pre ∈ {1,3,5,7} × 2^(s+1) clocks, the smallest not below the requested time. QSPI: SCLK = f/((Q+1)(A+B+C+1)), A, B, C ∈ 0..3; one delay unit is (Q+1) clocks and lead/trail/idle are 1..8 units; the highest SCLK wins, then the shortest delays. Below 50 % of the request is an error.

- [ ] **Step 1: Write the failing tests and the fixture configuration**

`tests/test_gen.py` (5 edits):

```python id=t3-tests-test-gen-py-1 replace=tests/test_gen.py
<<<<<<< FIND
        return self

    def add(self, name, param, value):
        pv, found = self._values(name, param)
=======
        return self

    def set_ref(self, name, ref, index, target):
        """Points the index-th reference `ref` of container `name` at /EcucConfig/Spi/SpiDriver/<target>."""
        for c in self.tree.iter(Q + "ECUC-CONTAINER-VALUE"):
            rv = c.find(Q + "REFERENCE-VALUES")
            if c.find(Q + "SHORT-NAME").text != name or rv is None:
                continue
            found = [r for r in rv if r.find(Q + "DEFINITION-REF").text.split("/")[-1] == ref]
            if index == len(found):   # one more: copy the last
                copy = ET.fromstring(ET.tostring(found[-1]))
                rv.append(copy)
                found.append(copy)
            found[index].find(Q + "VALUE-REF").text = "/EcucConfig/Spi/SpiDriver/" + target
            return self
        raise KeyError("%s/%s" % (name, ref))

    def add(self, name, param, value):
        pv, found = self._values(name, param)
>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-2 replace=tests/test_gen.py
<<<<<<< FIND
        return self

    def generate(self):
        """Runs the generator; returns (exit code, printed lines)."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
=======
        return self

    def generate(self, read=None):
        """Runs the generator; returns (exit code, printed lines, file names), plus the text of file `read`."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-3 replace=tests/test_gen.py
<<<<<<< FIND
                                      "--out", os.path.join(tmp, "gen")])
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
        return rc, out.getvalue().splitlines(), files

=======
                                      "--out", os.path.join(tmp, "gen")])
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
            if read is not None:
                with open(os.path.join(tmp, "gen", read), encoding="utf-8") as f:
                    return rc, out.getvalue().splitlines(), files, f.read()
        return rc, out.getvalue().splitlines(), files

>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-4 replace=tests/test_gen.py
<<<<<<< FIND
                    self.assertEqual(sorted(os.listdir(tmp)), sorted([
                        "Board_Cfg.c", "Board_Cfg.h", "Dio_Cfg.h", "Dio_Lcfg.c", "Gpt_Cfg.h", "Gpt_PBcfg.c",
                        "Mcu_Cfg.h", "Mcu_PBcfg.c", "Port_Cfg.h", "Port_PBcfg.c"]))

    def test_pll_dividers_are_computed(self):
        self.assertEqual(gen_config.pll_aurix(300e6)[1], {"Ndiv": 29, "Pdiv": 0, "K2div": 1})
        self.assertEqual(gen_config.pll_spc58(160e6)[1], {"Prediv": 1, "Mfd": 16, "Rfdphi": 4})


=======
                    self.assertEqual(sorted(os.listdir(tmp)), sorted([
                        "Board_Cfg.c", "Board_Cfg.h", "Dio_Cfg.h", "Dio_Lcfg.c", "Gpt_Cfg.h", "Gpt_PBcfg.c",
                        "Mcu_Cfg.h", "Mcu_PBcfg.c", "Port_Cfg.h", "Port_PBcfg.c", "Spi_Cfg.h", "Spi_PBcfg.c"]))

    def test_pll_dividers_are_computed(self):
        self.assertEqual(gen_config.pll_aurix(300e6)[1], {"Ndiv": 29, "Pdiv": 0, "K2div": 1})
        self.assertEqual(gen_config.pll_spc58(160e6)[1], {"Prediv": 1, "Mfd": 16, "Rfdphi": 4})

    def test_spi_prescalers_are_computed(self):
        # AURIX, fQSPI 100 MHz: SBC 4 MHz = Q 24 (unit 250 ns), IDLE 3 (4 units = 1000 ns)
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, TRUE, FALSE, 0u, 1u, 4000000u, 0x00000018u, 0x00000030u },", c)
        # SPC58, fPER 80 MHz: PBR 5, BR 4; lead and trail 5 x 4 = 20 clocks = 250 ns, idle 5 x 16 = 80 clocks = 1000 ns
        rc, _, _, c = Arxml("spc58").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, TRUE, FALSE, 0u, 1u, 4000000u, 0x00AA1131u, 0x00000000u },", c)

    def test_spi_baud_rate_rounds_down(self):
        # 3 MHz is not reachable from fPER 80 MHz: the highest rate below it is 80 MHz / (PBR 7 x BR 4) = 2.857 MHz
        rc, _, _, c = Arxml("spc58").set("Sbc", "SpiBaudrate", "3.0E6").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("2857143 Hz (asked 3000000)", c)


>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-5 replace=tests/test_gen.py
<<<<<<< FIND


if __name__ == "__main__":
    unittest.main()
=======


class InvalidSpiConfigurations(InvalidConfigurations):
    def test_level_other_than_2(self):
        self.expect_error(Arxml().set("SpiGeneral", "SpiLevelDelivered", 1), "/SpiGeneral/SpiLevelDelivered", "level 2")

    def test_unreachable_baud_rate(self):
        self.expect_error(Arxml().set("Sbc", "SpiBaudrate", "100.0"), "/Sbc/SpiBaudrate", "cannot be reached")
        self.expect_error(Arxml("spc58").set("Sbc", "SpiBaudrate", "100.0"), "/Sbc/SpiBaudrate", "cannot be reached")

    def test_cs_times_longer_than_the_qspi_can_delay_at_this_rate(self):
        self.expect_error(Arxml().set("Sbc", "SpiLabTimeCsIdleNs", 50000), "/Sbc/SpiBaudrate", "at most 8 units")

    def test_unknown_chip_select(self):
        self.expect_error(Arxml().set("Sbc", "SpiCsIdentifier", "CS2"), "/Sbc/SpiCsIdentifier", "must be CS0 or CS1")

    def test_hardware_unit_of_the_other_chip(self):
        self.expect_error(Arxml().set("Sbc", "SpiHwUnit", "DSPI_0"), "/Sbc/SpiHwUnit", "is not the SPI unit of this aurix")

    def test_data_width_the_unit_cannot_send(self):
        self.expect_error(Arxml().set("SbcFrame", "SpiDataWidth", 33), "/SbcFrame/SpiDataWidth", "QSPI frames are 2..32 bits")
        self.expect_error(Arxml("spc58").set("SbcFrame", "SpiDataWidth", 18), "/SbcFrame/SpiDataWidth", "DSPI frames are 4..16 bits")

    def test_default_data_wider_than_the_frame(self):
        self.expect_error(Arxml().set("EeWren", "SpiDefaultData", 256), "/EeWren/SpiDefaultData", "does not fit 8 bits")

    def test_ib_buffers_beyond_the_pool(self):
        self.expect_error(Arxml().set("EeCmd", "SpiIbNBuffers", 63), "/SpiDriver", "the IB channels need 67 buffer elements")

    def test_channel_id_gap(self):
        self.expect_error(Arxml().set("EeWren", "SpiChannelId", 7), "/SpiChannelId", "without gaps")

    def test_job_refers_to_something_that_is_not_a_channel(self):
        self.expect_error(Arxml().set_ref("SbcJob", "SpiChannelAssignment", 0, "Sbc"), "/SbcJob/SpiChannelAssignment",
                          "which is not a SpiChannel")

    def test_job_priority_above_3(self):
        self.expect_error(Arxml().set("SbcJob", "SpiJobPriority", 4), "/SbcJob/SpiJobPriority", "outside 0..3")

    def test_job_twice_in_a_sequence(self):
        self.expect_error(Arxml().set_ref("EeWriteSeq", "SpiJobAssignment", 2, "EeWrenJob"), "/EeWriteSeq/SpiJobAssignment",
                          "only once in a sequence")

    def test_interruptible_sequence_not_allowed(self):
        self.expect_error(Arxml().set("SpiGeneral", "SpiInterruptibleSeqAllowed", "false"),
                          "/EeWriteSeq/SpiInterruptibleSequence", "not allowed")

    def test_module_clock_out_of_range(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModuleClockHz", 0), "/SpiDriver/SpiLabModuleClockHz", "outside 1 MHz..300 MHz")


if __name__ == "__main__":
    unittest.main()
>>>>>>> REPLACE
```

`tests/test_spi.c`:

```c id=t3-tests-test-spi-c create=tests/test_spi.c
/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench. */
#include "lab_test.h"
#include "spi_test.h"
#include "Spi.h"
#include "Bench_Cfg.h"

#define SBC_DEV SpiConf_SpiExternalDevice_Sbc
#define EE_DEV  SpiConf_SpiExternalDevice_Eeprom

static uint32_t s_sbcJobEnd, s_sbcSeqEnd, s_eeSeqEnd;

/* notifications named in the fixture configuration */
void Test_SpiSbcJobEnd(void) { s_sbcJobEnd++; }
void Test_SpiSbcSeqEnd(void) { s_sbcSeqEnd++; }
void Test_SpiEeSeqEnd(void) { s_eeSeqEnd++; }

static void setup(void)
{
    Lab_Fresh();
    Vmcu_SetSpiBench(&Bench_Config);
    Vmcu_Reset();
    s_sbcJobEnd = s_sbcSeqEnd = s_eeSeqEnd = 0u;
}

static void fixture_fits_the_bench(void)
{
    const Spi_ExternalDeviceConfigType *sbc = &Spi_Config.Devices[SBC_DEV];
    const Spi_ExternalDeviceConfigType *ee = &Spi_Config.Devices[EE_DEV];
    EXPECT_EQ(sbc->CsId, Bench_Config.sbcCs);
    EXPECT_EQ(sbc->Cpol, Bench_Config.sbc.cpol);
    EXPECT_EQ(sbc->Cpha, Bench_Config.sbc.cpha);
    EXPECT_TRUE(sbc->BaudrateHz <= Bench_Config.sbc.sclkMaxHz);
    EXPECT_EQ(ee->CsId, Bench_Config.eepromCs);
    EXPECT_EQ(ee->Cpol, 0u);   /* the EEPROM takes mode 0 or 3 */
    EXPECT_EQ(ee->Cpha, 0u);
    EXPECT_TRUE(ee->BaudrateHz <= Bench_Config.eeprom.sclkMaxHz);
    EXPECT_EQ(Spi_Config.MisoSelect, Bench_Config.mcu.misoSelect);
    EXPECT_EQ(Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame].DataWidth, Bench_Config.sbc.frameBits);
}

static void ib_channels_get_their_own_part_of_the_pool(void)
{
    const Spi_ChannelConfigType *ch = Spi_Config.Channels;
    EXPECT_EQ(ch[SpiConf_SpiChannel_SbcFrame].IbOffset, 0u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeCmd].IbOffset, 1u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeStatus].IbOffset, 4u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeWren].IbOffset, 6u);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeData].BufferType, SPI_EB);
    EXPECT_EQ(ch[SpiConf_SpiChannel_EeWren].DefaultData, 0x06u);   /* WREN is sent from the default data */
}

static void jobs_and_sequences_follow_the_arxml_order(void)
{
    const Spi_JobConfigType *access = &Spi_Config.Jobs[SpiConf_SpiJob_EeAccessJob];
    const Spi_SequenceConfigType *write = &Spi_Config.Sequences[SpiConf_SpiSequence_EeWriteSeq];
    EXPECT_EQ(access->ChannelCount, 2u);
    EXPECT_EQ(access->Channels[0], SpiConf_SpiChannel_EeCmd);
    EXPECT_EQ(access->Channels[1], SpiConf_SpiChannel_EeData);
    EXPECT_EQ(access->Device, EE_DEV);
    EXPECT_EQ(write->JobCount, 2u);
    EXPECT_EQ(write->Jobs[0], SpiConf_SpiJob_EeWrenJob);
    EXPECT_EQ(write->Jobs[1], SpiConf_SpiJob_EeAccessJob);
    EXPECT_TRUE(write->Interruptible);
    EXPECT_TRUE(Spi_Config.Jobs[SpiConf_SpiJob_SbcJob].EndNotification == Test_SpiSbcJobEnd);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
};

const Tlib_Suite Suite_Spi = { "Spi", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/config/aurix/Mcal.arxml` (1 edit):

```xml id=t3-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
=======
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Spi</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Spi</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiLevelDelivered</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiChannelBuffersAllowed</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiInterruptibleSeqAllowed</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiHwStatusApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiCancelApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiDriver</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>1</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModuleClockHz</DEFINITION-REF>
                  <VALUE>100000000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Sbc</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>4.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>LEADING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>QSPI0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>2.5E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>250</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>1000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Eeprom</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>5.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>TRAILING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>QSPI0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>1.0E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcFrame</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>16</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeCmd</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeData</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>EB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>255</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiEbMaxLength</DEFINITION-REF>
                      <VALUE>32</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWren</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiSbcJobEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Sbc</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcFrame</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWrenJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWren</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeAccessJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeCmd</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeData</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatus</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSeqEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiSbcSeqEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSeqEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiEeSeqEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeReadSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatusJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteLockedSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
>>>>>>> REPLACE
```

`tests/config/spc58/Mcal.arxml` (1 edit):

```xml id=t3-tests-config-spc58-mcal-arxml-1 replace=tests/config/spc58/Mcal.arxml
<<<<<<< FIND
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
=======
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Spi</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Spi</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiLevelDelivered</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiChannelBuffersAllowed</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiInterruptibleSeqAllowed</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiHwStatusApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiCancelApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiDriver</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModuleClockHz</DEFINITION-REF>
                  <VALUE>80000000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Sbc</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>4.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>LEADING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>DSPI_0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>2.5E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>250</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>1000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Eeprom</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>5.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>TRAILING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>DSPI_0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>1.0E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcFrame</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>16</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeCmd</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeData</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>EB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>255</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiEbMaxLength</DEFINITION-REF>
                      <VALUE>32</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWren</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiSbcJobEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Sbc</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcFrame</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWrenJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWren</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeAccessJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeCmd</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeData</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatus</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSeqEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiSbcSeqEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSeqEndNotification</DEFINITION-REF>
                      <VALUE>Test_SpiEeSeqEnd</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeReadSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatusJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteLockedSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t3-tests-test-gen-py-1 t3-tests-test-gen-py-2 t3-tests-test-gen-py-3 t3-tests-test-gen-py-4 t3-tests-test-gen-py-5 t3-tests-test-spi-c t3-tests-config-aurix-mcal-arxml-1 t3-tests-config-spc58-mcal-arxml-1
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref`
Expected: `tests\test_spi.c:5:10: fatal error: 'Spi.h' file not found`

- [ ] **Step 3: Add Spi.h, the generator and the learner configuration**

`config/aurix/Mcal.arxml` (rewritten whole: replace the file with this):

```xml id=t3-config-aurix-mcal-arxml create=config/aurix/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab configuration (aurix): door-lock application. Edit me (exercise step 7). -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>300000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM0_CMP0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Spi</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Spi</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiLevelDelivered</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiChannelBuffersAllowed</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiInterruptibleSeqAllowed</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiHwStatusApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiCancelApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiDriver</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModuleClockHz</DEFINITION-REF>
                  <VALUE>100000000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Sbc</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>4.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>LEADING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>QSPI0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>2.5E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>250</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>1000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Eeprom</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>5.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>TRAILING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>QSPI0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>1.0E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcFrame</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>16</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeCmd</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeData</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>EB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>255</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiEbMaxLength</DEFINITION-REF>
                      <VALUE>32</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWren</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Sbc</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcFrame</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWrenJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWren</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeAccessJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeCmd</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeData</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatus</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeReadSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatusJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteLockedSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`config/spc58/Mcal.arxml` (rewritten whole: replace the file with this):

```xml id=t3-config-spc58-mcal-arxml create=config/spc58/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab configuration (spc58): door-lock application. Edit me (exercise step 7). -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>160000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Spi</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Spi</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiLevelDelivered</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiChannelBuffersAllowed</DEFINITION-REF>
                  <VALUE>2</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiInterruptibleSeqAllowed</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiHwStatusApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiGeneral/SpiCancelApi</DEFINITION-REF>
                  <VALUE>true</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>SpiDriver</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabModuleClockHz</DEFINITION-REF>
                  <VALUE>80000000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Sbc</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>4.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>LEADING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>DSPI_0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>2.5E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>250</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>1000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Eeprom</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiBaudrate</DEFINITION-REF>
                      <VALUE>5.0E6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsIdentifier</DEFINITION-REF>
                      <VALUE>CS1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiCsPolarity</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiDataShiftEdge</DEFINITION-REF>
                      <VALUE>TRAILING</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiShiftClockIdleLevel</DEFINITION-REF>
                      <VALUE>LOW</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiEnableCs</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiHwUnit</DEFINITION-REF>
                      <VALUE>DSPI_0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FLOAT-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiTimeClk2Cs</DEFINITION-REF>
                      <VALUE>1.0E-7</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCs2ClkNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiExternalDevice/SpiLabTimeCsIdleNs</DEFINITION-REF>
                      <VALUE>100</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcFrame</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>16</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeCmd</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeData</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>EB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>255</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiEbMaxLength</DEFINITION-REF>
                      <VALUE>32</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWren</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiChannelType</DEFINITION-REF>
                      <VALUE>IB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDataWidth</DEFINITION-REF>
                      <VALUE>8</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiDefaultData</DEFINITION-REF>
                      <VALUE>6</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiIbNBuffers</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiChannel/SpiTransferStart</DEFINITION-REF>
                      <VALUE>MSB</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Sbc</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcFrame</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWrenJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWren</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeAccessJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeCmd</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeData</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusJob</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiJobPriority</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiDeviceAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/Eeprom</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiJob/SpiChannelAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatus</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>SbcSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/SbcJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>true</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeReadSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeStatusSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeStatusJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>EeWriteLockedSeq</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSequenceId</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiInterruptibleSequence</DEFINITION-REF>
                      <VALUE>false</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <REFERENCE-VALUES>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeWrenJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                    <ECUC-REFERENCE-VALUE>
                      <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiJobAssignment</DEFINITION-REF>
                      <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucConfig/Spi/SpiDriver/EeAccessJob</VALUE-REF>
                    </ECUC-REFERENCE-VALUE>
                  </REFERENCE-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`det/Det.c` (4 edits):

```c id=t3-det-det-c-1 replace=det/Det.c
<<<<<<< FIND
typedef struct { uint16 module; uint8 id; const char *name; } NameEntry;

/* module, service and error names from the R4.4 SWS documents (Mcu 101, Gpt 100, Dio 120, Port 124) */
static const NameEntry s_apis[] = {
    { 101u, 0x00u, "Mcu_Init" }, { 101u, 0x02u, "Mcu_InitClock" }, { 101u, 0x03u, "Mcu_DistributePllClock" },
=======
typedef struct { uint16 module; uint8 id; const char *name; } NameEntry;

/* module, service and error names from the R4.4 SWS documents (Spi 83, Mcu 101, Gpt 100, Dio 120, Port 124) */
static const NameEntry s_apis[] = {
    { 101u, 0x00u, "Mcu_Init" }, { 101u, 0x02u, "Mcu_InitClock" }, { 101u, 0x03u, "Mcu_DistributePllClock" },
>>>>>>> REPLACE
```

```c id=t3-det-det-c-2 replace=det/Det.c
<<<<<<< FIND
    { 100u, 0x05u, "Gpt_StartTimer" }, { 100u, 0x06u, "Gpt_StopTimer" }, { 100u, 0x07u, "Gpt_EnableNotification" },
    { 100u, 0x08u, "Gpt_DisableNotification" },
};

=======
    { 100u, 0x05u, "Gpt_StartTimer" }, { 100u, 0x06u, "Gpt_StopTimer" }, { 100u, 0x07u, "Gpt_EnableNotification" },
    { 100u, 0x08u, "Gpt_DisableNotification" },
    { 83u, 0x00u, "Spi_Init" }, { 83u, 0x01u, "Spi_DeInit" }, { 83u, 0x02u, "Spi_WriteIB" }, { 83u, 0x03u, "Spi_AsyncTransmit" },
    { 83u, 0x04u, "Spi_ReadIB" }, { 83u, 0x05u, "Spi_SetupEB" }, { 83u, 0x06u, "Spi_GetStatus" }, { 83u, 0x07u, "Spi_GetJobResult" },
    { 83u, 0x08u, "Spi_GetSequenceResult" }, { 83u, 0x0Au, "Spi_SyncTransmit" }, { 83u, 0x0Bu, "Spi_GetHWUnitStatus" },
    { 83u, 0x0Cu, "Spi_Cancel" }, { 83u, 0x0Du, "Spi_SetAsyncMode" }, { 83u, 0x10u, "Spi_MainFunction_Handling" },
};

>>>>>>> REPLACE
```

```c id=t3-det-det-c-3 replace=det/Det.c
<<<<<<< FIND
    { 100u, 0x0Eu, "GPT_E_INIT_FAILED" }, { 100u, 0x14u, "GPT_E_PARAM_CHANNEL" }, { 100u, 0x15u, "GPT_E_PARAM_VALUE" },
    { 100u, 0x16u, "GPT_E_PARAM_POINTER" },
};

=======
    { 100u, 0x0Eu, "GPT_E_INIT_FAILED" }, { 100u, 0x14u, "GPT_E_PARAM_CHANNEL" }, { 100u, 0x15u, "GPT_E_PARAM_VALUE" },
    { 100u, 0x16u, "GPT_E_PARAM_POINTER" },
    { 83u, 0x0Au, "SPI_E_PARAM_CHANNEL" }, { 83u, 0x0Bu, "SPI_E_PARAM_JOB" }, { 83u, 0x0Cu, "SPI_E_PARAM_SEQ" },
    { 83u, 0x0Du, "SPI_E_PARAM_LENGTH" }, { 83u, 0x0Eu, "SPI_E_PARAM_UNIT" }, { 83u, 0x10u, "SPI_E_PARAM_POINTER" },
    { 83u, 0x1Au, "SPI_E_UNINIT" }, { 83u, 0x2Au, "SPI_E_SEQ_PENDING" }, { 83u, 0x3Au, "SPI_E_SEQ_IN_PROCESS" },
    { 83u, 0x4Au, "SPI_E_ALREADY_INITIALIZED" },
};

>>>>>>> REPLACE
```

```c id=t3-det-det-c-4 replace=det/Det.c
<<<<<<< FIND
{
    switch (module) {
    case 100u: return "Gpt";
    case 101u: return "Mcu";
=======
{
    switch (module) {
    case 83u:  return "Spi";
    case 100u: return "Gpt";
    case 101u: return "Mcu";
>>>>>>> REPLACE
```

`mcal/include/Spi.h`:

```c id=t3-mcal-include-spi-h create=mcal/include/Spi.h
/* Spi.h - AUTOSAR R4.4 SPI handler/driver (lab subset, level 2). Module ID 83. */
#ifndef SPI_H
#define SPI_H

#include "Std_Types.h"

#define SPI_MODULE_ID   83u
#define SPI_INSTANCE_ID 0u

/* service IDs (SWS SPI Handler/Driver, R4.4) */
#define SPI_SID_INIT                   0x00u
#define SPI_SID_DEINIT                 0x01u
#define SPI_SID_WRITE_IB               0x02u
#define SPI_SID_ASYNC_TRANSMIT         0x03u
#define SPI_SID_READ_IB                0x04u
#define SPI_SID_SETUP_EB               0x05u
#define SPI_SID_GET_STATUS             0x06u
#define SPI_SID_GET_JOB_RESULT         0x07u
#define SPI_SID_GET_SEQUENCE_RESULT    0x08u
#define SPI_SID_SYNC_TRANSMIT          0x0Au
#define SPI_SID_GET_HW_UNIT_STATUS     0x0Bu
#define SPI_SID_CANCEL                 0x0Cu
#define SPI_SID_SET_ASYNC_MODE         0x0Du
#define SPI_SID_MAIN_FUNCTION_HANDLING 0x10u

/* development errors */
#define SPI_E_PARAM_CHANNEL       0x0Au
#define SPI_E_PARAM_JOB           0x0Bu
#define SPI_E_PARAM_SEQ           0x0Cu
#define SPI_E_PARAM_LENGTH        0x0Du
#define SPI_E_PARAM_UNIT          0x0Eu
#define SPI_E_PARAM_POINTER       0x10u
#define SPI_E_UNINIT              0x1Au
#define SPI_E_SEQ_PENDING         0x2Au
#define SPI_E_SEQ_IN_PROCESS      0x3Au
#define SPI_E_ALREADY_INITIALIZED 0x4Au

typedef uint8  Spi_ChannelType;
typedef uint16 Spi_JobType;
typedef uint8  Spi_SequenceType;
typedef uint8  Spi_HWUnitType;
typedef uint16 Spi_NumberOfDataType;
/* lab: one buffer element per frame, frames up to 32 bits. The SWS uses uint8 and leaves wider
 * frames to the implementation (real drivers pack them into 2 or 4 bytes). */
typedef uint32 Spi_DataBufferType;
typedef void (*Spi_NotificationType)(void);

typedef enum { SPI_UNINIT = 0, SPI_IDLE = 1, SPI_BUSY = 2 } Spi_StatusType;
typedef enum { SPI_JOB_OK = 0, SPI_JOB_PENDING = 1, SPI_JOB_FAILED = 2, SPI_JOB_QUEUED = 3 } Spi_JobResultType;
typedef enum { SPI_SEQ_OK = 0, SPI_SEQ_PENDING = 1, SPI_SEQ_FAILED = 2, SPI_SEQ_CANCELED = 3 } Spi_SeqResultType;
typedef enum { SPI_POLLING_MODE = 0, SPI_INTERRUPT_MODE = 1 } Spi_AsyncModeType;
typedef enum { SPI_IB = 0, SPI_EB = 1 } Spi_BufferType;

/* SpiExternalDevice: how the unit talks to one chip. The generator turns SpiBaudrate and the
 * CS times into the unit's prescaler fields (HwTiming, HwDelays); the driver adds the frame format. */
typedef struct {
    uint8   CsId;           /* SpiCsIdentifier: chip-select line 0 or 1 */
    boolean CsEnabled;      /* SpiEnableCs: the unit drives the CS line */
    boolean CsActiveHigh;   /* SpiCsPolarity HIGH */
    uint8   Cpol;           /* SpiShiftClockIdleLevel: 1 = SCLK idles high */
    uint8   Cpha;           /* SpiDataShiftEdge: LEADING = shift on the leading edge, sample on the trailing (CPHA 1) */
    uint32  BaudrateHz;     /* the baud rate the prescalers give (not above SpiBaudrate) */
    uint32  HwTiming;       /* SPC58: CTAR baud and delay fields (PBR BR DBR PCSSCK CSSCK PASC ASC PDT DT)
                               AURIX: ECON baud fields (Q A B C) */
    uint32  HwDelays;       /* AURIX: BACON LEAD TRAIL IDLE fields; SPC58: 0 (the delays are in CTAR) */
} Spi_ExternalDeviceConfigType;

typedef struct {
    Spi_BufferType       BufferType;    /* SpiChannelType IB or EB */
    uint8                DataWidth;     /* SpiDataWidth: bits per frame, 2..32 */
    boolean              LsbFirst;      /* SpiTransferStart LSB */
    Spi_DataBufferType   DefaultData;   /* SpiDefaultData: sent when there is no TX data */
    Spi_NumberOfDataType Length;        /* IB: SpiIbNBuffers; EB: SpiEbMaxLength */
    uint16               IbOffset;      /* IB: first element of the channel's buffers in the driver's IB pool */
} Spi_ChannelConfigType;

typedef struct {
    uint8                  Priority;       /* SpiJobPriority 0 (lowest) .. 3 */
    uint8                  Device;         /* index in the external device table */
    const Spi_ChannelType *Channels;       /* SpiChannelAssignment, in transmission order */
    uint8                  ChannelCount;
    Spi_NotificationType   EndNotification;   /* NULL_PTR if none */
} Spi_JobConfigType;

typedef struct {
    boolean              Interruptible;   /* SpiInterruptibleSequence */
    const Spi_JobType   *Jobs;            /* SpiJobAssignment, in order */
    uint8                JobCount;
    Spi_NotificationType EndNotification;   /* NULL_PTR if none */
} Spi_SequenceConfigType;

typedef struct {
    const Spi_ChannelConfigType        *Channels;
    Spi_ChannelType                     ChannelCount;
    const Spi_JobConfigType            *Jobs;
    Spi_JobType                         JobCount;
    const Spi_SequenceConfigType       *Sequences;
    Spi_SequenceType                    SequenceCount;
    const Spi_ExternalDeviceConfigType *Devices;
    uint8                               DeviceCount;
    uint8                               MisoSelect;   /* lab SpiLabMisoSelect: SPC58 IMCR SSS / AURIX PISEL.MRIS */
    uint8                               TimeQuantum;  /* AURIX GLOBALCON.TQ (shared by all devices); SPC58: 0 */
} Spi_ConfigType;

#define SPI_LAB_IB_POOL 64u   /* IB buffer elements of all channels together */

#include "Spi_Cfg.h"   /* generated: SpiConf_<Container>_<Name> symbols and Spi_Config */

void           Spi_Init(const Spi_ConfigType *ConfigPtr);
Std_ReturnType Spi_DeInit(void);
Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr);
Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer);
Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length);
Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence);
Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence);
Spi_StatusType    Spi_GetStatus(void);
Spi_JobResultType Spi_GetJobResult(Spi_JobType Job);
Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence);
Spi_StatusType    Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit);
void              Spi_Cancel(Spi_SequenceType Sequence);
Std_ReturnType    Spi_SetAsyncMode(Spi_AsyncModeType Mode);
void              Spi_MainFunction_Handling(void);

void Spi_Lab_Reset(void);

#endif /* SPI_H */
```

`tools/build.py` (1 edit):

```python id=t3-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND


SUITE_ORDER = ["vmcu", "spi_wire", "dev_eeprom", "dev_sbc", "dspi", "qspi", "port", "dio", "mcu", "gpt", "app"]   # exercise-step order; other files follow


=======


SUITE_ORDER = ["vmcu", "spi_wire", "dev_eeprom", "dev_sbc", "dspi", "qspi", "port", "dio", "mcu", "gpt", "app", "spi"]   # exercise-step order; other files follow


>>>>>>> REPLACE
```

`tools/gen_config.py` (7 edits):

```python id=t3-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND
#!/usr/bin/env python3
"""gen_config.py - EcuC ARXML (Mcu, Port, Dio, Gpt) + board.json -> C configuration files.

Usage:
=======
#!/usr/bin/env python3
"""gen_config.py - EcuC ARXML (Mcu, Port, Dio, Gpt, Spi) + board.json -> C configuration files.

Usage:
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-2 replace=tools/gen_config.py
<<<<<<< FIND
}
TOLERANCE = 0.005   # PLL target frequency must be reached within +/- 0.5 %


=======
}
TOLERANCE = 0.005   # PLL target frequency must be reached within +/- 0.5 %
SPI_IB_POOL = 64    # IB buffer elements in the driver (SPI_LAB_IB_POOL in Spi.h)
DSPI_PBR = [2, 3, 5, 7]
DSPI_BR = [2, 4, 6, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768]
DSPI_PRE = [1, 3, 5, 7]   # PCSSCK, PASC, PDT; the scaler is 2^(n+1)


>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-3 replace=tools/gen_config.py
<<<<<<< FIND
        self.path = path
        self.params = {}               # parameter name -> list of string values
        self.subs = []

=======
        self.path = path
        self.params = {}               # parameter name -> list of string values
        self.refs = {}                 # reference name -> list of target paths
        self.subs = []

>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-4 replace=tools/gen_config.py
<<<<<<< FIND
            v = child(p, "VALUE")
            c.params.setdefault(pname, []).append("" if v is None or v.text is None else v.text.strip())
    subs = child(el, "SUB-CONTAINERS")
    if subs is not None:
=======
            v = child(p, "VALUE")
            c.params.setdefault(pname, []).append("" if v is None or v.text is None else v.text.strip())
    rv = child(el, "REFERENCE-VALUES")
    if rv is not None:
        for r in rv:
            rname = child(r, "DEFINITION-REF").text.strip().split("/")[-1]
            v = child(r, "VALUE-REF")
            c.refs.setdefault(rname, []).append("" if v is None or v.text is None else v.text.strip())
    subs = child(el, "SUB-CONTAINERS")
    if subs is not None:
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-5 replace=tools/gen_config.py
<<<<<<< FIND
        self.files["Gpt_PBcfg.c"] = c

    # ---------------------------------------------------------------- board
    def gen_board(self):
=======
        self.files["Gpt_PBcfg.c"] = c

    # ---------------------------------------------------------------- Spi
    def need_float(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        try:
            return float(v)
        except ValueError:
            self.error(c.path + "/" + param, "%s must be a number, got '%s'" % (param, v))
            return None

    def need_bool(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        if v.lower() not in ("true", "false", "1", "0"):
            self.error(c.path + "/" + param, "%s must be true or false, got '%s'" % (param, v))
            return None
        return v.lower() in ("true", "1")

    def need_choice(self, c, param, choices):
        v = self.need(c, param)
        if v is not None and v not in choices:
            self.error(c.path + "/" + param, "%s must be %s, got '%s'" % (param, " or ".join(choices), v))
            return None
        return v

    def need_refs(self, c, param, targets, what):
        """Indices (into targets, a name -> index dict) of the containers c refers to with param, in order."""
        refs = c.refs.get(param, [])
        if not refs:
            self.error(c.path + "/" + param, "missing reference %s" % param)
            return None
        out = []
        for r in refs:
            name = r.split("/")[-1]
            if name not in targets:
                self.error(c.path + "/" + param, "refers to %s, which is not a %s" % (r, what))
                return None
            out.append(targets[name])
        return out

    def spi_ids(self, items, param, what):
        """Containers sorted by their id parameter; ids must be 0..n-1 without gaps. Returns name -> id."""
        items.sort(key=lambda it: it["id"])
        names = {}
        for i, it in enumerate(items):
            if it["id"] != i:
                self.error(it["path"] + "/" + param, "%s values must be 0..%d without gaps (they index the table)" % (param, len(items) - 1))
            names[it["name"]] = it["id"]
        return names

    def gen_spi(self, mod):
        general = walk(mod, "SpiGeneral")
        driver = walk(mod, "SpiDriver")
        if len(general) != 1 or len(driver) != 1:
            self.error(mod.path, "Spi needs exactly one SpiGeneral and one SpiDriver container")
            return
        g, drv = general[0], driver[0]
        level = self.need_int(g, "SpiLevelDelivered")
        if level is not None and level != 2:
            self.error(g.path + "/SpiLevelDelivered", "the lab driver is level 2 (synchronous and asynchronous), got %d" % level)
        buffers = self.need_int(g, "SpiChannelBuffersAllowed")
        if buffers is not None and buffers not in (0, 1, 2):
            self.error(g.path + "/SpiChannelBuffersAllowed", "must be 0 (IB), 1 (EB) or 2 (both), got %d" % buffers)
        inter_ok = self.need_bool(g, "SpiInterruptibleSeqAllowed")
        hw_api = self.need_bool(g, "SpiHwStatusApi")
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

        devices = []
        for c in drv.children("SpiExternalDevice"):
            d = {"name": c.name, "path": c.path}
            baud = self.need_float(c, "SpiBaudrate")
            cs = self.need_choice(c, "SpiCsIdentifier", ["CS0", "CS1"])
            pol = self.need_choice(c, "SpiCsPolarity", ["LOW", "HIGH"])
            edge = self.need_choice(c, "SpiDataShiftEdge", ["LEADING", "TRAILING"])
            idle = self.need_choice(c, "SpiShiftClockIdleLevel", ["LOW", "HIGH"])
            en = self.need_bool(c, "SpiEnableCs")
            unit = self.need(c, "SpiHwUnit")
            trail = self.need_float(c, "SpiTimeClk2Cs")
            lead = self.need_int(c, "SpiLabTimeCs2ClkNs")
            gap = self.need_int(c, "SpiLabTimeCsIdleNs")
            if None in (baud, cs, pol, edge, idle, en, unit, trail, lead, gap):
                continue
            if unit != unit_name:
                self.error(c.path + "/SpiHwUnit", "'%s' is not the SPI unit of this %s (%s)" % (unit, self.flavor, unit_name))
                continue
            d.update(cs=int(cs[2]), en=en, high=pol == "HIGH", cpol=1 if idle == "HIGH" else 0, cpha=1 if edge == "LEADING" else 0,
                     baud=baud, lead=lead, trail=int(round(trail * 1e9)), idle=gap)
            if self.spi_timing(d):
                devices.append(d)
        dev_index = {d["name"]: i for i, d in enumerate(devices)}

        channels = []
        for c in drv.children("SpiChannel"):
            cid = self.need_int(c, "SpiChannelId")
            kind = self.need_choice(c, "SpiChannelType", ["IB", "EB"])
            width = self.need_int(c, "SpiDataWidth")
            dflt = self.need_int(c, "SpiDefaultData")
            start = self.need_choice(c, "SpiTransferStart", ["MSB", "LSB"])
            if None in (cid, kind, width, dflt, start):
                continue
            length = self.need_int(c, "SpiIbNBuffers" if kind == "IB" else "SpiEbMaxLength")
            if length is None:
                continue
            ok = True
            if self.flavor == "aurix" and not 2 <= width <= 32:
                self.error(c.path + "/SpiDataWidth", "QSPI frames are 2..32 bits, got %d" % width)
                ok = False
            if self.flavor == "spc58" and not (4 <= width <= 16 or 20 <= width <= 32):
                self.error(c.path + "/SpiDataWidth", "DSPI frames are 4..16 bits; wider data is sent as two frames, "
                           "so 20..32 bits also work; got %d" % width)
                ok = False
            if not 0 <= dflt < (1 << max(width, 1)):
                self.error(c.path + "/SpiDefaultData", "0x%X does not fit %d bits" % (dflt, width))
                ok = False
            if not 1 <= length <= SPI_IB_POOL:
                self.error(c.path + ("/SpiIbNBuffers" if kind == "IB" else "/SpiEbMaxLength"), "%d is outside 1..%d" % (length, SPI_IB_POOL))
                ok = False
            if (kind == "IB" and buffers == 1) or (kind == "EB" and buffers == 0):
                self.error(c.path + "/SpiChannelType", "%s channels are not allowed by SpiChannelBuffersAllowed = %d" % (kind, buffers))
                ok = False
            if ok:
                channels.append({"name": c.name, "path": c.path, "id": cid, "eb": kind == "EB", "width": width, "dflt": dflt,
                                 "lsb": start == "LSB", "len": length})
        ch_names = self.spi_ids(channels, "SpiChannelId", "channel")
        off = 0
        for ch in channels:
            ch["off"] = off if not ch["eb"] else 0
            if not ch["eb"]:
                off += ch["len"]
        if off > SPI_IB_POOL:
            self.error(drv.path, "the IB channels need %d buffer elements together; the driver has %d" % (off, SPI_IB_POOL))

        jobs = []
        for c in drv.children("SpiJob"):
            jid = self.need_int(c, "SpiJobId")
            prio = self.need_int(c, "SpiJobPriority")
            dev = self.need_refs(c, "SpiDeviceAssignment", dev_index, "SpiExternalDevice")
            chans = self.need_refs(c, "SpiChannelAssignment", ch_names, "SpiChannel")
            if None in (jid, prio, dev, chans):
                continue
            if not 0 <= prio <= 3:
                self.error(c.path + "/SpiJobPriority", "%d is outside 0..3" % prio)
                continue
            notif = c.value("SpiJobEndNotification") if c.has("SpiJobEndNotification") else None
            if notif == "":
                self.error(c.path + "/SpiJobEndNotification", "notification is configured but has no function name")
                continue
            jobs.append({"name": c.name, "path": c.path, "id": jid, "prio": prio, "dev": dev[0], "chans": chans, "notif": notif})
        job_names = self.spi_ids(jobs, "SpiJobId", "job")

        seqs = []
        for c in drv.children("SpiSequence"):
            sid = self.need_int(c, "SpiSequenceId")
            inter = self.need_bool(c, "SpiInterruptibleSequence")
            js = self.need_refs(c, "SpiJobAssignment", job_names, "SpiJob")
            if None in (sid, inter, js):
                continue
            if inter and inter_ok is False:
                self.error(c.path + "/SpiInterruptibleSequence", "interruptible sequences are not allowed by SpiInterruptibleSeqAllowed")
                continue
            if len(set(js)) != len(js):
                self.error(c.path + "/SpiJobAssignment", "a job may appear only once in a sequence")
                continue
            notif = c.value("SpiSeqEndNotification") if c.has("SpiSeqEndNotification") else None
            if notif == "":
                self.error(c.path + "/SpiSeqEndNotification", "notification is configured but has no function name")
                continue
            seqs.append({"name": c.name, "path": c.path, "id": sid, "inter": inter, "jobs": js, "notif": notif})
        self.spi_ids(seqs, "SpiSequenceId", "sequence")
        if not (devices and channels and jobs and seqs):
            if not self.errors:
                self.error(drv.path, "Spi needs at least one SpiExternalDevice, SpiChannel, SpiJob and SpiSequence")
            return
        self.write_spi(devices, channels, jobs, seqs, miso, level, buffers, inter_ok, hw_api, cancel_api)

    def spi_timing(self, d):
        """Prescaler fields for the device's baud rate and CS times, as a configuration tool computes them:
        the highest SCLK not above SpiBaudrate, then the shortest CS times not below the requested ones."""
        f = self.spi_clock_hz
        if self.flavor == "spc58":
            best = None
            for dbr in (0, 1):
                for pi, pbr in enumerate(DSPI_PBR):
                    for bi, br in enumerate(DSPI_BR):
                        hz = f * (1 + dbr) / (pbr * br)
                        if hz <= d["baud"] * (1 + 1e-9) and (best is None or hz > best[0]):
                            best = (hz, dbr, pi, bi)
            if best is None or best[0] < d["baud"] * 0.5:
                self.error(d["path"] + "/SpiBaudrate", "%.0f Hz cannot be reached from fPER %d Hz within 50 %% (nearest below: %s)" % (
                    d["baud"], f, "none" if best is None else "%.0f Hz" % best[0]))
                return False
            hz, dbr, pi, bi = best
            fields, notes = [], []
            for key, ps, ss in (("lead", 22, 12), ("trail", 20, 8), ("idle", 18, 4)):
                need = -(-d[key] * f // 1000000000)   # module clocks, rounded up
                pick = min(((p * (2 << s), i, s) for i, p in enumerate(DSPI_PRE) for s in range(16) if p * (2 << s) >= need),
                           default=None)
                if pick is None:
                    self.error(d["path"], "%s time %d ns is longer than the DSPI can delay" % (key, d[key]))
                    return False
                fields.append((pick[1] << ps) | (pick[2] << ss))
                notes.append("%s %d ns" % (key, round(pick[0] * 1e9 / f)))
            d["timing"] = (dbr << 31) | (pi << 16) | (bi << 0) | fields[0] | fields[1] | fields[2]
            d["delays"] = 0
        else:
            best = None
            for q in range(64):
                for s in range(1, 11):
                    hz = f / ((q + 1) * s)
                    if hz > d["baud"] * (1 + 1e-9):
                        continue
                    unit_ns = (q + 1) * 1e9 / f
                    # module clocks each time needs (rounded up), then whole units of (Q + 1) clocks, at least 1
                    units = [max(1, -(-(-(-d[k] * f // 1000000000)) // (q + 1))) for k in ("lead", "trail", "idle")]
                    if max(units) > 8:
                        continue
                    key = (hz, -sum(units) * unit_ns)
                    if best is None or key > best[0]:
                        best = (key, q, s, units)
            if best is None or best[0][0] < d["baud"] * 0.5:
                self.error(d["path"] + "/SpiBaudrate", "%.0f Hz with these CS times cannot be reached from fQSPI %d Hz "
                           "(the CS times share the time unit (Q+1) with the baud rate and may be at most 8 units)" % (d["baud"], f))
                return False
            (hz, _), q, s, units = best
            a = min(s - 1, 3)
            b = min(s - 1 - a, 3)
            c = s - 1 - a - b
            d["timing"] = (q << 0) | (a << 6) | (b << 8) | (c << 10)
            d["delays"] = ((units[0] - 1) << 10) | ((units[1] - 1) << 16) | ((units[2] - 1) << 4)
            notes = ["%s %d ns" % (k, round(u * (q + 1) * 1e9 / f)) for k, u in zip(("lead", "trail", "idle"), units)]
        d["hz"] = int(round(hz))
        d["note"] = "%d Hz (asked %.0f), %s" % (d["hz"], d["baud"], ", ".join(notes))
        return True

    def write_spi(self, devices, channels, jobs, seqs, miso, level, buffers, inter_ok, hw_api, cancel_api):
        onoff = lambda b: "STD_ON" if b else "STD_OFF"
        h = self.header("Spi_Cfg.h") + "#ifndef SPI_CFG_H\n#define SPI_CFG_H\n\n"
        h += "#define SPI_LEVEL_DELIVERED           %du\n" % level
        h += "#define SPI_CHANNEL_BUFFERS_ALLOWED   %du\n" % buffers
        h += "#define SPI_INTERRUPTIBLE_SEQ_ALLOWED %s\n" % onoff(inter_ok)
        h += "#define SPI_HW_STATUS_API             %s\n" % onoff(hw_api)
        h += "#define SPI_CANCEL_API                %s\n\n" % onoff(cancel_api)
        for i, d in enumerate(devices):
            h += "#define SpiConf_SpiExternalDevice_%s %du   /* CS%d */\n" % (d["name"], i, d["cs"])
        for ch in channels:
            h += "#define SpiConf_SpiChannel_%s ((Spi_ChannelType)%du)\n" % (ch["name"], ch["id"])
        for j in jobs:
            h += "#define SpiConf_SpiJob_%s ((Spi_JobType)%du)\n" % (j["name"], j["id"])
        for s in seqs:
            h += "#define SpiConf_SpiSequence_%s ((Spi_SequenceType)%du)\n" % (s["name"], s["id"])
        h += "\n"
        for n in sorted({x["notif"] for x in jobs + seqs if x["notif"]}):
            h += "void %s(void);\n" % n
        h += "\nextern const Spi_ConfigType Spi_Config;\n\n#endif\n"
        c = self.header("Spi_PBcfg.c") + '#include "Spi.h"\n\n'
        reg = "CTAR" if self.flavor == "spc58" else "ECON"
        c += "/* CsId, CsEnabled, CsActiveHigh, Cpol, Cpha, BaudrateHz, HwTiming (%s fields), HwDelays%s */\n" % (
            reg, "" if self.flavor == "spc58" else " (BACON fields)")
        c += "static const Spi_ExternalDeviceConfigType Spi_Devices[] = {\n"
        for d in devices:
            c += "    { %du, %s, %s, %du, %du, %du, 0x%08Xu, 0x%08Xu },   /* %s: %s */\n" % (
                d["cs"], "TRUE" if d["en"] else "FALSE", "TRUE" if d["high"] else "FALSE", d["cpol"], d["cpha"], d["hz"],
                d["timing"], d["delays"], d["name"], d["note"])
        c += "};\n\n/* BufferType, DataWidth, LsbFirst, DefaultData, Length, IbOffset */\n"
        c += "static const Spi_ChannelConfigType Spi_Channels[] = {\n"
        for ch in channels:
            c += "    { %s, %du, %s, 0x%Xu, %du, %du },   /* %s */\n" % (
                "SPI_EB" if ch["eb"] else "SPI_IB", ch["width"], "TRUE" if ch["lsb"] else "FALSE", ch["dflt"], ch["len"],
                ch["off"], ch["name"])
        c += "};\n\n"
        for j in jobs:
            c += "static const Spi_ChannelType Spi_JobChannels_%s[] = { %s };\n" % (j["name"], ", ".join("%du" % x for x in j["chans"]))
        c += "\n/* Priority, Device, Channels, ChannelCount, EndNotification */\nstatic const Spi_JobConfigType Spi_Jobs[] = {\n"
        for j in jobs:
            c += "    { %du, %du, Spi_JobChannels_%s, %du, %s },   /* %s */\n" % (
                j["prio"], j["dev"], j["name"], len(j["chans"]), j["notif"] or "NULL_PTR", j["name"])
        c += "};\n\n"
        for s in seqs:
            c += "static const Spi_JobType Spi_SeqJobs_%s[] = { %s };\n" % (s["name"], ", ".join("%du" % x for x in s["jobs"]))
        c += "\n/* Interruptible, Jobs, JobCount, EndNotification */\nstatic const Spi_SequenceConfigType Spi_Sequences[] = {\n"
        for s in seqs:
            c += "    { %s, Spi_SeqJobs_%s, %du, %s },   /* %s */\n" % (
                "TRUE" if s["inter"] else "FALSE", s["name"], len(s["jobs"]), s["notif"] or "NULL_PTR", s["name"])
        c += "};\n\nconst Spi_ConfigType Spi_Config = {\n"
        c += "    Spi_Channels, %du, Spi_Jobs, %du, Spi_Sequences, %du, Spi_Devices, %du,\n" % (
            len(channels), len(jobs), len(seqs), len(devices))
        c += "    %du,   /* SpiLabMisoSelect */\n    0u,    /* %s */\n};\n" % (
            miso, "GLOBALCON.TQ" if self.flavor == "aurix" else "unused on SPC58")
        self.files["Spi_Cfg.h"] = h
        self.files["Spi_PBcfg.c"] = c

    # ---------------------------------------------------------------- board
    def gen_board(self):
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-6 replace=tools/gen_config.py
<<<<<<< FIND
            return
        self.mcu, self.port_pins = [], {}
        for name in ("Mcu", "Port", "Dio", "Gpt"):
            if name not in modules:
                self.error(self.arxml, "no ECUC-MODULE-CONFIGURATION-VALUES with SHORT-NAME %s" % name)
=======
            return
        self.mcu, self.port_pins = [], {}
        for name in ("Mcu", "Port", "Dio", "Gpt", "Spi"):
            if name not in modules:
                self.error(self.arxml, "no ECUC-MODULE-CONFIGURATION-VALUES with SHORT-NAME %s" % name)
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-7 replace=tools/gen_config.py
<<<<<<< FIND
        self.gen_dio(modules["Dio"])
        self.gen_gpt(modules["Gpt"])
        self.gen_board()
        if self.variant is not None:
=======
        self.gen_dio(modules["Dio"])
        self.gen_gpt(modules["Gpt"])
        self.gen_spi(modules["Spi"])
        self.gen_board()
        if self.variant is not None:
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t3-config-aurix-mcal-arxml t3-config-spc58-mcal-arxml t3-det-det-c-1 t3-det-det-c-2 t3-det-det-c-3 t3-det-det-c-4 t3-mcal-include-spi-h t3-tools-build-py-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t3-tools-gen-config-py-1 t3-tools-gen-config-py-2 t3-tools-gen-config-py-3 t3-tools-gen-config-py-4 t3-tools-gen-config-py-5 t3-tools-gen-config-py-6 t3-tools-gen-config-py-7
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 0 · Spi: 3/3 passed`, `Step 7 · Gen: 48/48 passed`, then `RESULT (aurix, reference): 205/205 passed` and `RESULT (spc58, reference): 206/206 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_gen.py tests/test_spi.c tests/config/aurix/Mcal.arxml tests/config/spc58/Mcal.arxml config/aurix/Mcal.arxml config/spc58/Mcal.arxml det/Det.c mcal/include/Spi.h tools/build.py tools/gen_config.py
git commit -m "feat(mcal-lab): add Spi.h and generate the Spi configuration with DSPI and QSPI prescalers" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: Step 8 check: the configuration wires the board

**Files:**
- Modify: `tools/gen_config.py`, `tools/build.py`
- Test: `tests/test_variants.py`, `tests/config/aurix/Mcal.arxml`, `tests/config/spc58/Mcal.arxml` (a `PortContainer_Spi` with the default set's five SPI pins)

**Interfaces:**
- Consumes: `read_arxml`, `walk`, `pin_by_name`, `load_set`, `default_set`.
- Produces: `gen_config.spi_wiring_problems(modules, vs) -> list[str]` (empty when the configuration fits): SCLK, MOSI, CS0, CS1 need a `PortPin` with `PortPinDirection` `PORT_PIN_OUT` and `PortPinInitialMode` `PORT_PIN_MODE_ALT<alt>`; MISO needs `PORT_PIN_IN` and `PORT_PIN_MODE_DIO`; `SpiLabMisoSelect` and `SpiLabModuleClockHz` must equal the MCU variant's. `build.py`: `check_spi_wiring(flavor, variant, ref)`, `run_checks(step, ref, flavor, variant)` with the step 8 check `config_routes_the_spi_pins_of_the_variant` (learner: `config/<flavour>` against `--variant`; `--ref`: the fixture against the default set).

The learner configuration ships without the SPI pins and with `SpiLabMisoSelect` 0, so the learner build fails this check until step 8 is done; that is the exercise.

- [ ] **Step 1: Write the failing tests and the fixture's SPI pins**

`tests/test_variants.py` (2 edits):

```python id=t4-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
#!/usr/bin/env python3
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use. Run:
    python tests/test_variants.py
"""
=======
#!/usr/bin/env python3
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board. Run:
    python tests/test_variants.py
"""
>>>>>>> REPLACE
```

```python id=t4-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND


if __name__ == "__main__":
    unittest.main()
=======


def fixture(flavor):
    return gen_config.read_arxml(os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml"))


def port_pin(modules, name):
    return [c for c in gen_config.walk(modules["Port"], "PortPin") if c.name == name][0]


class SpiWiring(unittest.TestCase):
    def test_fixture_fits_the_default_set(self):
        for fl in ("aurix", "spc58"):
            self.assertEqual(gen_config.spi_wiring_problems(fixture(fl), variants.load_set(variants.default_set(fl))), [])

    def test_other_board_needs_other_pins_select_and_clock(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("SCLK pin P22.3 (PortPinId 355): no PortPin configures it", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabMisoSelect: 1, aurix-2 needs 2", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModuleClockHz: 100000000, aurix-2 needs 80000000", p)

    def test_pin_in_the_wrong_alternate_function(self):
        m = fixture("spc58")
        port_pin(m, "SpiCs1").params["PortPinInitialMode"] = ["PORT_PIN_MODE_ALT1"]
        p = gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,spc58-1"))
        self.assertEqual(len(p), 1)
        self.assertIn("SpiCs1: PortPinInitialMode is PORT_PIN_MODE_ALT1, CS1 pin PB6 (PortPinId 22) needs PORT_PIN_MODE_ALT2", p[0])

    def test_miso_must_be_an_input(self):
        m = fixture("aurix")
        port_pin(m, "SpiMiso").params["PortPinDirection"] = ["PORT_PIN_OUT"]
        p = gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertEqual(len(p), 1)
        self.assertIn("SpiMiso: PortPinDirection is PORT_PIN_OUT, the board needs PORT_PIN_IN", p[0])


if __name__ == "__main__":
    unittest.main()
>>>>>>> REPLACE
```

`tests/config/aurix/Mcal.arxml` (1 edit):

```xml id=t4-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
=======
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Spi</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiSclk</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>243</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiMosi</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>245</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiMiso</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>247</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiCs0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>242</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiCs1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>241</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT3</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
>>>>>>> REPLACE
```

`tests/config/spc58/Mcal.arxml` (1 edit):

```xml id=t4-tests-config-spc58-mcal-arxml-1 replace=tests/config/spc58/Mcal.arxml
<<<<<<< FIND
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
=======
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Spi</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiSclk</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>18</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiMosi</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>19</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiMiso</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>20</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiCs0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>21</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>SpiCs1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>22</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT2</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT2</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t4-tests-test-variants-py-1 t4-tests-test-variants-py-2 t4-tests-config-aurix-mcal-arxml-1 t4-tests-config-spc58-mcal-arxml-1
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_variants.py`
Expected: `FAILED (errors=4)`

- [ ] **Step 3: Add the wiring check**

`tools/build.py` (5 edits):

```python id=t4-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND
--variant SBC,EEPROM,MCU picks the SPI chips and board (devices/*.json) of the app build; the MCU variant
fixes the flavour, so --flavor may be left out. Default: SBC-A,EE-A,<flavor>-1. The tests always use the
default set of their flavour.
Needs clang and Python 3 (standard library only).
"""
=======
--variant SBC,EEPROM,MCU picks the SPI chips and board (devices/*.json) of the app build; the MCU variant
fixes the flavour, so --flavor may be left out. Default: SBC-A,EE-A,<flavor>-1. The tests always use the
default set of their flavour; the step 8 check holds config/<flavor>/Mcal.arxml against --variant
(with --ref: the fixture configuration against the default set).
Needs clang and Python 3 (standard library only).
"""
>>>>>>> REPLACE
```

```python id=t4-tools-build-py-2 replace=tools/build.py
<<<<<<< FIND

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, default_set, load_set  # noqa: E402

=======

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402

>>>>>>> REPLACE
```

```python id=t4-tools-build-py-3 replace=tools/build.py
<<<<<<< FIND


def run_checks(step, ref):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
=======


def check_spi_wiring(flavor, variant, ref):
    """Step 8: the configuration routes the SPI pins of the board and selects its MISO pin."""
    if ref:
        arxml, vs = os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml"), load_set(default_set(flavor))
    else:
        arxml, vs = os.path.join(ROOT, "config", flavor, "Mcal.arxml"), load_set(variant)
    return ["%s (variant set %s): %s" % (rel(arxml), vs["name"], p) for p in spi_wiring_problems(read_arxml(arxml), vs)]


def run_checks(step, ref, flavor, variant):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
>>>>>>> REPLACE
```

```python id=t4-tools-build-py-4 replace=tools/build.py
<<<<<<< FIND
    if step >= 5:
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    passed = 0
    for s, name, problems in checks:
=======
    if step >= 5:
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    if step >= 8:
        checks.append((8, "config_routes_the_spi_pins_of_the_variant", check_spi_wiring(flavor, variant, ref)))
    passed = 0
    for s, name, problems in checks:
>>>>>>> REPLACE
```

```python id=t4-tools-build-py-5 replace=tools/build.py
<<<<<<< FIND
        print("RESULT (%s%s): incomplete, the test program stopped in %s" % (args.flavor, ", reference" if args.ref else "", stuck))
        return 1
    p, t = run_checks(args.step, args.ref)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
=======
        print("RESULT (%s%s): incomplete, the test program stopped in %s" % (args.flavor, ", reference" if args.ref else "", stuck))
        return 1
    p, t = run_checks(args.step, args.ref, args.flavor, args.variant)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
>>>>>>> REPLACE
```

`tools/gen_config.py` (1 edit):

```python id=t4-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND
        found.extend(walk(s, definition))
    return found


=======
        found.extend(walk(s, definition))
    return found


# ----------------------------------------------------------------------------- SPI wiring (exercise step 8)
SPI_OUTPUTS = ("sclk", "mosi", "cs0", "cs1")


def spi_wiring_problems(modules, vs):
    """The configuration against the board of a variant set: every SPI output pin in its alternate
    function, MISO an input, SpiLabMisoSelect and SpiLabModuleClockHz as the MCU variant needs.
    Returns a list of problems (empty if the configuration fits)."""
    mcu = vs["mcu"]
    fl, pins = mcu["flavor"], mcu["pins"]
    problems = []
    port_pins = {}
    if "Port" in modules:
        for c in walk(modules["Port"], "PortPin"):
            if c.has("PortPinId"):
                port_pins[int(c.value("PortPinId"))] = c

    def first(c, param):
        return c.values(param)[0] if c.values(param) else "(not set)"

    for sig in SPI_OUTPUTS + ("miso",):
        name = pins[sig]["pin"]
        pid = pin_by_name(fl, name)
        what = "%s pin %s (PortPinId %d)" % (sig.upper(), name, pid)
        c = port_pins.get(pid)
        if c is None:
            problems.append("%s: no PortPin configures it" % what)
            continue
        if sig == "miso":
            want_dir, want_mode = "PORT_PIN_IN", "PORT_PIN_MODE_DIO"
        else:
            want_dir, want_mode = "PORT_PIN_OUT", "PORT_PIN_MODE_ALT%d" % pins[sig]["alt"]
        if first(c, "PortPinDirection") != want_dir:
            problems.append("%s: PortPinDirection is %s, the board needs %s" % (c.path, first(c, "PortPinDirection"), want_dir))
        if first(c, "PortPinInitialMode") != want_mode:
            problems.append("%s: PortPinInitialMode is %s, %s needs %s" % (c.path, first(c, "PortPinInitialMode"), what, want_mode))
    drivers = walk(modules["Spi"], "SpiDriver") if "Spi" in modules else []
    if not drivers:
        problems.append("Spi/SpiDriver: missing")
        return problems
    drv = drivers[0]
    for param, want in (("SpiLabMisoSelect", pins["miso"]["select"]), ("SpiLabModuleClockHz", mcu["spiClockHz"])):
        got = first(drv, param)
        if got != str(want):
            problems.append("%s/%s: %s, %s needs %d" % (drv.path, param, got, mcu["name"], want))
    return problems


>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t4-tools-build-py-1 t4-tools-build-py-2 t4-tools-build-py-3 t4-tools-build-py-4 t4-tools-build-py-5 t4-tools-gen-config-py-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `PASS  [8] Src   config_routes_the_spi_pins_of_the_variant`, `Step 0 · Variants: 23/23 passed`, then `RESULT (aurix, reference): 210/210 passed` and `RESULT (spc58, reference): 211/211 passed`.

Run: `python tools/build.py test --flavor aurix --step 8`
Expected: `FAIL  [8] Src   config_routes_the_spi_pins_of_the_variant: config/aurix/Mcal.arxml (variant set SBC-A,EE-A,aurix-1): SCLK pin P15.3 (PortPinId 243): no PortPin configures it` followed by the other four pins and `SpiLabMisoSelect: 0, aurix-1 needs 1` (the path separator is `\` on Windows).

- [ ] **Step 5: Commit**

```bash
git add tests/test_variants.py tests/config/aurix/Mcal.arxml tests/config/spc58/Mcal.arxml tools/build.py tools/gen_config.py
git commit -m "feat(mcal-lab): check that the configuration wires the SPI pins, MISO select and clock of the board (step 8)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 5: Spi_Init, Spi_DeInit and the skeletons (step 9)

**Files:**
- Create: `mcal/reference/Spi.c`, `mcal/reference/aurix/Spi_Hw.c`, `mcal/reference/spc58/Spi_Hw.c`, `mcal/src/Spi.c`, `mcal/src/aurix/Spi_Hw.c`, `mcal/src/spc58/Spi_Hw.c`
- Modify: `mcal/include/Mcal_Hw.h`
- Test: `tests/test_spi.c`, `tests/lab_test.h` (`Lab_Fresh` resets Spi), `tests/test_main.c` (steps up to 12)

**Interfaces:**
- Consumes: `Spi.h`, `Spi_Config`, `Bench_Config` (Task 3); `QSPI0`/`DSPI_0`/`SIUL2` registers (M1a).
- Produces: `Mcal_Hw.h`: `void Spi_Hw_Init(const Spi_ConfigType *cfg)`, `void Spi_Hw_DeInit(void)`, `void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch, Spi_DataBufferType data, boolean last)` (`last`: CS rises after this frame), `boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)`. Reference `Spi.c` with `report`, `check_init`, `check_channel`, `s_cfg`, `s_mode`, `s_jobResult[16]`, `s_seqResult[16]`; the transmit APIs are stubs that Tasks 6 and 7 fill in.

Unit set-up. AURIX: `PISEL` = MisoSelect; per device `ECON[CsId]` = HwTiming | `CPH` if Cpha = 0 | `CPOL` if Cpol = 1; `SSOC` = `OEN(cs)` per device with `CsEnabled`, `AOL(cs)` if active high; then `GLOBALCON` = `EN` | TQ. DeInit writes 0 to `GLOBALCON`, `SSOC`, `PISEL`. SPC58: `SIUL2_IMCR[SIUL2_IMCR_DSPI0_SIN]` = MisoSelect; `MCR` = `MSTR | CLR_TXF | CLR_RXF` | `PCSIS(cs)` per active-low device (MDIS and HALT 0). DeInit: `MCR` = `DSPI_MCR_RESET`, IMCR 0.

The skeletons compile and fail every Spi case of steps 9–12; their TODOs name the step, the checks and the registers.

- [ ] **Step 1: Write the failing tests**

`tests/test_spi.c` (2 edits):

```c id=t5-tests-test-spi-c-1 replace=tests/test_spi.c
<<<<<<< FIND
/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench. */
#include "lab_test.h"
#include "spi_test.h"
=======
/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers. */
#include "lab_test.h"
#include "spi_test.h"
>>>>>>> REPLACE
```

```c id=t5-tests-test-spi-c-2 replace=tests/test_spi.c
<<<<<<< FIND
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
};

=======
}

/* ---------------------------------------------------------------- step 9: Spi_Init and Spi_DeInit */
static void init_checks_its_pointer_and_runs_once(void)
{
    Spi_Init(NULL_PTR);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_INIT, SPI_E_PARAM_POINTER);
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    Spi_Init(&Spi_Config);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED);
}

static void calls_before_init_report_uninit(void)
{
    Spi_DataBufferType d[3] = { 0u, 0u, 0u };
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);   /* GetStatus is the one call allowed before init */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_UNINIT);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_UNINIT);
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_DEINIT, SPI_E_UNINIT);
}

static void results_start_ok_and_polling_is_the_only_async_mode(void)
{
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_OK);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_INTERRUPT_MODE), E_NOT_OK);   /* lab: arrives with milestone 3 */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetHWUnitStatus(1u), SPI_UNINIT);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob + 1u), SPI_JOB_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_JOB_RESULT, SPI_E_PARAM_JOB);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteLockedSeq + 1u), SPI_SEQ_FAILED);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_GET_SEQUENCE_RESULT, SPI_E_PARAM_SEQ);
}

static void init_sets_up_the_unit(void)
{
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
    EXPECT_TRUE((VMCU_READ32(DSPI_0->MCR) & DSPI_MCR_MSTR) != 0u);
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & (DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u)), DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u));
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & (DSPI_MCR_HALT | DSPI_MCR_MDIS), 0u);
#endif
}

static void deinit_returns_the_unit_to_reset(void)
{
    Spi_Init(&Spi_Config);
    EXPECT_EQ(Spi_DeInit(), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_UNINIT);
#if defined(VMCU_AURIX)
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->PISEL), 0u);
#else
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_RESET);
    EXPECT_EQ(VMCU_READ32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN]), 0u);
#endif
    Spi_Init(&Spi_Config);   /* and it can start again */
    EXPECT_NO_DET();
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
    TLIB_CASE(0, ib_channels_get_their_own_part_of_the_pool),
    TLIB_CASE(0, jobs_and_sequences_follow_the_arxml_order),
    TLIB_CASE(9, init_checks_its_pointer_and_runs_once),
    TLIB_CASE(9, calls_before_init_report_uninit),
    TLIB_CASE(9, results_start_ok_and_polling_is_the_only_async_mode),
    TLIB_CASE(9, init_sets_up_the_unit),
    TLIB_CASE(9, deinit_returns_the_unit_to_reset),
};

>>>>>>> REPLACE
```

`tests/lab_test.h` (2 edits):

```c id=t5-tests-lab-test-h-1 replace=tests/lab_test.h
<<<<<<< FIND
#include "Mcu.h"
#include "Gpt.h"

/* fixture board wired, registers at reset, every driver uninitialised */
=======
#include "Mcu.h"
#include "Gpt.h"
#include "Spi.h"

/* fixture board wired, registers at reset, every driver uninitialised */
>>>>>>> REPLACE
```

```c id=t5-tests-lab-test-h-2 replace=tests/lab_test.h
<<<<<<< FIND
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
}

=======
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
    Spi_Lab_Reset();
}

>>>>>>> REPLACE
```

`tests/test_main.c` (1 edit):

```c id=t5-tests-test-main-c-1 replace=tests/test_main.c
<<<<<<< FIND
        int step;
        if (only != NULL && strcmp(only, su->name) != 0) continue;
        for (step = 0; step <= maxStep && step < 10; step++) {
            unsigned run = 0u, ok = 0u;
            for (c = 0u; c < su->count; c++) {
=======
        int step;
        if (only != NULL && strcmp(only, su->name) != 0) continue;
        for (step = 0; step <= maxStep && step < 13; step++) {
            unsigned run = 0u, ok = 0u;
            for (c = 0u; c < su->count; c++) {
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t5-tests-test-spi-c-1 t5-tests-test-spi-c-2 t5-tests-lab-test-h-1 t5-tests-lab-test-h-2 t5-tests-test-main-c-1
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref`
Expected: the link stops with `test_port-f232e2.o : error LNK2019: unresolved external symbol Spi_Lab_Reset referenced in function init_configures_every_pad` (and the other Spi symbols): there is no Spi.c yet

- [ ] **Step 3: Add the Hw functions, the reference init and the skeletons**

`mcal/include/Mcal_Hw.h` (2 edits):

```c id=t5-mcal-include-mcal-hw-h-1 replace=mcal/include/Mcal_Hw.h
<<<<<<< FIND
#include "Mcu.h"
#include "Gpt.h"

/* ---- Port ---- */
=======
#include "Mcu.h"
#include "Gpt.h"
#include "Spi.h"

/* ---- Port ---- */
>>>>>>> REPLACE
```

```c id=t5-mcal-include-mcal-hw-h-2 replace=mcal/include/Mcal_Hw.h
<<<<<<< FIND
void          Gpt_Lab_Isr(uint8 hwChannel);   /* generic part, called by the Hw part's ISRs */

#endif /* MCAL_HW_H */
=======
void          Gpt_Lab_Isr(uint8 hwChannel);   /* generic part, called by the Hw part's ISRs */

/* ---- Spi ---- */
void    Spi_Hw_Init(const Spi_ConfigType *cfg);   /* unit on as master, MISO input select, CS outputs, per-device timing */
void    Spi_Hw_DeInit(void);                      /* unit off, registers as after reset */
/* puts one frame of channel ch on the unit for device dev; last = the last frame of the job (CS rises after it) */
void    Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                          Spi_DataBufferType data, boolean last);
boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx);   /* TRUE once the frame's reply is in *rx; FALSE while it runs */

#endif /* MCAL_HW_H */
>>>>>>> REPLACE
```

`mcal/reference/Spi.c`:

```c id=t5-mcal-reference-spi-c create=mcal/reference/Spi.c
/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u

static const Spi_ConfigType *s_cfg;
static Spi_AsyncModeType     s_mode;
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(SPI_MODULE_ID, SPI_INSTANCE_ID, sid, err);
}

static boolean check_init(uint8 sid)
{
    if (s_cfg == NULL_PTR) { report(sid, SPI_E_UNINIT); return FALSE; }
    return TRUE;
}

static boolean check_channel(uint8 sid, Spi_ChannelType ch, Spi_BufferType type)
{
    if (!check_init(sid)) return FALSE;
    if (ch >= s_cfg->ChannelCount || s_cfg->Channels[ch].BufferType != type) {
        report(sid, SPI_E_PARAM_CHANNEL);
        return FALSE;
    }
    return TRUE;
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Spi_Init(const Spi_ConfigType *ConfigPtr)
{
    uint16 i;
    if (s_cfg != NULL_PTR) { report(SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR) { report(SPI_SID_INIT, SPI_E_PARAM_POINTER); return; }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_mode = SPI_POLLING_MODE;
    Spi_Hw_Init(ConfigPtr);
    s_cfg = ConfigPtr;
}

Std_ReturnType Spi_DeInit(void)
{
    if (!check_init(SPI_SID_DEINIT)) return E_NOT_OK;
    if (Spi_GetStatus() == SPI_BUSY) return E_NOT_OK;
    Spi_Hw_DeInit();
    s_cfg = NULL_PTR;
    return E_OK;
}

Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    if (!check_channel(SPI_SID_WRITE_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPtr;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    if (!check_channel(SPI_SID_READ_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPointer;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length)
{
    if (!check_channel(SPI_SID_SETUP_EB, Channel, SPI_EB)) return E_NOT_OK;
    (void)SrcDataBufferPtr;
    (void)DesDataBufferPtr;
    (void)Length;
    return E_NOT_OK;   /* step 11 */
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_ASYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 12 */
}

Spi_StatusType Spi_GetStatus(void)
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return SPI_IDLE;
}

Spi_JobResultType Spi_GetJobResult(Spi_JobType Job)
{
    if (!check_init(SPI_SID_GET_JOB_RESULT)) return SPI_JOB_FAILED;
    if (Job >= s_cfg->JobCount) { report(SPI_SID_GET_JOB_RESULT, SPI_E_PARAM_JOB); return SPI_JOB_FAILED; }
    return s_jobResult[Job];
}

Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_GET_SEQUENCE_RESULT)) return SPI_SEQ_FAILED;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_GET_SEQUENCE_RESULT, SPI_E_PARAM_SEQ); return SPI_SEQ_FAILED; }
    return s_seqResult[Sequence];
}

Spi_StatusType Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit)
{
    if (!check_init(SPI_SID_GET_HW_UNIT_STATUS)) return SPI_UNINIT;
    if (HWUnit != 0u) { report(SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT); return SPI_UNINIT; }
    return SPI_IDLE;
}

void Spi_Cancel(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_CANCEL)) return;
    (void)Sequence;   /* step 12 */
}

Std_ReturnType Spi_SetAsyncMode(Spi_AsyncModeType Mode)
{
    if (!check_init(SPI_SID_SET_ASYNC_MODE)) return E_NOT_OK;
    if (Mode != SPI_POLLING_MODE) return E_NOT_OK;   /* lab: interrupt mode arrives with milestone 3 */
    s_mode = Mode;
    return E_OK;
}

void Spi_MainFunction_Handling(void)
{
    /* step 12 */
}
```

`mcal/reference/aurix/Spi_Hw.c`:

```c id=t5-mcal-reference-aurix-spi-hw-c create=mcal/reference/aurix/Spi_Hw.c
/* aurix/Spi_Hw.c - SPI driver, AURIX part (reference): QSPI0 as master.
 * A frame is one BACON entry (length, bit order, CS, delays, LAST) followed by its data in DATAENTRY.
 * ECONz holds the baud fields and the clock mode of the device on CS z. */
#include "Mcal_Hw.h"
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

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    (void)dev;   /* step 10 */
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    (void)rx;   /* step 10 */
    return FALSE;
}
```

`mcal/reference/spc58/Spi_Hw.c`:

```c id=t5-mcal-reference-spc58-spi-hw-c create=mcal/reference/spc58/Spi_Hw.c
/* spc58/Spi_Hw.c - SPI driver, SPC58 part (reference): DSPI_0 as master.
 * A frame is one PUSHR write: data, CS (PCS), which CTAR (CTAS), CONT to keep CS asserted.
 * CTAR holds the baud and delay fields plus the frame format, so it is written before each frame.
 * DSPI frames are 4..16 bits: wider data goes out as two frames in one CS window, the high part
 * (width - 16 bits, CTAR1) and the low 16 bits (CTAR0); LSB first sends the low part first. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    uint32 mcr = DSPI_MCR_MSTR | DSPI_MCR_CLR_TXF | DSPI_MCR_CLR_RXF;   /* MDIS = 0, HALT = 0: running */
    uint8 i;
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], cfg->MisoSelect & SIUL2_IMCR_SSS_MASK);
    for (i = 0u; i < cfg->DeviceCount; i++) {
        if (!cfg->Devices[i].CsActiveHigh) mcr |= DSPI_MCR_PCSIS(cfg->Devices[i].CsId);   /* inactive CS level high */
    }
    VMCU_WRITE32(DSPI_0->MCR, mcr);
}

void Spi_Hw_DeInit(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_RESET);
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], 0u);
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    (void)dev;   /* step 10 */
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    (void)rx;   /* step 10 */
    return FALSE;
}
```

`mcal/src/Spi.c`:

```c id=t5-mcal-src-spi-c create=mcal/src/Spi.c
/* Spi.c - SPI handler/driver, generic part. YOUR CODE (exercise steps 9 to 12).
 * Level 2 on one hardware unit: synchronous (Spi_SyncTransmit) and asynchronous polling
 * (Spi_AsyncTransmit + Spi_MainFunction_Handling) transmission. Registers only in <flavour>/Spi_Hw.c:
 *   Spi_Hw_Init(cfg) / Spi_Hw_DeInit()
 *   Spi_Hw_StartFrame(dev, ch, data, last)   puts one frame on the unit; last = CS rises after it
 *   Spi_Hw_FrameDone(&rx)                    TRUE once the frame's reply is in rx
 * Report errors with Det_ReportError(SPI_MODULE_ID, SPI_INSTANCE_ID, <SPI_SID_...>, <SPI_E_...>).
 * Reference: SWS SPI Handler/Driver R4.4, chapters 7.2 (buffers), 7.3 (jobs, sequences), 8.3 (API).
 *
 * Suggested engine: move one frame at a time. A job is its channels in order; a channel has
 * Length frames (IB) or the length given to Spi_SetupEB (EB, may be 0: skip it). The frame that is
 * last in its job is started with last = TRUE, every other one keeps CS asserted. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_CHANNELS  16u
#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u
#define SPI_LAB_SYNC_POLLS    100000u   /* a frame that is not done after this many polls failed */

/* TODO step 9: state. The configuration pointer and the asynchronous mode.
 * TODO step 11: the IB pool, transmit and receive (SPI_LAB_IB_POOL elements each; a channel's
 *   buffers start at its IbOffset); per EB channel the source, destination and length from
 *   Spi_SetupEB; per job its result, per sequence its result.
 * TODO step 12: the pending sequences in the order they were started, each one's next job,
 *   a cancel request per sequence, and the transmission in progress (sequence, job, channel
 *   position, frame index, whether a frame is on the unit). */

void Spi_Lab_Reset(void)
{
    /* TODO step 9: forget the configuration */
}

void Spi_Init(const Spi_ConfigType *ConfigPtr)
{
    /* TODO step 9: already initialised -> SPI_E_ALREADY_INITIALIZED; NULL_PTR -> SPI_E_PARAM_POINTER;
     * every job result SPI_JOB_OK, every sequence result SPI_SEQ_OK, polling mode;
     * Spi_Hw_Init(ConfigPtr); store it.
     * TODO step 11: fill every IB transmit buffer with its channel's DefaultData, clear the EB setups */
    (void)ConfigPtr;
}

Std_ReturnType Spi_DeInit(void)
{
    /* TODO step 9: SPI_E_UNINIT -> E_NOT_OK; busy -> E_NOT_OK (no error);
     * otherwise Spi_Hw_DeInit, forget the configuration, E_OK */
    return E_NOT_OK;
}

Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    /* TODO step 10: SPI_E_UNINIT; Channel out of range or not an IB channel -> SPI_E_PARAM_CHANNEL;
     * copy Length elements into the channel's transmit buffers. NULL_PTR -> its DefaultData (step 11) */
    (void)Channel;
    (void)DataBufferPtr;
    return E_NOT_OK;
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    /* TODO step 10: SPI_E_UNINIT; SPI_E_PARAM_CHANNEL as in Spi_WriteIB; NULL_PTR -> SPI_E_PARAM_POINTER;
     * copy the channel's Length receive buffers out */
    (void)Channel;
    (void)DataBufferPointer;
    return E_NOT_OK;
}

Std_ReturnType Spi_SetupEB(Spi_ChannelType Channel, const Spi_DataBufferType *SrcDataBufferPtr,
                           Spi_DataBufferType *DesDataBufferPtr, Spi_NumberOfDataType Length)
{
    /* TODO step 11: SPI_E_UNINIT; not an EB channel -> SPI_E_PARAM_CHANNEL;
     * Length 0 or above the channel's Length (SpiEbMaxLength) -> SPI_E_PARAM_LENGTH;
     * store the pointers and the length. Source NULL_PTR: send DefaultData; destination NULL_PTR: drop */
    (void)Channel;
    (void)SrcDataBufferPtr;
    (void)DesDataBufferPtr;
    (void)Length;
    return E_NOT_OK;
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    /* TODO step 10: SPI_E_UNINIT; Sequence out of range -> SPI_E_PARAM_SEQ;
     * a transmission already running (sync or async) -> SPI_E_SEQ_IN_PROCESS (step 12).
     * Sequence result PENDING; for each job in order: job PENDING, each frame: Spi_Hw_StartFrame,
     * poll Spi_Hw_FrameDone at most SPI_LAB_SYNC_POLLS times (still not done: job and sequence
     * FAILED, E_NOT_OK), store the reply; job OK. Sequence OK, E_OK. No notifications. */
    (void)Sequence;
    return E_NOT_OK;
}

Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    /* TODO step 12: SPI_E_UNINIT; SPI_E_PARAM_SEQ; the sequence, or any of its jobs, already
     * pending -> SPI_E_SEQ_PENDING. Sequence PENDING, its jobs QUEUED, append it to the queue.
     * Nothing is sent here: Spi_MainFunction_Handling does that. */
    (void)Sequence;
    return E_NOT_OK;
}

Spi_StatusType Spi_GetStatus(void)
{
    /* TODO step 9: SPI_UNINIT before init (no error); SPI_BUSY while a sequence is pending or a
     * synchronous transmission runs; otherwise SPI_IDLE */
    return SPI_UNINIT;
}

Spi_JobResultType Spi_GetJobResult(Spi_JobType Job)
{
    /* TODO step 9: SPI_E_UNINIT / SPI_E_PARAM_JOB -> SPI_JOB_FAILED; the job's result */
    (void)Job;
    return SPI_JOB_FAILED;
}

Spi_SeqResultType Spi_GetSequenceResult(Spi_SequenceType Sequence)
{
    /* TODO step 9: SPI_E_UNINIT / SPI_E_PARAM_SEQ -> SPI_SEQ_FAILED; the sequence's result */
    (void)Sequence;
    return SPI_SEQ_FAILED;
}

Spi_StatusType Spi_GetHWUnitStatus(Spi_HWUnitType HWUnit)
{
    /* TODO step 9: SPI_E_UNINIT -> SPI_UNINIT; HWUnit != 0 -> SPI_E_PARAM_UNIT, SPI_UNINIT;
     * SPI_BUSY while a job is on the unit (queued is not on the unit), otherwise SPI_IDLE */
    (void)HWUnit;
    return SPI_UNINIT;
}

void Spi_Cancel(Spi_SequenceType Sequence)
{
    /* TODO step 12: SPI_E_UNINIT; SPI_E_PARAM_SEQ; not pending -> nothing.
     * Its job on the unit finishes first: then the sequence is SPI_SEQ_CANCELED. Not on the unit:
     * SPI_SEQ_CANCELED now. Jobs never sent go back to SPI_JOB_OK; no sequence notification. */
    (void)Sequence;
}

Std_ReturnType Spi_SetAsyncMode(Spi_AsyncModeType Mode)
{
    /* TODO step 9: SPI_E_UNINIT -> E_NOT_OK; SPI_INTERRUPT_MODE -> E_NOT_OK (lab: milestone 3);
     * a sequence pending -> E_NOT_OK (step 12); otherwise store it, E_OK */
    (void)Mode;
    return E_NOT_OK;
}

void Spi_MainFunction_Handling(void)
{
    /* TODO step 12: only when initialised, in polling mode, and no synchronous transmission runs.
     * A frame on the unit: if Spi_Hw_FrameDone, store its reply and start the next frame of the job.
     * The job's last reply in: job OK, its notification; the sequence's last job: sequence OK, dequeue,
     * its notification (a cancel request instead: SPI_SEQ_CANCELED, no notification).
     * No job on the unit (or the last one just ended): pick the next one and start its first frame:
     *   a started non-interruptible sequence keeps the unit; otherwise the highest job priority
     *   among the next jobs of the pending sequences, the earliest started on a tie.
     * One frame per call at most. */
}
```

`mcal/src/aurix/Spi_Hw.c`:

```c id=t5-mcal-src-aurix-spi-hw-c create=mcal/src/aurix/Spi_Hw.c
/* aurix/Spi_Hw.c - SPI driver, AURIX part. YOUR CODE (exercise steps 9 and 10).
 * QSPI0 as master. Registers (vmcu/aurix/regs.h, QSPI_*):
 *   PISEL.MRIS       which pin is MISO: cfg->MisoSelect
 *   ECON[cs]         per chip select: the baud fields Q A B C (Spi_ExternalDeviceConfigType.HwTiming),
 *                    CPH = 1 latches data on the leading edge (that is SPI CPHA 0), CPOL = 1 idles SCLK high
 *   SSOC             OEN(cs) = the unit drives CS line cs; AOL(cs) = it is active high
 *   GLOBALCON        EN runs the unit, MS = 0 master, TQ = cfg->TimeQuantum
 *   BACONENTRY       one frame's format: HwDelays (LEAD TRAIL IDLE), DL = bits - 1, CS, MSB first, LAST
 *   DATAENTRY        the frame's data, written after its BACON entry
 *   STATUS           RXFIFOLEVEL: replies waiting; RXEXIT: the oldest reply
 *   FLAGSCLEAR       write the TXF RXF PT1F bits to clear them */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    /* TODO step 9: PISEL; for every device ECON[CsId] and its SSOC bits; then GLOBALCON (EN, TQ) */
    (void)cfg;
}

void Spi_Hw_DeInit(void)
{
    /* TODO step 9: GLOBALCON, SSOC and PISEL back to 0 */
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    /* TODO step 10: BACONENTRY = HwDelays | DL | CS | MSB (unless LsbFirst) | LAST (if last); then DATAENTRY */
    (void)dev;
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    /* TODO step 10: RX FIFO empty -> FALSE; otherwise *rx = RXEXIT, clear the flags, TRUE */
    (void)rx;
    return FALSE;
}
```

`mcal/src/spc58/Spi_Hw.c`:

```c id=t5-mcal-src-spc58-spi-hw-c create=mcal/src/spc58/Spi_Hw.c
/* spc58/Spi_Hw.c - SPI driver, SPC58 part. YOUR CODE (exercise steps 9 and 10).
 * DSPI_0 as master. Registers (vmcu/spc58/regs.h, DSPI_* and SIUL2_*):
 *   SIUL2 IMCR[SIUL2_IMCR_DSPI0_SIN]  which pin is MISO: cfg->MisoSelect
 *   MCR      MSTR master; PCSIS(cs) = CS line cs is inactive high (active-low device); CLR_TXF CLR_RXF
 *            empty the FIFOs; HALT and MDIS must be 0 to run. DSPI_MCR_RESET is its reset value.
 *   CTAR[n]  a frame format: HwTiming (baud and delays) | FMSZ = bits - 1 | CPOL | CPHA | LSBFE
 *   PUSHR    one frame: CONT keeps CS asserted after it, CTAS picks CTAR[n], PCS(cs), TXDATA (16 bits)
 *   SR       RXCTR: replies waiting; POPR: the oldest reply; write TCF RFDF to clear them
 * DSPI frames are 4..16 bits. A wider channel (20..32 bits) goes out as two frames in one CS window:
 * the high (width - 16) bits with CTAR1, then the low 16 bits with CTAR0; LSB first sends the low
 * part first. Spi_Hw_FrameDone then waits for both replies and joins them. */
#include "Mcal_Hw.h"
#include "vmcu.h"

/* TODO step 11: remember how the data in flight was split (1 or 2 frames) and its bit order */

void Spi_Hw_Init(const Spi_ConfigType *cfg)
{
    /* TODO step 9: IMCR; MCR = MSTR | CLR_TXF | CLR_RXF | PCSIS for every active-low device */
    (void)cfg;
}

void Spi_Hw_DeInit(void)
{
    /* TODO step 9: MCR back to DSPI_MCR_RESET, IMCR back to 0 */
}

void Spi_Hw_StartFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                       Spi_DataBufferType data, boolean last)
{
    /* TODO step 10: CTAR[0] for the frame, then PUSHR = CONT (unless last) | PCS (if CsEnabled) | data.
     * TODO step 11: widths above 16: CTAR[1] for the high part and two PUSHR writes */
    (void)dev;
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    /* TODO step 10: RXCTR below the frames sent -> FALSE; otherwise *rx = POPR (two parts: join them),
     * clear TCF and RFDF in SR, TRUE */
    (void)rx;
    return FALSE;
}
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t5-mcal-include-mcal-hw-h-1 t5-mcal-include-mcal-hw-h-2 t5-mcal-reference-spi-c t5-mcal-reference-aurix-spi-hw-c t5-mcal-reference-spc58-spi-hw-c t5-mcal-src-spi-c t5-mcal-src-aurix-spi-hw-c t5-mcal-src-spc58-spi-hw-c
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 9 · Spi: 5/5 passed`, then `RESULT (aurix, reference): 215/215 passed` and `RESULT (spc58, reference): 216/216 passed`.

Run: `python tools/build.py test --flavor aurix` (the skeletons)
Expected: `Step 9 · Spi: 0/5 passed` and `RESULT (aurix): 163/215 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_spi.c tests/lab_test.h tests/test_main.c mcal/include/Mcal_Hw.h mcal/reference/Spi.c mcal/reference/aurix/Spi_Hw.c mcal/reference/spc58/Spi_Hw.c mcal/src/Spi.c mcal/src/aurix/Spi_Hw.c mcal/src/spc58/Spi_Hw.c
git commit -m "feat(mcal-lab): add Spi_Init/Spi_DeInit with the QSPI and DSPI set-up, and the Spi skeletons (step 9)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 6: Synchronous transmission, IB and EB channels (steps 10 and 11)

**Files:**
- Modify: `mcal/reference/Spi.c`, `mcal/reference/aurix/Spi_Hw.c`, `mcal/reference/spc58/Spi_Hw.c`
- Test: `tests/test_spi.c`

**Interfaces:**
- Consumes: Task 5.
- Produces: in `Spi.c` the frame engine used by Task 7: `Spi_CurrentType s_cur {seq (NONE = 0xFF when idle), job, chPos, frame}`, `s_sync`, `s_ibTx/s_ibRx[SPI_LAB_IB_POOL]`, `s_eb[16] {src, dst, len}`, and `channel_length(ch)`, `tx_data(ch, i)`, `rx_data(ch, i, v)`, `seek_frame()` (FALSE at the end of the job; skips empty EB channels), `last_frame()`, `start_frame()`, `finish_frame(rx)` (TRUE if the job has more frames), `begin_job(seq, job)`.

Frames. AURIX: `BACONENTRY` = HwDelays | (DataWidth − 1) << DL | CsId << CS | `MSB` unless LsbFirst | `LAST` if last, then `DATAENTRY`; done when `STATUS.RXFIFOLEVEL` > 0: read `RXEXIT`, write `TXF | RXF | PT1F` to `FLAGSCLEAR`. SPC58: `CTAR0` = HwTiming | FMSZ | CPOL | CPHA | LSBFE per frame, `PUSHR` = `CONT` unless last | `PCS(cs)` if CsEnabled | data; widths above 16 bits as two `PUSHR` (high part with `CTAS` 1 / `CTAR1`); done when `SR.RXCTR` ≥ the frames sent: pop and join, write `TCF | RFDF` to `SR`.

The tests route the variant's SPI pins themselves (`route_pins`, from `Bench_Config.mcu`), so steps 9–12 do not depend on the learner's Port configuration. The SBC answers one frame late; the EEPROM tests prove that CS stays low across `EeCmd` and `EeData` (otherwise the write is lost); the 24-bit case builds its own `Spi_ConfigType` and bench copy with SBC CRC frames.

- [ ] **Step 1: Write the failing tests**

`tests/test_spi.c` (5 edits):

```c id=t6-tests-test-spi-c-1 replace=tests/test_spi.c
<<<<<<< FIND
/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers. */
#include "lab_test.h"
#include "spi_test.h"
=======
/* test_spi.c - the Spi driver on the SPI bench of the default variant set (SBC-A on CS0, EE-A on CS1).
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers.  Step 10: one synchronous SBC frame.
 * Step 11: channels, jobs and sequences (IB and EB, CS held across a job). */
#include "lab_test.h"
#include "spi_test.h"
>>>>>>> REPLACE
```

```c id=t6-tests-test-spi-c-2 replace=tests/test_spi.c
<<<<<<< FIND
#define SBC_DEV SpiConf_SpiExternalDevice_Sbc
#define EE_DEV  SpiConf_SpiExternalDevice_Eeprom

static uint32_t s_sbcJobEnd, s_sbcSeqEnd, s_eeSeqEnd;
=======
#define SBC_DEV SpiConf_SpiExternalDevice_Sbc
#define EE_DEV  SpiConf_SpiExternalDevice_Eeprom
#define SBC_RD(a) ((Spi_DataBufferType)(a) << 8)
#define SBC_WR(a, d) (0x8000u | ((Spi_DataBufferType)(a) << 8) | (d))
#define EE_WRITE 0x02u
#define EE_READ  0x03u
#define EE_RDSR  0x05u
#define EE_WIP   0x01u
#define EE_WEL   0x02u

static uint32_t s_sbcJobEnd, s_sbcSeqEnd, s_eeSeqEnd;
>>>>>>> REPLACE
```

```c id=t6-tests-test-spi-c-3 replace=tests/test_spi.c
<<<<<<< FIND
    Vmcu_Reset();
    s_sbcJobEnd = s_sbcSeqEnd = s_eeSeqEnd = 0u;
}

=======
    Vmcu_Reset();
    s_sbcJobEnd = s_sbcSeqEnd = s_eeSeqEnd = 0u;
}

/* the SPI pins of the variant in their function (the Port driver's job in the application), MISO an input */
static void route_pins(void)
{
    const Vmcu_SpiBenchMcu *m = &Bench_Config.mcu;
    SpiTest_PinFunction(m->sclk, m->sclkAlt);
    SpiTest_PinFunction(m->mosi, m->mosiAlt);
    SpiTest_PinFunction(m->cs[0], m->csAlt[0]);
    SpiTest_PinFunction(m->cs[1], m->csAlt[1]);
    SpiTest_PinInput(m->miso);
}

/* the fixture configuration, initialised on wired pins */
static void init_wired(void)
{
    route_pins();
    Spi_Init(&Spi_Config);
}

/* one synchronous SBC frame: returns the reply (the answer to the previous frame) */
static Spi_DataBufferType sbc_sync(Spi_DataBufferType frame)
{
    Spi_DataBufferType rx = 0xFFFFu;
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, &rx), E_OK);
    Vmcu_RunFor(2000u);   /* CS high time before the next frame */
    return rx;
}

/* the command bytes of an EEPROM access: instruction and a 2-byte address (EE-A) */
static void ee_cmd(uint8 instruction, uint16 addr)
{
    Spi_DataBufferType cmd[3];
    cmd[0] = instruction;
    cmd[1] = (Spi_DataBufferType)(addr >> 8);
    cmd[2] = (Spi_DataBufferType)(addr & 0xFFu);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeCmd, cmd), E_OK);
}

/* the EEPROM status register, read with RDSR through the EeStatus IB channel */
static uint8 ee_status(void)
{
    Spi_DataBufferType tx[2] = { EE_RDSR, 0x00u }, rx[2] = { 0u, 0u };
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeStatus, tx), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeStatusSeq), E_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeStatus, rx), E_OK);
    return (uint8)rx[1];
}

/* stops the unit so that no frame ever finishes */
static void halt_unit(void)
{
#if defined(VMCU_AURIX)
    VMCU_WRITE32(QSPI0->GLOBALCON, 0u);
#else
    VMCU_MODIFY32(DSPI_0->MCR, DSPI_MCR_HALT, DSPI_MCR_HALT);
#endif
}

>>>>>>> REPLACE
```

```c id=t6-tests-test-spi-c-4 replace=tests/test_spi.c
<<<<<<< FIND
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
=======
}

/* ---------------------------------------------------------------- step 10: one synchronous frame */
static void sync_reads_the_sbc_device_id(void)
{
    init_wired();
    EXPECT_EQ(sbc_sync(SBC_RD(SBC_REG_DEV_ID)), 0x0000u);   /* the SBC answers one frame late */
    EXPECT_EQ(sbc_sync(SBC_RD(SBC_REG_DEV_ID)), Bench_Config.sbc.devId);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_NO_DET();
}

static void sync_frame_meets_the_sbc_timing(void)
{
    init_wired();
    (void)sbc_sync(SBC_WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_NORMAL);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);   /* no SPIERR: mode, SCLK, lead and trail all fit */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void sync_transmit_calls_no_notification(void)
{
    init_wired();
    (void)sbc_sync(SBC_RD(SBC_REG_DEV_ID));
    EXPECT_EQ(s_sbcJobEnd, 0u);
    EXPECT_EQ(s_sbcSeqEnd, 0u);
}

static void sync_wait_gives_up_on_a_stopped_unit(void)
{
    Spi_DataBufferType frame = SBC_RD(SBC_REG_DEV_ID);
    init_wired();
    halt_unit();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_FAILED);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_FAILED);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);   /* the driver is free again */
}

static void sync_transmit_checks_the_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteLockedSeq + 1u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ);
}

/* ---------------------------------------------------------------- step 11: channels, jobs, sequences */
static void buffer_calls_check_their_channel(void)
{
    Spi_DataBufferType d[32] = { 0u };
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_EeData, d), E_NOT_OK);   /* EeData is an EB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_WRITE_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_SbcFrame, d, d, 1u), E_NOT_OK);   /* SbcFrame is an IB channel */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeWren + 1u, d), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_CHANNEL);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, NULL_PTR), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_READ_IB, SPI_E_PARAM_POINTER);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, d, d, 0u), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, d, d, 33u), E_NOT_OK);   /* SpiEbMaxLength 32 */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH);
}

static void write_ib_without_data_sends_the_default_data(void)
{
    Spi_DataBufferType junk = SBC_WR(SBC_REG_MODE, 7u);   /* an invalid mode: would set SPIERR */
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &junk), E_OK);
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, NULL_PTR), E_OK);   /* back to SpiDefaultData 0: read DEV_ID */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
}

/* EeWriteSeq = WREN job (EeWren from its default data 0x06) + access job (EeCmd IB + EeData EB in one CS window) */
static void eeprom_page_write_and_read_back(void)
{
    static const Spi_DataBufferType data[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    Spi_DataBufferType got[4] = { 0u, 0u, 0u, 0u };
    uint8 i;
    init_wired();
    ee_cmd(EE_WRITE, 0x0040u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, data, NULL_PTR, 4u), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    for (i = 0u; i < 4u; i++) EXPECT_EQ(DevEeprom_Peek(0x0040u + i), data[i]);
    ee_cmd(EE_READ, 0x0040u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, NULL_PTR, got, 4u), E_OK);   /* no source: sends 0xFF */
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeReadSeq), E_OK);
    for (i = 0u; i < 4u; i++) EXPECT_EQ(got[i], data[i]);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void eeprom_status_shows_the_write_cycle(void)
{
    static const Spi_DataBufferType one = 0x5Au;
    init_wired();
    EXPECT_EQ(ee_status(), 0u);
    ee_cmd(EE_WRITE, 0x0100u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(ee_status() & EE_WIP, EE_WIP);   /* busy writing */
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    EXPECT_EQ(ee_status(), 0u);                /* done, WEL cleared by the write */
    EXPECT_EQ(DevEeprom_Peek(0x0100u), 0x5Au);
}

/* SBC-B style frames: 24 bits with a CRC-8, one buffer element per frame (DSPI sends them as 8 + 16 bits) */
static void sbc_crc_frame_of_24_bits(void)
{
    static Vmcu_SpiBench crcBench;
    static const Spi_ChannelType chans[1] = { 0u };
    static const Spi_JobType jobs[1] = { 0u };
    static Spi_ChannelConfigType ch;
    static Spi_JobConfigType job;
    static Spi_SequenceConfigType seq;
    static Spi_ConfigType cfg;
    Spi_DataBufferType tx, rx = 0u;
    crcBench = Bench_Config;
    crcBench.sbc.crc = 1u;
    crcBench.sbc.frameBits = 24u;
    crcBench.sbc.crcPoly = 0x1Du;
    crcBench.sbc.crcInit = 0xFFu;
    Vmcu_SetSpiBench(&crcBench);
    Vmcu_Reset();
    ch = Spi_Config.Channels[SpiConf_SpiChannel_SbcFrame];
    ch.DataWidth = 24u;
    job = Spi_Config.Jobs[SpiConf_SpiJob_SbcJob];
    job.Channels = chans;
    job.ChannelCount = 1u;
    job.EndNotification = NULL_PTR;
    seq = Spi_Config.Sequences[SpiConf_SpiSequence_SbcSeq];
    seq.Jobs = jobs;
    seq.JobCount = 1u;
    seq.EndNotification = NULL_PTR;
    cfg = Spi_Config;
    cfg.Channels = &ch;
    cfg.ChannelCount = 1u;
    cfg.Jobs = &job;
    cfg.JobCount = 1u;
    cfg.Sequences = &seq;
    cfg.SequenceCount = 1u;
    route_pins();
    Spi_Init(&cfg);
    tx = (SBC_RD(SBC_REG_DEV_ID) << 8) | DevSbc_Crc8(0x00u, 0x00u);
    EXPECT_EQ(Spi_WriteIB(0u, &tx), E_OK);
    EXPECT_EQ(Spi_SyncTransmit(0u), E_OK);
    Vmcu_RunFor(2000u);
    EXPECT_EQ(Spi_SyncTransmit(0u), E_OK);
    EXPECT_EQ(Spi_ReadIB(0u, &rx), E_OK);
    EXPECT_EQ(rx, ((Spi_DataBufferType)Bench_Config.sbc.devId << 8) | DevSbc_Crc8(0x00u, Bench_Config.sbc.devId));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);   /* no CRCERR, no SPIERR */
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
>>>>>>> REPLACE
```

```c id=t6-tests-test-spi-c-5 replace=tests/test_spi.c
<<<<<<< FIND
    TLIB_CASE(9, init_sets_up_the_unit),
    TLIB_CASE(9, deinit_returns_the_unit_to_reset),
};

=======
    TLIB_CASE(9, init_sets_up_the_unit),
    TLIB_CASE(9, deinit_returns_the_unit_to_reset),
    TLIB_CASE(10, sync_reads_the_sbc_device_id),
    TLIB_CASE(10, sync_frame_meets_the_sbc_timing),
    TLIB_CASE(10, sync_transmit_calls_no_notification),
    TLIB_CASE(10, sync_wait_gives_up_on_a_stopped_unit),
    TLIB_CASE(10, sync_transmit_checks_the_sequence),
    TLIB_CASE(11, buffer_calls_check_their_channel),
    TLIB_CASE(11, write_ib_without_data_sends_the_default_data),
    TLIB_CASE(11, eeprom_page_write_and_read_back),
    TLIB_CASE(11, eeprom_status_shows_the_write_cycle),
    TLIB_CASE(11, sbc_crc_frame_of_24_bits),
};

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t6-tests-test-spi-c-1 t6-tests-test-spi-c-2 t6-tests-test-spi-c-3 t6-tests-test-spi-c-4 t6-tests-test-spi-c-5
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref`
Expected: `RESULT (aurix, reference): 215/225 passed` with `Step 10 · Spi: 0/5 passed` and `Step 11 · Spi: 0/5 passed` (the stubs)

- [ ] **Step 3: Add the frame engine and the Hw frame functions**

`mcal/reference/Spi.c` (7 edits):

```c id=t6-mcal-reference-spi-c-1 replace=mcal/reference/Spi.c
<<<<<<< FIND
/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u

static const Spi_ConfigType *s_cfg;
static Spi_AsyncModeType     s_mode;
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];

static void report(uint8 sid, uint8 err)
=======
/* Spi.c - SPI handler/driver, generic part (reference). Level 2: synchronous and asynchronous
 * transmission on one hardware unit. Registers are touched only in <flavour>/Spi_Hw.c.
 *
 * The engine moves one frame at a time: Spi_Hw_StartFrame puts it on the unit, Spi_Hw_FrameDone
 * reports when its reply is in. Spi_SyncTransmit waits for each frame. */
#include "Mcal_Hw.h"
#include "Det.h"

#define SPI_LAB_MAX_CHANNELS  16u
#define SPI_LAB_MAX_JOBS      16u
#define SPI_LAB_MAX_SEQUENCES 16u
#define SPI_LAB_SYNC_POLLS    100000u   /* a frame that is not done after this many polls failed (about 1 ms) */
#define NONE                  0xFFu

typedef struct {
    const Spi_DataBufferType *src;   /* NULL_PTR: send the default data */
    Spi_DataBufferType       *dst;   /* NULL_PTR: drop the received data */
    Spi_NumberOfDataType      len;
} Spi_EbType;

/* the transmission in progress: one job of one sequence, one frame at a time */
typedef struct {
    uint8                seq;        /* NONE when no job is in transmission */
    Spi_JobType          job;
    uint8                chPos;      /* position in the job's channel list */
    Spi_NumberOfDataType frame;      /* frame index in that channel */
} Spi_CurrentType;

static const Spi_ConfigType *s_cfg;
static Spi_AsyncModeType     s_mode;
static Spi_DataBufferType    s_ibTx[SPI_LAB_IB_POOL];
static Spi_DataBufferType    s_ibRx[SPI_LAB_IB_POOL];
static Spi_EbType            s_eb[SPI_LAB_MAX_CHANNELS];
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];
static Spi_CurrentType       s_cur;
static boolean               s_sync;                                 /* Spi_SyncTransmit is running */

static void report(uint8 sid, uint8 err)
>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-2 replace=mcal/reference/Spi.c
<<<<<<< FIND
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
=======
}

/* ---------------------------------------------------------------- frames of a channel */
static Spi_NumberOfDataType channel_length(Spi_ChannelType ch)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    return c->BufferType == SPI_IB ? c->Length : s_eb[ch].len;
}

static Spi_DataBufferType tx_data(Spi_ChannelType ch, Spi_NumberOfDataType i)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    if (c->BufferType == SPI_IB) return s_ibTx[c->IbOffset + i];
    return s_eb[ch].src != NULL_PTR ? s_eb[ch].src[i] : c->DefaultData;
}

static void rx_data(Spi_ChannelType ch, Spi_NumberOfDataType i, Spi_DataBufferType v)
{
    const Spi_ChannelConfigType *c = &s_cfg->Channels[ch];
    if (c->BufferType == SPI_IB) s_ibRx[c->IbOffset + i] = v;
    else if (s_eb[ch].dst != NULL_PTR) s_eb[ch].dst[i] = v;
}

/* moves s_cur to the next frame that exists (skips empty EB channels); FALSE at the end of the job */
static boolean seek_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    while (s_cur.chPos < job->ChannelCount) {
        if (s_cur.frame < channel_length(job->Channels[s_cur.chPos])) return TRUE;
        s_cur.chPos++;
        s_cur.frame = 0u;
    }
    return FALSE;
}

/* TRUE if the frame at s_cur is the last frame of its job: CS rises after it */
static boolean last_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    uint8 p;
    if (s_cur.frame + 1u < channel_length(job->Channels[s_cur.chPos])) return FALSE;
    for (p = (uint8)(s_cur.chPos + 1u); p < job->ChannelCount; p++) {
        if (channel_length(job->Channels[p]) > 0u) return FALSE;
    }
    return TRUE;
}

static void start_frame(void)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    Spi_ChannelType ch = job->Channels[s_cur.chPos];
    Spi_Hw_StartFrame(&s_cfg->Devices[job->Device], &s_cfg->Channels[ch], tx_data(ch, s_cur.frame), last_frame());
}

/* stores the reply of the frame in flight and moves on; TRUE if the job has more frames */
static boolean finish_frame(Spi_DataBufferType rx)
{
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    rx_data(job->Channels[s_cur.chPos], s_cur.frame, rx);
    s_cur.frame++;
    return seek_frame();
}

static void begin_job(uint8 seq, Spi_JobType job)
{
    s_cur.seq = seq;
    s_cur.job = job;
    s_cur.chPos = 0u;
    s_cur.frame = 0u;
    s_jobResult[job] = SPI_JOB_PENDING;
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-3 replace=mcal/reference/Spi.c
<<<<<<< FIND
    if (s_cfg != NULL_PTR) { report(SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR) { report(SPI_SID_INIT, SPI_E_PARAM_POINTER); return; }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_mode = SPI_POLLING_MODE;
    Spi_Hw_Init(ConfigPtr);
=======
    if (s_cfg != NULL_PTR) { report(SPI_SID_INIT, SPI_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR) { report(SPI_SID_INIT, SPI_E_PARAM_POINTER); return; }
    for (i = 0u; i < ConfigPtr->ChannelCount && i < SPI_LAB_MAX_CHANNELS; i++) {
        const Spi_ChannelConfigType *c = &ConfigPtr->Channels[i];
        Spi_NumberOfDataType k;
        if (c->BufferType == SPI_IB) {
            for (k = 0u; k < c->Length; k++) {
                s_ibTx[c->IbOffset + k] = c->DefaultData;
                s_ibRx[c->IbOffset + k] = 0u;
            }
        }
        s_eb[i].src = NULL_PTR;
        s_eb[i].dst = NULL_PTR;
        s_eb[i].len = 0u;
    }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_cur.seq = NONE;
    s_sync = FALSE;
    s_mode = SPI_POLLING_MODE;
    Spi_Hw_Init(ConfigPtr);
>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-4 replace=mcal/reference/Spi.c
<<<<<<< FIND
Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    if (!check_channel(SPI_SID_WRITE_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPtr;
    return E_NOT_OK;   /* step 10 */
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    if (!check_channel(SPI_SID_READ_IB, Channel, SPI_IB)) return E_NOT_OK;
    (void)DataBufferPointer;
    return E_NOT_OK;   /* step 10 */
}

=======
Std_ReturnType Spi_WriteIB(Spi_ChannelType Channel, const Spi_DataBufferType *DataBufferPtr)
{
    const Spi_ChannelConfigType *c;
    Spi_NumberOfDataType k;
    if (!check_channel(SPI_SID_WRITE_IB, Channel, SPI_IB)) return E_NOT_OK;
    c = &s_cfg->Channels[Channel];
    for (k = 0u; k < c->Length; k++) {
        s_ibTx[c->IbOffset + k] = DataBufferPtr != NULL_PTR ? DataBufferPtr[k] : c->DefaultData;
    }
    return E_OK;
}

Std_ReturnType Spi_ReadIB(Spi_ChannelType Channel, Spi_DataBufferType *DataBufferPointer)
{
    const Spi_ChannelConfigType *c;
    Spi_NumberOfDataType k;
    if (!check_channel(SPI_SID_READ_IB, Channel, SPI_IB)) return E_NOT_OK;
    if (DataBufferPointer == NULL_PTR) { report(SPI_SID_READ_IB, SPI_E_PARAM_POINTER); return E_NOT_OK; }
    c = &s_cfg->Channels[Channel];
    for (k = 0u; k < c->Length; k++) DataBufferPointer[k] = s_ibRx[c->IbOffset + k];
    return E_OK;
}

>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-5 replace=mcal/reference/Spi.c
<<<<<<< FIND
{
    if (!check_channel(SPI_SID_SETUP_EB, Channel, SPI_EB)) return E_NOT_OK;
    (void)SrcDataBufferPtr;
    (void)DesDataBufferPtr;
    (void)Length;
    return E_NOT_OK;   /* step 11 */
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 10 */
}

=======
{
    if (!check_channel(SPI_SID_SETUP_EB, Channel, SPI_EB)) return E_NOT_OK;
    if (Length == 0u || Length > s_cfg->Channels[Channel].Length) { report(SPI_SID_SETUP_EB, SPI_E_PARAM_LENGTH); return E_NOT_OK; }
    s_eb[Channel].src = SrcDataBufferPtr;
    s_eb[Channel].dst = DesDataBufferPtr;
    s_eb[Channel].len = Length;
    return E_OK;
}

Std_ReturnType Spi_SyncTransmit(Spi_SequenceType Sequence)
{
    const Spi_SequenceConfigType *sq;
    uint8 j;
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    if (s_sync) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    s_sync = TRUE;
    s_seqResult[Sequence] = SPI_SEQ_PENDING;
    for (j = 0u; j < sq->JobCount; j++) {
        begin_job(Sequence, sq->Jobs[j]);
        while (seek_frame()) {
            Spi_DataBufferType rx = 0u;
            uint32 polls = 0u;
            start_frame();
            while (!Spi_Hw_FrameDone(&rx) && polls < SPI_LAB_SYNC_POLLS) polls++;
            if (polls >= SPI_LAB_SYNC_POLLS) {   /* the unit never finished the frame */
                s_jobResult[sq->Jobs[j]] = SPI_JOB_FAILED;
                s_seqResult[Sequence] = SPI_SEQ_FAILED;
                s_cur.seq = NONE;
                s_sync = FALSE;
                return E_NOT_OK;
            }
            (void)finish_frame(rx);
        }
        s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;
    }
    s_seqResult[Sequence] = SPI_SEQ_OK;
    s_cur.seq = NONE;
    s_sync = FALSE;
    return E_OK;
}

>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-6 replace=mcal/reference/Spi.c
<<<<<<< FIND
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return SPI_IDLE;
}

=======
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return s_sync ? SPI_BUSY : SPI_IDLE;
}

>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spi-c-7 replace=mcal/reference/Spi.c
<<<<<<< FIND
    if (!check_init(SPI_SID_GET_HW_UNIT_STATUS)) return SPI_UNINIT;
    if (HWUnit != 0u) { report(SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT); return SPI_UNINIT; }
    return SPI_IDLE;
}

=======
    if (!check_init(SPI_SID_GET_HW_UNIT_STATUS)) return SPI_UNINIT;
    if (HWUnit != 0u) { report(SPI_SID_GET_HW_UNIT_STATUS, SPI_E_PARAM_UNIT); return SPI_UNINIT; }
    return (s_sync || s_cur.seq != NONE) ? SPI_BUSY : SPI_IDLE;
}

>>>>>>> REPLACE
```

`mcal/reference/aurix/Spi_Hw.c` (1 edit):

```c id=t6-mcal-reference-aurix-spi-hw-c-1 replace=mcal/reference/aurix/Spi_Hw.c
<<<<<<< FIND
                       Spi_DataBufferType data, boolean last)
{
    (void)dev;   /* step 10 */
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    (void)rx;   /* step 10 */
    return FALSE;
}
=======
                       Spi_DataBufferType data, boolean last)
{
    uint32 bacon = dev->HwDelays | ((uint32)(ch->DataWidth - 1u) << QSPI_BACON_DL_SHIFT) |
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
>>>>>>> REPLACE
```

`mcal/reference/spc58/Spi_Hw.c` (2 edits):

```c id=t6-mcal-reference-spc58-spi-hw-c-1 replace=mcal/reference/spc58/Spi_Hw.c
<<<<<<< FIND
#include "Mcal_Hw.h"
#include "vmcu.h"

void Spi_Hw_Init(const Spi_ConfigType *cfg)
=======
#include "Mcal_Hw.h"
#include "vmcu.h"

static uint8   s_parts;      /* frames the data in flight was split into: 1 or 2 */
static boolean s_lsbFirst;   /* its bit order: which part came first */

static uint32 ctar(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch, uint32 bits)
{
    return dev->HwTiming | ((bits - 1u) << DSPI_CTAR_FMSZ_SHIFT) | (dev->Cpol != 0u ? DSPI_CTAR_CPOL : 0u) |
           (dev->Cpha != 0u ? DSPI_CTAR_CPHA : 0u) | (ch->LsbFirst ? DSPI_CTAR_LSBFE : 0u);
}

void Spi_Hw_Init(const Spi_ConfigType *cfg)
>>>>>>> REPLACE
```

```c id=t6-mcal-reference-spc58-spi-hw-c-2 replace=mcal/reference/spc58/Spi_Hw.c
<<<<<<< FIND
                       Spi_DataBufferType data, boolean last)
{
    (void)dev;   /* step 10 */
    (void)ch;
    (void)data;
    (void)last;
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    (void)rx;   /* step 10 */
    return FALSE;
}
=======
                       Spi_DataBufferType data, boolean last)
{
    uint32 pcs = dev->CsEnabled ? DSPI_PUSHR_PCS(dev->CsId) : 0u;
    uint32 cont = last ? 0u : DSPI_PUSHR_CONT;
    s_lsbFirst = ch->LsbFirst;
    if (ch->DataWidth <= 16u) {
        s_parts = 1u;
        VMCU_WRITE32(DSPI_0->CTAR[0], ctar(dev, ch, ch->DataWidth));
        VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | (data & DSPI_PUSHR_TXDATA_MASK));
    } else {
        uint32 hiBits = ch->DataWidth - 16u;
        uint32 hi = (data >> 16) & ((1u << hiBits) - 1u), lo = data & 0xFFFFu;
        s_parts = 2u;
        VMCU_WRITE32(DSPI_0->CTAR[0], ctar(dev, ch, 16u));
        VMCU_WRITE32(DSPI_0->CTAR[1], ctar(dev, ch, hiBits));
        if (ch->LsbFirst) {
            VMCU_WRITE32(DSPI_0->PUSHR, DSPI_PUSHR_CONT | pcs | lo);
            VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | (1u << DSPI_PUSHR_CTAS_SHIFT) | hi);
        } else {
            VMCU_WRITE32(DSPI_0->PUSHR, DSPI_PUSHR_CONT | pcs | (1u << DSPI_PUSHR_CTAS_SHIFT) | hi);
            VMCU_WRITE32(DSPI_0->PUSHR, cont | pcs | lo);
        }
    }
}

boolean Spi_Hw_FrameDone(Spi_DataBufferType *rx)
{
    uint32 sr = VMCU_READ32(DSPI_0->SR), first, second;
    if (((sr >> DSPI_SR_RXCTR_SHIFT) & DSPI_SR_CTR_MASK) < s_parts) return FALSE;
    first = VMCU_READ32(DSPI_0->POPR);
    if (s_parts == 1u) {
        *rx = first;
    } else {
        second = VMCU_READ32(DSPI_0->POPR);
        *rx = s_lsbFirst ? ((second << 16) | first) : ((first << 16) | second);
    }
    VMCU_WRITE32(DSPI_0->SR, DSPI_SR_TCF | DSPI_SR_RFDF);
    return TRUE;
}
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t6-mcal-reference-spi-c-1 t6-mcal-reference-spi-c-2 t6-mcal-reference-spi-c-3 t6-mcal-reference-spi-c-4 t6-mcal-reference-spi-c-5 t6-mcal-reference-spi-c-6 t6-mcal-reference-spi-c-7 t6-mcal-reference-aurix-spi-hw-c-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t6-mcal-reference-spc58-spi-hw-c-1 t6-mcal-reference-spc58-spi-hw-c-2
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 10 · Spi: 5/5 passed`, `Step 11 · Spi: 5/5 passed`, then `RESULT (aurix, reference): 225/225 passed` and `RESULT (spc58, reference): 226/226 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_spi.c mcal/reference/Spi.c mcal/reference/aurix/Spi_Hw.c mcal/reference/spc58/Spi_Hw.c
git commit -m "feat(mcal-lab): add synchronous Spi transmission with IB and EB channels and split DSPI frames (steps 10, 11)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 7: Asynchronous polling, cancel and the README (step 12)

**Files:**
- Modify: `mcal/reference/Spi.c`, `README.md`
- Test: `tests/test_spi.c`

**Interfaces:**
- Consumes: the frame engine of Task 6.
- Produces: `s_seqNext[16]`, `s_seqCancel[16]`, `s_queue[16]` + `s_queueCount` (pending sequences in start order), `seq_pending`, `dequeue`, `pick_sequence(last)`, `end_async_job()`, `start_next_job(last)`; complete `Spi_AsyncTransmit`, `Spi_Cancel`, `Spi_MainFunction_Handling`; `Spi_GetStatus` busy while a sequence is pending; `Spi_SetAsyncMode` and `Spi_SyncTransmit` refuse while one is.

`Spi_MainFunction_Handling` (polling mode, not during a synchronous transmission): with a frame on the unit, nothing until `Spi_Hw_FrameDone`; then the next frame of the job, or the job's end (result OK, job notification; the sequence's last job: sequence OK, dequeue, sequence notification; a cancel request: `SPI_SEQ_CANCELED`, unsent jobs OK, no notification) followed in the same call by the start of the next job. With nothing on the unit it starts the next job. The README gains steps 8–12, the QSPI and DSPI register sheets, the Spi parameters and generator errors, the SPI variants, `--variant`, simplifications and differences.

- [ ] **Step 1: Write the failing tests**

`tests/test_spi.c` (4 edits):

```c id=t7-tests-test-spi-c-1 replace=tests/test_spi.c
<<<<<<< FIND
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers.  Step 10: one synchronous SBC frame.
 * Step 11: channels, jobs and sequences (IB and EB, CS held across a job). */
#include "lab_test.h"
#include "spi_test.h"
=======
 * Step 0: the generated fixture configuration (tests/config/<flavour>/Mcal.arxml) fits the bench.
 * Step 9: Spi_Init/Spi_DeInit and the unit's registers.  Step 10: one synchronous SBC frame.
 * Step 11: channels, jobs and sequences (IB and EB, CS held across a job).  Step 12: asynchronous polling. */
#include "lab_test.h"
#include "spi_test.h"
>>>>>>> REPLACE
```

```c id=t7-tests-test-spi-c-2 replace=tests/test_spi.c
<<<<<<< FIND
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeStatus, rx), E_OK);
    return (uint8)rx[1];
}

=======
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_EeStatus, rx), E_OK);
    return (uint8)rx[1];
}

/* asynchronous polling: calls Spi_MainFunction_Handling every 2 us until the driver is idle; returns the calls */
static uint32_t run_async(void)
{
    uint32_t calls = 0u;
    while (Spi_GetStatus() == SPI_BUSY && calls < 10000u) {
        Spi_MainFunction_Handling();
        Vmcu_RunFor(2000u);
        calls++;
    }
    return calls;
}

/* like run_async, but stops once the job's result is no longer QUEUED or PENDING */
static void run_async_until_done(Spi_JobType job)
{
    uint32_t calls = 0u;
    while ((Spi_GetJobResult(job) == SPI_JOB_QUEUED || Spi_GetJobResult(job) == SPI_JOB_PENDING) && calls < 10000u) {
        Spi_MainFunction_Handling();
        Vmcu_RunFor(2000u);
        calls++;
    }
}

>>>>>>> REPLACE
```

```c id=t7-tests-test-spi-c-3 replace=tests/test_spi.c
<<<<<<< FIND
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
=======
}

/* ---------------------------------------------------------------- step 12: asynchronous polling */
static void async_moves_only_in_the_main_function(void)
{
    Spi_DataBufferType frame = SBC_RD(SBC_REG_DEV_ID), rx = 0xFFFFu;
    init_wired();
    EXPECT_EQ(Spi_WriteIB(SpiConf_SpiChannel_SbcFrame, &frame), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_BUSY);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_IDLE);   /* queued, not on the unit yet */
    Vmcu_RunFor(100000u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetHWUnitStatus(0u), SPI_BUSY);
    EXPECT_TRUE(run_async() > 0u);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_ReadIB(SpiConf_SpiChannel_SbcFrame, &rx), E_OK);
    EXPECT_EQ(rx, 0u);
    EXPECT_EQ(s_sbcJobEnd, 1u);
    EXPECT_EQ(s_sbcSeqEnd, 1u);
}

static void higher_priority_job_goes_first(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeStatusSeq), E_OK);   /* priority 0, started first */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);        /* priority 3 */
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeStatusJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeStatusSeq), SPI_SEQ_OK);
}

/* EeWriteSeq is interruptible: the SBC job (priority 3) goes between its WREN and access jobs */
static void interruptible_sequence_lets_a_higher_job_in(void)
{
    static const Spi_DataBufferType one = 0x77u;
    init_wired();
    ee_cmd(EE_WRITE, 0x0200u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_MainFunction_Handling();   /* WREN on the unit */
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_SbcJob);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_PENDING);   /* started in the call that ended the SBC job */
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_OK);
    EXPECT_EQ(s_eeSeqEnd, 1u);
    Vmcu_RunFor(Bench_Config.eeprom.twcNs);
    EXPECT_EQ(DevEeprom_Peek(0x0200u), 0x77u);
}

/* EeWriteLockedSeq has the same jobs but is not interruptible: the SBC job waits for both */
static void non_interruptible_sequence_keeps_the_unit(void)
{
    static const Spi_DataBufferType one = 0x78u;
    init_wired();
    ee_cmd(EE_WRITE, 0x0200u);
    EXPECT_EQ(Spi_SetupEB(SpiConf_SpiChannel_EeData, &one, NULL_PTR, 1u), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteLockedSeq), E_OK);
    Spi_MainFunction_Handling();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_SbcSeq), E_OK);
    run_async_until_done(SpiConf_SpiJob_EeWrenJob);
    Spi_MainFunction_Handling();   /* the job after WREN gets the unit */
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_PENDING);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_SbcJob), SPI_JOB_QUEUED);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteLockedSeq), SPI_SEQ_OK);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_SbcSeq), SPI_SEQ_OK);
}

static void a_job_belongs_to_one_pending_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    DetSpy_Reset();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeReadSeq), E_NOT_OK);   /* shares EeAccessJob */
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING);
    EXPECT_EQ(Spi_SyncTransmit(SpiConf_SpiSequence_SbcSeq), E_NOT_OK);
    EXPECT_DET(SPI_MODULE_ID, SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS);
    EXPECT_EQ(Spi_SetAsyncMode(SPI_POLLING_MODE), E_NOT_OK);   /* not while a transmission runs */
    EXPECT_EQ(Spi_DeInit(), E_NOT_OK);
}

static void cancel_a_queued_sequence(void)
{
    init_wired();
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_Cancel(SpiConf_SpiSequence_EeWriteSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetStatus(), SPI_IDLE);
    EXPECT_EQ(DevEeprom_Status() & EE_WEL, 0u);   /* nothing was sent */
}

/* the job on the unit finishes; the rest of the sequence is never sent and no notification comes */
static void cancel_lets_the_running_job_finish(void)
{
    init_wired();
    ee_cmd(EE_WRITE, 0x0300u);
    EXPECT_EQ(Spi_AsyncTransmit(SpiConf_SpiSequence_EeWriteSeq), E_OK);
    Spi_MainFunction_Handling();   /* WREN on the unit */
    Spi_Cancel(SpiConf_SpiSequence_EeWriteSeq);
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_PENDING);
    (void)run_async();
    EXPECT_EQ(Spi_GetSequenceResult(SpiConf_SpiSequence_EeWriteSeq), SPI_SEQ_CANCELED);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeWrenJob), SPI_JOB_OK);
    EXPECT_EQ(Spi_GetJobResult(SpiConf_SpiJob_EeAccessJob), SPI_JOB_OK);
    EXPECT_EQ(DevEeprom_Status() & EE_WEL, EE_WEL);   /* WREN went out */
    EXPECT_EQ(s_eeSeqEnd, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, fixture_fits_the_bench),
>>>>>>> REPLACE
```

```c id=t7-tests-test-spi-c-4 replace=tests/test_spi.c
<<<<<<< FIND
    TLIB_CASE(11, eeprom_status_shows_the_write_cycle),
    TLIB_CASE(11, sbc_crc_frame_of_24_bits),
};

=======
    TLIB_CASE(11, eeprom_status_shows_the_write_cycle),
    TLIB_CASE(11, sbc_crc_frame_of_24_bits),
    TLIB_CASE(12, async_moves_only_in_the_main_function),
    TLIB_CASE(12, higher_priority_job_goes_first),
    TLIB_CASE(12, interruptible_sequence_lets_a_higher_job_in),
    TLIB_CASE(12, non_interruptible_sequence_keeps_the_unit),
    TLIB_CASE(12, a_job_belongs_to_one_pending_sequence),
    TLIB_CASE(12, cancel_a_queued_sequence),
    TLIB_CASE(12, cancel_lets_the_running_job_finish),
};

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t7-tests-test-spi-c-1 t7-tests-test-spi-c-2 t7-tests-test-spi-c-3 t7-tests-test-spi-c-4
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref`
Expected: `RESULT (aurix, reference): 225/232 passed` with `Step 12 · Spi: 0/7 passed` (the stubs)

- [ ] **Step 3: Add the asynchronous engine and the README section**

`README.md` (11 edits):

```markdown id=t7-readme-md-1 replace=README.md
<<<<<<< FIND
# MCAL Lab: virtual MCU + Mcu, Port, Dio, Gpt

=======
# MCAL Lab: virtual MCU + Mcu, Port, Dio, Gpt, Spi

>>>>>>> REPLACE
```

```markdown id=t7-readme-md-2 replace=README.md
<<<<<<< FIND
Tests guide you step by step. A complete reference implementation is in `mcal/reference/`. A browser dashboard shows pins, registers, interrupts and DET reports live.

Design: [docs/2026-12-06-mcal-lab-design.md](docs/2026-12-06-mcal-lab-design.md).

## What you need
=======
Tests guide you step by step. A complete reference implementation is in `mcal/reference/`. A browser dashboard shows pins, registers, interrupts and DET reports live.

Design: [docs/2026-12-06-mcal-lab-design.md](docs/2026-12-06-mcal-lab-design.md). SPI lab: [docs/2026-12-08-spi-lab-design.md](docs/2026-12-08-spi-lab-design.md).

## What you need
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-3 replace=README.md
<<<<<<< FIND
│   ├── vmcu.h, vmcu.c    time, register access hooks, interrupts, pins and board, event stream
│   ├── aurix/            regs.h (register sheet), aurix.c (behaviour), meta.c (dashboard names)
│   └── spc58/            regs.h, spc58.c, meta.c
├── det/                  Det_ReportError -> dashboard + test spy
├── mcal/
│   ├── include/          Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h, Mcal_Hw.h (provided)
│   ├── src/              YOUR drivers: skeletons with TODO comments
│   └── reference/        complete drivers, for comparison
=======
│   ├── vmcu.h, vmcu.c    time, register access hooks, interrupts, pins and board, event stream
│   ├── aurix/            regs.h (register sheet), aurix.c (behaviour), meta.c (dashboard names)
│   ├── spc58/            regs.h, spc58.c, meta.c
│   └── spi_wire.c, dev_sbc.c, dev_eeprom.c   the SPI bus and the two chips on it
├── devices/              SPI variants: sbc/SBC-*.json, eeprom/EE-*.json, mcu/<flavour>-*.json (board wiring)
├── det/                  Det_ReportError -> dashboard + test spy
├── mcal/
│   ├── include/          Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h, Spi.h, Mcal_Hw.h (provided)
│   ├── src/              YOUR drivers: skeletons with TODO comments
│   └── reference/        complete drivers, for comparison
>>>>>>> REPLACE
```

````markdown id=t7-readme-md-4 replace=README.md
<<<<<<< FIND
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, dashboard.mjs, dashboard.html
```

=======
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, variants.py, dashboard.mjs, dashboard.html
```

>>>>>>> REPLACE
````

```markdown id=t7-readme-md-5 replace=README.md
<<<<<<< FIND
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |

Background notes for each step: [MCAL in the BSW layers](../01_classic_platform/02_bsw_layers.md#4-mcal--the-hardware-floor). The SWS chapters are named at the top of each skeleton file.
=======
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI, CS0 and CS1 (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect`. The values are in `devices/mcu/<variant>.json` | `config/<flavour>/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the SBC's `DEV_ID` | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 11 | Channels and jobs: IB and EB buffers, several channels in one CS window, default data; write and read the EEPROM; 24-bit SBC frames (on SPC58 two DSPI frames) | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 12 | Asynchronous polling: `Spi_AsyncTransmit`, `Spi_MainFunction_Handling`, job priorities, interruptible sequences, `Spi_Cancel`, notifications | `Spi.c` | Spi |

Background notes for each step: [MCAL in the BSW layers](../01_classic_platform/02_bsw_layers.md#4-mcal--the-hardware-floor). The SWS chapters are named at the top of each skeleton file.
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-6 replace=README.md
<<<<<<< FIND
A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

## Register sheet: SPC58-style

=======
A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

**QSPI0** (master only; fQSPI is fixed by the MCU variant):

| Register | Meaning |
|---|---|
| `GLOBALCON` | `EN` 24 runs the unit, `MS` 26:25 = 0 master, `TQ` 7:0 time quantum |
| `ECONz` | per CS line z: `Q` 5:0, `A` 7:6, `B` 9:8, `C` 11:10 (SCLK = fQSPI / ((TQ+1)(Q+1)(A+B+C+1))), `CPH` 12 = 1 latches on the leading edge (SPI CPHA 0), `CPOL` 13 |
| `SSOC` | `AOLz` bit z = CS z active high, `OENz` bit 16+z = the unit drives CS z |
| `PISEL.MRIS` | 2:0: which pin is MISO |
| `BACONENTRY` | one frame's format: `LAST` 0, `IDLE` 6:4, `LEAD` 12:10, `TRAIL` 18:16 (each +1 units of (Q+1) clocks), `MSB` 21, `DL` 27:23 = bits − 1, `CS` 31:28 |
| `DATAENTRY` | the frame's data, written after its BACON entry |
| `RXEXIT` | the oldest reply |
| `STATUS`, `FLAGSCLEAR` | `TXF` 9, `RXF` 10, `PT1F` 11 (end of a LAST frame), RX level 20:18, TX level 26:24; write flags to `FLAGSCLEAR` to clear them |

## Register sheet: SPC58-style

>>>>>>> REPLACE
```

```markdown id=t7-readme-md-7 replace=README.md
<<<<<<< FIND
| `MC_ME_GS` | `S_MTRANS` is 1 for 10 µs during the change; `S_SYSCLK` is the clock in use |

## Configuration

=======
| `MC_ME_GS` | `S_MTRANS` is 1 for 10 µs during the change; `S_SYSCLK` is the clock in use |

**DSPI_0** (master only; fPER of the SPI is fixed by the MCU variant):

| Register | Meaning |
|---|---|
| `MCR` | `MSTR` 31, `PCSISn` 16+n inactive CS level (1 = high), `MDIS` 14, `CLR_TXF` 11, `CLR_RXF` 10, `HALT` 0. Reset: `MDIS` and `HALT` set |
| `CTAR0/1` | `DBR` 31, `FMSZ` 30:27 = bits − 1 (4..16 bits), `CPOL` 26, `CPHA` 25, `LSBFE` 24, `PCSSCK` 23:22, `PASC` 21:20, `PDT` 19:18, `PBR` 17:16, `CSSCK` 15:12, `ASC` 11:8, `DT` 7:4, `BR` 3:0. SCK = fPER × (1+DBR) / (PBR × BR) |
| `PUSHR` | one frame: `CONT` 31 keeps CS asserted, `CTAS` 30:28, `PCSn` 16+n asserts CS n, `TXDATA` 15:0 |
| `POPR` | the oldest reply |
| `SR` | `TCF` 31, `RFDF` 17 (write 1 to clear), `TXCTR` 15:12, `RXCTR` 7:4 |
| `SIUL2_IMCR[40]` | lab index of the DSPI_0 SIN input: `SSS` 3:0 picks the MISO pin |

## Configuration

>>>>>>> REPLACE
```

```markdown id=t7-readme-md-8 replace=README.md
<<<<<<< FIND
| Dio | `DioConfig/DioPort`: `DioPortId`, then `DioChannel` (`DioChannelId` = pin inside the port) and `DioChannelGroup` (`DioPortMask`, `DioPortOffset`) |
| Gpt | `GptChannelConfigSet/GptChannelConfiguration`: `GptChannelId`, `GptChannelMode`, `GptChannelTickFrequency`, `GptChannelTickValueMax`, `GptNotification`, lab `GptHwChannel` (STM0_CMP0..STM1_CMP1 or PIT_CH0..PIT_CH3) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: AURIX P00 and P33 pins have ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.
=======
| Dio | `DioConfig/DioPort`: `DioPortId`, then `DioChannel` (`DioChannelId` = pin inside the port) and `DioChannelGroup` (`DioPortMask`, `DioPortOffset`) |
| Gpt | `GptChannelConfigSet/GptChannelConfiguration`: `GptChannelId`, `GptChannelMode`, `GptChannelTickFrequency`, `GptChannelTickValueMax`, `GptNotification`, lab `GptHwChannel` (STM0_CMP0..STM1_CMP1 or PIT_CH0..PIT_CH3) |
| Spi | `SpiGeneral`: `SpiLevelDelivered` (2), `SpiChannelBuffersAllowed` (2 = IB and EB), `SpiInterruptibleSeqAllowed`, `SpiHwStatusApi`, `SpiCancelApi`. `SpiDriver`: lab `SpiLabModuleClockHz`, lab `SpiLabMisoSelect`, then `SpiExternalDevice` (`SpiHwUnit`, `SpiCsIdentifier` CS0/CS1, `SpiBaudrate`, `SpiCsPolarity`, `SpiDataShiftEdge`, `SpiShiftClockIdleLevel`, `SpiEnableCs`, `SpiTimeClk2Cs`, lab `SpiLabTimeCs2ClkNs`, lab `SpiLabTimeCsIdleNs`), `SpiChannel` (`SpiChannelId`, `SpiChannelType` IB/EB, `SpiDataWidth`, `SpiDefaultData`, `SpiTransferStart`, `SpiIbNBuffers` or `SpiEbMaxLength`), `SpiJob` (`SpiJobId`, `SpiJobPriority` 0..3, `SpiDeviceAssignment`, `SpiChannelAssignment` repeated in order, `SpiJobEndNotification`), `SpiSequence` (`SpiSequenceId`, `SpiInterruptibleSequence`, `SpiJobAssignment` repeated in order, `SpiSeqEndNotification`) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: AURIX P00 and P33 pins have ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; and a module clock or MISO select out of range.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-9 replace=README.md
<<<<<<< FIND
| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N]` | generate the fixture config, build and run the C tests, the source checks and (step 7) `tests/test_gen.py` |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
=======
| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, (step 7) `tests/test_gen.py` and (step 8) the SPI wiring check of `config/F` against the variant set S |
| `python tools/build.py app --variant SBC-B,EE-B,aurix-2` | build the app for another SPI variant set (the MCU variant picks the flavour) |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-10 replace=README.md
<<<<<<< FIND
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.

### Differences from the design document
=======
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- SPI: one unit (QSPI0 or DSPI_0), master only, two CS lines, no DMA and no interrupts yet (milestone 3). The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0; DSPI has no EOQ queues and no continuous SCK.

### Differences from the design document
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-11 replace=README.md
<<<<<<< FIND
- The event stream also has `meta` (register and pin names), `clock`, `switch` and `end` events.
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.

## References (public)

- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM and SCU/CCU chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME and MC_CGM chapters.
=======
- The event stream also has `meta` (register and pin names), `clock`, `switch` and `end` events.
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.
- Spi: `Spi_DataBufferType` is `uint32`, one element per frame (the SWS leaves frames wider than 8 bits to the implementation). A job lists its channels with repeated `SpiChannelAssignment` references. The MISO input select is the lab parameter `SpiLabMisoSelect` of `SpiDriver`, and the module clock the lab parameter `SpiLabModuleClockHz`. `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` returns `E_NOT_OK` until milestone 3. `Spi_SyncTransmit` calls no notifications and gives up on a frame after 100000 status polls (job and sequence `FAILED`). In polling mode each `Spi_MainFunction_Handling` call moves the transmission by at most one frame. `Spi_Cancel` lets the job on the unit finish, then marks the sequence `SPI_SEQ_CANCELED` without its notification.

## References (public)

- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, SPI Handler/Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM, SCU/CCU and QSPI chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME, MC_CGM and DSPI chapters.
>>>>>>> REPLACE
```

`mcal/reference/Spi.c` (10 edits):

```c id=t7-mcal-reference-spi-c-1 replace=mcal/reference/Spi.c
<<<<<<< FIND
 *
 * The engine moves one frame at a time: Spi_Hw_StartFrame puts it on the unit, Spi_Hw_FrameDone
 * reports when its reply is in. Spi_SyncTransmit waits for each frame. */
#include "Mcal_Hw.h"
#include "Det.h"
=======
 *
 * The engine moves one frame at a time: Spi_Hw_StartFrame puts it on the unit, Spi_Hw_FrameDone
 * reports when its reply is in. Spi_SyncTransmit waits for each frame; in asynchronous polling mode
 * Spi_MainFunction_Handling advances the transmission by one frame per call. */
#include "Mcal_Hw.h"
#include "Det.h"
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-2 replace=mcal/reference/Spi.c
<<<<<<< FIND
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];
static Spi_CurrentType       s_cur;
static boolean               s_sync;                                 /* Spi_SyncTransmit is running */
=======
static Spi_JobResultType     s_jobResult[SPI_LAB_MAX_JOBS];
static Spi_SeqResultType     s_seqResult[SPI_LAB_MAX_SEQUENCES];
static uint8                 s_seqNext[SPI_LAB_MAX_SEQUENCES];      /* next job position of a pending sequence */
static boolean               s_seqCancel[SPI_LAB_MAX_SEQUENCES];
static uint8                 s_queue[SPI_LAB_MAX_SEQUENCES];        /* pending sequences, in the order they were started */
static uint8                 s_queueCount;
static Spi_CurrentType       s_cur;
static boolean               s_sync;                                 /* Spi_SyncTransmit is running */
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-3 replace=mcal/reference/Spi.c
<<<<<<< FIND
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
=======
}

/* ---------------------------------------------------------------- asynchronous queue */
static boolean seq_pending(uint8 seq)
{
    uint8 i;
    for (i = 0u; i < s_queueCount; i++) if (s_queue[i] == seq) return TRUE;
    return FALSE;
}

static void dequeue(uint8 seq)
{
    uint8 i, j = 0u;
    for (i = 0u; i < s_queueCount; i++) if (s_queue[i] != seq) s_queue[j++] = s_queue[i];
    s_queueCount = j;
}

/* the job that gets the unit next: a started non-interruptible sequence keeps it; otherwise the
 * highest job priority among the next jobs of the pending sequences, the earliest started on a tie */
static uint8 pick_sequence(uint8 last)
{
    uint8 i, best = NONE;
    if (last != NONE && seq_pending(last) && !s_cfg->Sequences[last].Interruptible) return last;
    for (i = 0u; i < s_queueCount; i++) {
        uint8 q = s_queue[i];
        const Spi_SequenceConfigType *sq = &s_cfg->Sequences[q];
        if (best == NONE || s_cfg->Jobs[sq->Jobs[s_seqNext[q]]].Priority >
                            s_cfg->Jobs[s_cfg->Sequences[best].Jobs[s_seqNext[best]]].Priority) {
            best = q;
        }
    }
    return best;
}

/* job end in asynchronous mode: results, notifications, next job of the sequence */
static void end_async_job(void)
{
    uint8 seq = s_cur.seq;
    const Spi_SequenceConfigType *sq = &s_cfg->Sequences[seq];
    const Spi_JobConfigType *job = &s_cfg->Jobs[s_cur.job];
    s_jobResult[s_cur.job] = SPI_JOB_OK;
    s_cur.seq = NONE;
    if (job->EndNotification != NULL_PTR) job->EndNotification();
    s_seqNext[seq]++;
    if (s_seqCancel[seq]) {
        uint8 j;
        for (j = s_seqNext[seq]; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;   /* never sent */
        s_seqResult[seq] = SPI_SEQ_CANCELED;
        dequeue(seq);
    } else if (s_seqNext[seq] >= sq->JobCount) {
        s_seqResult[seq] = SPI_SEQ_OK;
        dequeue(seq);
        if (sq->EndNotification != NULL_PTR) sq->EndNotification();
    }
}

/* starts the next queued job; returns once its first frame is on the unit (or the job was empty) */
static void start_next_job(uint8 last)
{
    while (s_queueCount > 0u) {
        uint8 seq = pick_sequence(last);
        begin_job(seq, s_cfg->Sequences[seq].Jobs[s_seqNext[seq]]);
        if (seek_frame()) { start_frame(); return; }
        end_async_job();   /* a job whose EB channels are all empty sends nothing */
        last = seq;
    }
}

/* ---------------------------------------------------------------- API */
void Spi_Lab_Reset(void)
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-4 replace=mcal/reference/Spi.c
<<<<<<< FIND
    }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) s_seqResult[i] = SPI_SEQ_OK;
    s_cur.seq = NONE;
    s_sync = FALSE;
=======
    }
    for (i = 0u; i < SPI_LAB_MAX_JOBS; i++) s_jobResult[i] = SPI_JOB_OK;
    for (i = 0u; i < SPI_LAB_MAX_SEQUENCES; i++) {
        s_seqResult[i] = SPI_SEQ_OK;
        s_seqCancel[i] = FALSE;
    }
    s_queueCount = 0u;
    s_cur.seq = NONE;
    s_sync = FALSE;
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-5 replace=mcal/reference/Spi.c
<<<<<<< FIND
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    if (s_sync) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    s_sync = TRUE;
=======
    if (!check_init(SPI_SID_SYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    if (s_sync || s_queueCount > 0u) { report(SPI_SID_SYNC_TRANSMIT, SPI_E_SEQ_IN_PROCESS); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    s_sync = TRUE;
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-6 replace=mcal/reference/Spi.c
<<<<<<< FIND
Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    if (!check_init(SPI_SID_ASYNC_TRANSMIT)) return E_NOT_OK;
    (void)Sequence;
    return E_NOT_OK;   /* step 12 */
}

=======
Std_ReturnType Spi_AsyncTransmit(Spi_SequenceType Sequence)
{
    const Spi_SequenceConfigType *sq;
    uint8 i, j, k;
    if (!check_init(SPI_SID_ASYNC_TRANSMIT)) return E_NOT_OK;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_PARAM_SEQ); return E_NOT_OK; }
    sq = &s_cfg->Sequences[Sequence];
    if (seq_pending(Sequence)) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING); return E_NOT_OK; }
    for (i = 0u; i < s_queueCount; i++) {   /* a job may belong to only one pending sequence */
        const Spi_SequenceConfigType *other = &s_cfg->Sequences[s_queue[i]];
        for (j = 0u; j < sq->JobCount; j++) {
            for (k = 0u; k < other->JobCount; k++) {
                if (sq->Jobs[j] == other->Jobs[k]) { report(SPI_SID_ASYNC_TRANSMIT, SPI_E_SEQ_PENDING); return E_NOT_OK; }
            }
        }
    }
    s_seqResult[Sequence] = SPI_SEQ_PENDING;
    s_seqNext[Sequence] = 0u;
    s_seqCancel[Sequence] = FALSE;
    for (j = 0u; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_QUEUED;
    s_queue[s_queueCount++] = Sequence;
    return E_OK;
}

>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-7 replace=mcal/reference/Spi.c
<<<<<<< FIND
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return s_sync ? SPI_BUSY : SPI_IDLE;
}

=======
{
    if (s_cfg == NULL_PTR) return SPI_UNINIT;
    return (s_sync || s_queueCount > 0u) ? SPI_BUSY : SPI_IDLE;
}

>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-8 replace=mcal/reference/Spi.c
<<<<<<< FIND
{
    if (!check_init(SPI_SID_CANCEL)) return;
    (void)Sequence;   /* step 12 */
}

=======
{
    if (!check_init(SPI_SID_CANCEL)) return;
    if (Sequence >= s_cfg->SequenceCount) { report(SPI_SID_CANCEL, SPI_E_PARAM_SEQ); return; }
    if (!seq_pending(Sequence)) return;
    if (s_cur.seq == Sequence) {   /* the job on the unit finishes; the sequence stops after it */
        s_seqCancel[Sequence] = TRUE;
    } else {
        const Spi_SequenceConfigType *sq = &s_cfg->Sequences[Sequence];
        uint8 j;
        for (j = s_seqNext[Sequence]; j < sq->JobCount; j++) s_jobResult[sq->Jobs[j]] = SPI_JOB_OK;
        s_seqResult[Sequence] = SPI_SEQ_CANCELED;
        dequeue(Sequence);
    }
}

>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-9 replace=mcal/reference/Spi.c
<<<<<<< FIND
{
    if (!check_init(SPI_SID_SET_ASYNC_MODE)) return E_NOT_OK;
    if (Mode != SPI_POLLING_MODE) return E_NOT_OK;   /* lab: interrupt mode arrives with milestone 3 */
    s_mode = Mode;
=======
{
    if (!check_init(SPI_SID_SET_ASYNC_MODE)) return E_NOT_OK;
    if (s_queueCount > 0u) return E_NOT_OK;          /* not while an asynchronous transmission runs */
    if (Mode != SPI_POLLING_MODE) return E_NOT_OK;   /* lab: interrupt mode arrives with milestone 3 */
    s_mode = Mode;
>>>>>>> REPLACE
```

```c id=t7-mcal-reference-spi-c-10 replace=mcal/reference/Spi.c
<<<<<<< FIND
void Spi_MainFunction_Handling(void)
{
    /* step 12 */
}
=======
void Spi_MainFunction_Handling(void)
{
    if (s_cfg == NULL_PTR || s_mode != SPI_POLLING_MODE || s_sync) return;
    if (s_cur.seq != NONE) {
        Spi_DataBufferType rx = 0u;
        if (!Spi_Hw_FrameDone(&rx)) return;   /* the frame is still on the wire */
        if (finish_frame(rx)) { start_frame(); return; }
        {
            uint8 last = s_cur.seq;
            end_async_job();
            start_next_job(last);
        }
        return;
    }
    start_next_job(NONE);
}
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t7-readme-md-1 t7-readme-md-2 t7-readme-md-3 t7-readme-md-4 t7-readme-md-5 t7-readme-md-6 t7-readme-md-7 t7-readme-md-8
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t7-readme-md-9 t7-readme-md-10 t7-readme-md-11 t7-mcal-reference-spi-c-1 t7-mcal-reference-spi-c-2 t7-mcal-reference-spi-c-3 t7-mcal-reference-spi-c-4 t7-mcal-reference-spi-c-5
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1b-plan.md . t7-mcal-reference-spi-c-6 t7-mcal-reference-spi-c-7 t7-mcal-reference-spi-c-8 t7-mcal-reference-spi-c-9 t7-mcal-reference-spi-c-10
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 12 · Spi: 7/7 passed`, then `RESULT (aurix, reference): 232/232 passed` and `RESULT (spc58, reference): 233/233 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_spi.c README.md mcal/reference/Spi.c
git commit -m "feat(mcal-lab): add asynchronous Spi polling with priorities, interruptible sequences and cancel (step 12)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 8: Final verification

**Files:** none changed.

- [ ] **Step 1: Reference builds, both flavours**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 232/232 passed` and `RESULT (spc58, reference): 233/233 passed`.

- [ ] **Step 2: Learner builds**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: `RESULT (aurix): 163/232 passed` and `RESULT (spc58): 164/233 passed`. The new failures are exactly the step 8 check and the 22 Spi cases of steps 9–12 (step 0 Spi passes).

- [ ] **Step 3: Dashboard and a non-default variant**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `17/17 passed` on both.

Run: `python tools/build.py test --ref --variant SBC-A,EE-A,aurix-2 --step 8`
Expected: `PASS  [8] Src   config_routes_the_spi_pins_of_the_variant` (with `--ref` the fixture is checked against the default set, whatever `--variant` says).

- [ ] **Step 4: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output, apart from files that were untracked before Task 1.

## What comes next

Milestone 2 (separate plan): chip datasheets for each variant and a configuration checker that compares the generated configuration (and a built image or a register snapshot) with the datasheets of the chosen variant set; seeded random variant sets for exercises. Milestone 3: interrupt and DMA modes (`Spi_SetAsyncMode(SPI_INTERRUPT_MODE)`), bus-load measurement and the dashboard's SPI views.
