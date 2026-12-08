# Real-board track R1: TCAN2451-Q1 chip model — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a simulated TI TCAN2451-Q1 system basis chip (`vmcu/dev_tcan2451.c`) on the existing SPI wire: exact SPI frames (one-byte, two-byte, CRC), the register table with reset values, Standby/Normal/Sleep/Restart, the timeout and window watchdog with its lock rules, the interrupt flags and nINT, and a wake test hook. It is tested by its own C suite and changes nothing a learner sees.

**Architecture:** The chip is a `SpiWire_Slave` (callbacks `select`, `rx`, `tx`, `nextEvent`, `processEvent`) kept in static storage; `DevTcan_Init()` returns it and the tests attach it to CS0 of the SPI test bench. The register file is a 128-byte array initialised from a reset-value table; a few addresses have behaviour (SPI_CONFIG, CRC, SBC_CONFIG, the watchdog registers, the W1C interrupt flags). Timed behaviour (Restart end, watchdog deadlines) runs through `nextEvent`/`processEvent` on the simulator clock. Sleep with VCC1 off calls the new `Vmcu_PowerOff`; a watchdog error past the limit calls `Vmcu_ExternalReset`.

**Tech Stack:** C99 and clang (the lab's `tools/build.py`); the `tlib` test harness. No Python, Node or dashboard changes.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-08-tcan2451-model-design.md` (commit 7c69a2d). Source: TI datasheet SLLSFO8C, `D:\Embedded\datasheet\SBC\tcan2451-q1.pdf`; section numbers (§) in code comments are that datasheet's.

**How this plan was made:** the model and its tests were built and run in three stages before the plan was written, and the plan was then replayed from a clean copy of the lab (at 7c69a2d) with the block tool. With the blocks exactly as given, each step prints the "Expected" lines below; at the end the reference builds pass `RESULT (aurix, reference): 320/320 passed` and `RESULT (spc58, reference): 321/321 passed`, your drivers `RESULT (aurix): 251/320 passed` and `RESULT (spc58): 252/321 passed` (the same 69 failures as before: step 8 and Spi steps 9–12), and the dashboard `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`. If your result differs from an "Expected" line, the transcription differs from the plan: compare before changing code.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`. Start from a clean working tree at 7c69a2d (untracked files outside the paths below do not matter; never add `.claude/` or `docs/port-debug-cheatsheet.*`).
- C99, compiled by the lab's `tools/build.py` with clang. No new tools, no Python or Node changes.
- Unchanged: the LSBC and LEE25 models (`vmcu/dev_sbc.c`, `vmcu/dev_eeprom.c`), the bench (`Vmcu_SetSpiBench`), the variant files, steps 8–12, the generator, the datasheet pages, the dashboard.
- The chip follows SLLSFO8C. Where the datasheet is silent the model's assumption is listed in the README (Task 4). Code comments cite datasheet sections; copy no datasheet prose.
- The test suite is `Suite_Tcan2451`, named `Tcan2451`, step 0, in both flavours; it is placed after `dev_sbc` in `SUITE_ORDER`.
- Text files use LF line endings (the block tool writes LF). `README.md` and the spec contain UTF-8 characters (§, ×, –, ↔): keep the files UTF-8.
- Commit messages: English, `feat(mcal-lab): ...` or `docs(mcal-lab): ...`, ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec (decided while pre-building)

- **Restart counter overflow goes to Sleep**, not Standby: §8.4.4 says a restart counter past its limit sends the device to fail-safe or Sleep, and fail-safe is out of scope. Task 4 corrects the spec.
- **Table 8-16 is used as printed**, including the uneven WD_TIMER = 011b row and the 20240 ms entry; reserved entries run as 256 ms. The README and the spec say so (Task 4).
- **`DevTcan_Crc8(poly, data, n)`** takes a byte array and its length (the spec wrote `(poly, a, b)`); Task 4 corrects the spec.
- A write other than FFh to WD_INPUT_TRIG (15h) is ignored. SBC_CONFIG reads back the current mode in SBC_MODE_SEL (Restart reads as Standby).
- A watchdog error that restarts the chip gives two warnings (the error and the restart); the tests check INT_1.WD and the reset count instead of counting warnings there.
- Two tests pass before their feature exists, as guards: `wake_is_ignored_outside_sleep` (Task 2) and `normal_window_open_trigger_is_good` (Task 3). They are in the counts below.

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
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `vmcu/dev_tcan2451.h` | register addresses and bits, mode and wake constants, the model's API | 1 |
| `vmcu/dev_tcan2451.c` | the chip: SPI frames and CRC, registers, modes, watchdog, interrupts, wake hook | 1, 2, 3 |
| `vmcu/vmcu.h`, `vmcu/vmcu.c` | `Vmcu_PowerOff` and `Vmcu_PowerOffCount` | 2 |
| `tools/build.py` | `dev_tcan2451` in `SUITE_ORDER` | 1 |
| `tests/test_dev_tcan2451.c` | the `Tcan2451` suite | 1, 2, 3 |
| `README.md` | the model's assumptions and the datasheet's mode-register inconsistency | 4 |
| `docs/2026-12-08-tcan2451-model-design.md` | corrections found while building | 4 |

---
### Task 1: SPI frames, registers and interrupts

**Files:**
- Create: `vmcu/dev_tcan2451.h`, `vmcu/dev_tcan2451.c`
- Modify: `tools/build.py` (`SUITE_ORDER`)
- Test: `tests/test_dev_tcan2451.c` (create)

**Interfaces:**
- Consumes: `SpiWire_Slave` and `SpiWire_Transfer` (`vmcu/spi_wire.h`); `SPIWIRE_VIOL_*` flags; `Vmcu_Now`, `Vmcu_Warnf`, `Vmcu_WarnCount`, `Vmcu_Reset` (`vmcu/vmcu.h`); `SpiTest_Bench`, `SpiTest_RoutePins` (`tests/spi_test.h`); `tlib` (`TLIB_CASE`, `EXPECT_EQ`, `EXPECT_TRUE`).
- Produces: `const SpiWire_Slave *DevTcan_Init(void)`, `uint8_t DevTcan_Reg(uint8_t addr)`, `uint8_t DevTcan_Mode(void)`, `int DevTcan_Vcc1On(void)`, `int DevTcan_Nint(void)`, `uint8_t DevTcan_Crc8(uint8_t poly, const uint8_t *data, unsigned n)`, `void DevTcan_InjectWake(uint8_t source)` (a stub until Task 2), the `TCAN_REG_*`, `TCAN_MODE_*`, `TCAN_WAKE_*` and bit constants of `vmcu/dev_tcan2451.h` (the final header: Tasks 2 and 3 do not change it). Test helpers `xfer`, `xfer_gap`, `tcan`, `RD(a)`, `WR(a, d)`, `MODE(m)`, `MS`, `crc_frame`, `clear_pwron`, `trigger` in the test file.

This stage covers the SPI layer: frame lengths for one-byte, two-byte and CRC mode, the reply (INT_GLOBAL, then read data or the previous content), CRC 2Fh and 1Dh, SPIERR and CRCERR, the dead SPI after CRC with two-byte mode, SPI modes 0–3, the timing limits, the reset-value table, W1C flags, INT_GLOBAL and nINT, and Standby ↔ Normal through SBC_MODE_SEL. Sleep, Restart and the watchdog come in Tasks 2 and 3; the stage's `nextEvent` reports no event.

- [ ] **Step 1: Write the failing tests**

`tests/test_dev_tcan2451.c`:

```c id=t1-tests-test-dev-tcan2451-c create=tests/test_dev_tcan2451.c
/* test_dev_tcan2451.c - step 0: the TCAN2451-Q1 SBC on CS0, driven straight through the wire.
 * Section numbers are those of the TI datasheet SLLSFO8C. */
#include "spi_test.h"
#include "dev_tcan2451.h"
#include <string.h>

static Vmcu_SpiBench s_bench;
static uint8_t  s_cpol, s_cpha;                     /* the master's SPI mode */
static uint32_t s_halfNs, s_leadNs, s_trailNs;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
    SpiWire_Attach(0u, DevTcan_Init());
    s_cpol = s_cpha = 0u;
    s_halfNs = 250u;                                /* 2 MHz: inside both SCLK limits */
    s_leadNs = s_trailNs = 300u;
}

/* one window of `bits` on CS0, then CS high for gapNs; returns MISO */
static uint32_t xfer_gap(uint32_t word, uint8_t bits, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.cpol = s_cpol;
    f.cpha = s_cpha;
    f.bits = bits;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = s_halfNs;
    f.leadNs = s_leadNs;
    f.trailNs = s_trailNs;
    f.startNs = Vmcu_Now();
    f.mosi = word;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(gapNs);
    return w;
}

static uint32_t xfer(uint32_t word, uint8_t bits) { return xfer_gap(word, bits, 2000u); }
static uint32_t tcan(uint32_t word) { return xfer(word, 16u); }

/* 16-bit frames: ADDRESS[6:0] R/W, data (8.3.9) */
#define RD(a)    ((uint32_t)(a) << 9)
#define WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))
#define MODE(m)  (0x82u | ((m) << TCAN_MODE_SEL_SHIFT))   /* SBC_CONFIG reset bits 0x86 with another SBC_MODE_SEL */

static uint32_t crc_frame(uint8_t poly, uint16_t frame16)
{
    uint8_t d[2];
    d[0] = (uint8_t)(frame16 >> 8);
    d[1] = (uint8_t)frame16;
    return ((uint32_t)frame16 << 8) | DevTcan_Crc8(poly, d, 2u);
}

static void clear_pwron(void) { (void)tcan(WR(TCAN_REG_INT_2, TCAN_INT2_PWRON)); }

/* ---------------------------------------------------------------- frame (8.3.9, 9.1.1) */
static void device_id_reads_c2451(void)
{
    static const uint8_t id[5] = { 0x43u, 0x32u, 0x34u, 0x35u, 0x31u };
    uint8_t i;
    for (i = 0u; i < 5u; i++) EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID + i)) & 0xFFu, id[i]);
    EXPECT_EQ(tcan(RD(TCAN_REG_REV_ID)) & 0xF0u, 0x20u);
}

static void reply_starts_with_int_global(void)
{
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x2000u);   /* PWRON in INT_2: INT_GLOBAL bit 5 */
    clear_pwron();
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x0000u);
}

static void write_returns_the_previous_content(void)
{
    clear_pwron();
    EXPECT_EQ(tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au)), 0x0000u);
    EXPECT_EQ(tcan(WR(TCAN_REG_SCRATCH_PAD, 0xA5u)), 0x005Au);
    EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x00A5u);
}

static void two_byte_mode_uses_address_and_address_plus_one(void)
{
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    EXPECT_EQ(xfer((WR(TCAN_REG_SCRATCH_PAD, 0x11u) << 8) | 0x22u, 24u), 0x000004u);   /* 0Fh = 00h, 10h = 04h */
    EXPECT_EQ(DevTcan_Reg(0x10u), 0x22u);
    EXPECT_EQ(xfer(RD(TCAN_REG_SCRATCH_PAD) << 8, 24u), 0x001122u);
}

static void wrong_bit_count_is_ignored_and_sets_spierr(void)
{
    (void)xfer(WR(TCAN_REG_SCRATCH_PAD, 0x77u) >> 1, 15u);
    (void)xfer(WR(TCAN_REG_SCRATCH_PAD, 0x77u) << 1, 17u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void read_only_registers_ignore_writes(void)
{
    (void)tcan(WR(TCAN_REG_DEVICE_ID, 0x00u));
    (void)tcan(WR(TCAN_REG_INT_GLOBAL, 0x00u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_DEVICE_ID), 0x43u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2);
    EXPECT_EQ(tcan(RD(0x1Du)) & 0xFFu, 0x00u);          /* no register at 1Dh */
}

/* ---------------------------------------------------------------- CRC (8.3.9.1) */
static void crc_check_values_match_the_datasheet(void)
{
    static const uint8_t check[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    EXPECT_EQ(DevTcan_Crc8(0x2Fu, check, 9u), 0xDFu);   /* Table 8-5 */
    EXPECT_EQ(DevTcan_Crc8(0x1Du, check, 9u), 0x4Bu);   /* Table 8-6 */
}

static void crc_frames_are_accepted(void)
{
    uint8_t d[2];
    clear_pwron();
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x5Au)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x5Au);
    d[0] = 0x00u;                                       /* INT_GLOBAL */
    d[1] = 0x5Au;
    EXPECT_EQ(xfer(crc_frame(0x2Fu, (uint16_t)RD(TCAN_REG_SCRATCH_PAD)), 24u), 0x005A00u | DevTcan_Crc8(0x2Fu, d, 2u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), 0x00u);
}

static void bad_crc_sets_crcerr_and_writes_nothing(void)
{
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x5Au)) ^ 1u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR);
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x5Au));       /* 16 bits while CRC is on: SPIERR */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR | TCAN_INT3_SPIERR);
}

static void j1850_polynomial_is_selectable(void)
{
    (void)tcan(WR(TCAN_REG_CRC_POLY_SET, TCAN_CRC_POLY_J1850));
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x11u)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_CRCERR);
    (void)xfer(crc_frame(0x1Du, (uint16_t)WR(TCAN_REG_SCRATCH_PAD, 0x22u)), 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x22u);
}

static void crc_with_two_byte_mode_stops_the_spi_until_reset(void)
{
    (void)tcan(WR(TCAN_REG_CRC_CNTL, TCAN_CRC_EN));
    (void)xfer(crc_frame(0x2Fu, (uint16_t)WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT)), 24u);
    EXPECT_EQ(xfer(RD(TCAN_REG_SCRATCH_PAD) << 8, 24u), 0xFFFFFFu);   /* SDO undriven: the MISO pull-up */
    (void)xfer((WR(TCAN_REG_SCRATCH_PAD, 0x33u) << 8) | 0x44u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    SpiWire_Attach(0u, DevTcan_Init());                 /* a power cycle recovers */
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)), 0x2043u);
}

/* ---------------------------------------------------------------- SPI modes and timing (9.1.3, 6.9) */
static void spi_mode_follows_spi_config(void)
{
    uint8_t m;
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x96u));
    for (m = 1u; m < 4u; m++) {
        (void)tcan(WR(TCAN_REG_SPI_CONFIG, m));         /* sent in the old mode, applies from the next window */
        s_cpol = (uint8_t)(m >> 1);
        s_cpha = (uint8_t)(m & 1u);
        EXPECT_EQ(tcan(RD(TCAN_REG_SCRATCH_PAD)), 0x0096u);
    }
}

static void the_old_mode_no_longer_reads(void)
{
    clear_pwron();
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x96u));
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, 1u));            /* mode 1; the master stays in mode 0 */
    EXPECT_TRUE(tcan(RD(TCAN_REG_SCRATCH_PAD)) != 0x0096u);
}

static void sclk_above_4_mhz_sets_spierr(void)
{
    s_halfNs = 100u;                                    /* 5 MHz */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void two_byte_mode_allows_2_mhz_only(void)
{
    (void)tcan(WR(TCAN_REG_SPI_CONFIG, TCAN_SPI_BYTE_CNT));
    s_halfNs = 200u;                                    /* 2.5 MHz: fine in one-byte mode, too fast here */
    (void)xfer((WR(TCAN_REG_SCRATCH_PAD, 0x11u) << 8) | 0x22u, 24u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void short_cs_setup_or_hold_sets_spierr(void)
{
    s_leadNs = 50u;                                     /* tnCSS 100 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    s_leadNs = 300u;
    s_trailNs = 50u;                                    /* tnCSH 100 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x34u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static void short_cs_disable_time_sets_spierr(void)
{
    (void)xfer_gap(RD(TCAN_REG_DEVICE_ID), 16u, 20u);  /* tnCSD 50 ns */
    (void)tcan(WR(TCAN_REG_SCRATCH_PAD, 0x12u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_SCRATCH_PAD), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

/* ---------------------------------------------------------------- modes (8.4) */
static void power_up_is_standby_with_pwron(void)
{
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_2), TCAN_INT2_PWRON);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_SBC_CONFIG) & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT, TCAN_MODE_SEL_STANDBY);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
}

static void standby_normal_standby(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_NORMAL);
    EXPECT_EQ(tcan(RD(TCAN_REG_SBC_CONFIG)) & 0xFFu, 0x8Au);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
}

/* ---------------------------------------------------------------- interrupts (8.3.8, 9.1.63-) */
static void flags_clear_by_writing_one(void)
{
    (void)xfer(0x1u, 15u);                              /* SPIERR */
    (void)tcan(WR(TCAN_REG_INT_3, TCAN_INT3_CRCERR));   /* another bit: no effect */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2 | TCAN_GLOBAL_INT_3);
    (void)tcan(WR(TCAN_REG_INT_3, TCAN_INT3_SPIERR));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), 0x00u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_GLOBAL), TCAN_GLOBAL_INT_2);
}

static void nint_follows_the_enabled_flags(void)
{
    EXPECT_EQ(DevTcan_Nint(), 0);                       /* PWRON, enabled in INT_EN_2 */
    clear_pwron();
    EXPECT_EQ(DevTcan_Nint(), 1);
    (void)xfer(0x1u, 15u);                              /* SPIERR, enabled in INT_EN_3 */
    EXPECT_EQ(DevTcan_Nint(), 0);
    (void)tcan(WR(TCAN_REG_INT_EN_3, 0x7Eu));           /* SPIERR_EN off */
    EXPECT_EQ(DevTcan_Nint(), 1);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3), TCAN_INT3_SPIERR);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, device_id_reads_c2451),
    TLIB_CASE(0, reply_starts_with_int_global),
    TLIB_CASE(0, write_returns_the_previous_content),
    TLIB_CASE(0, two_byte_mode_uses_address_and_address_plus_one),
    TLIB_CASE(0, wrong_bit_count_is_ignored_and_sets_spierr),
    TLIB_CASE(0, read_only_registers_ignore_writes),
    TLIB_CASE(0, crc_check_values_match_the_datasheet),
    TLIB_CASE(0, crc_frames_are_accepted),
    TLIB_CASE(0, bad_crc_sets_crcerr_and_writes_nothing),
    TLIB_CASE(0, j1850_polynomial_is_selectable),
    TLIB_CASE(0, crc_with_two_byte_mode_stops_the_spi_until_reset),
    TLIB_CASE(0, spi_mode_follows_spi_config),
    TLIB_CASE(0, the_old_mode_no_longer_reads),
    TLIB_CASE(0, sclk_above_4_mhz_sets_spierr),
    TLIB_CASE(0, two_byte_mode_allows_2_mhz_only),
    TLIB_CASE(0, short_cs_setup_or_hold_sets_spierr),
    TLIB_CASE(0, short_cs_disable_time_sets_spierr),
    TLIB_CASE(0, power_up_is_standby_with_pwron),
    TLIB_CASE(0, standby_normal_standby),
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
};

const Tlib_Suite Suite_Tcan2451 = { "Tcan2451", setup, s_cases, TLIB_COUNT(s_cases) };
```

`vmcu/dev_tcan2451.h`:

```c id=t1-vmcu-dev-tcan2451-h create=vmcu/dev_tcan2451.h
/* dev_tcan2451.h - vmcu-internal: the TI TCAN2451-Q1 system basis chip (datasheet SLLSFO8C).
 * Register addresses and bits used by the model and its tests; section numbers are the datasheet's. */
#ifndef DEV_TCAN2451_H
#define DEV_TCAN2451_H
#include "spi_wire.h"

/* registers (section 9.1, Table 9-1) */
#define TCAN_REG_DEVICE_ID      0x00u   /* 00h..07h: "C2451" */
#define TCAN_REG_REV_ID         0x08u
#define TCAN_REG_SPI_CONFIG     0x09u
#define TCAN_REG_CRC_CNTL       0x0Au
#define TCAN_REG_CRC_POLY_SET   0x0Bu
#define TCAN_REG_SBC_CONFIG     0x0Cu
#define TCAN_REG_VREG_CONFIG1   0x0Du
#define TCAN_REG_SCRATCH_PAD    0x0Fu
#define TCAN_REG_WD_CONFIG_1    0x13u
#define TCAN_REG_WD_CONFIG_2    0x14u
#define TCAN_REG_WD_INPUT_TRIG  0x15u
#define TCAN_REG_WD_RST_PULSE   0x16u
#define TCAN_REG_RSRT_CNTR      0x28u
#define TCAN_REG_INT_GLOBAL     0x50u
#define TCAN_REG_INT_1          0x51u
#define TCAN_REG_INT_2          0x52u
#define TCAN_REG_INT_3          0x53u
#define TCAN_REG_INT_EN_1       0x56u
#define TCAN_REG_INT_EN_2       0x57u
#define TCAN_REG_INT_EN_3       0x58u

/* SPI_CONFIG (9.1.3) */
#define TCAN_SPI_BYTE_CNT       0x08u
#define TCAN_SPI_MODE_MASK      0x03u
/* CRC_CNTL, CRC_POLY_SET (9.1.4, 9.1.5) */
#define TCAN_CRC_EN             0x01u
#define TCAN_CRC_POLY_J1850     0x01u
/* SBC_CONFIG.SBC_MODE_SEL [3:2] (9.1.6) */
#define TCAN_MODE_SEL_SHIFT     2u
#define TCAN_MODE_SEL_MASK      0x0Cu
#define TCAN_MODE_SEL_SLEEP     0u
#define TCAN_MODE_SEL_STANDBY   1u
#define TCAN_MODE_SEL_NORMAL    2u
/* VREG_CONFIG1.VCC1_CFG [7:6] (9.1.7) */
#define TCAN_VCC1_CFG_MASK      0xC0u
#define TCAN_VCC1_ON_IN_SLEEP   0x40u   /* 01b; 10b (reset) = off in Sleep */
/* WD_CONFIG_1 (9.1.13) */
#define TCAN_WD_CONFIG_SHIFT    6u      /* 00 off, 01 timeout, 10 window, 11 Q&A */
#define TCAN_WD_PRE_SHIFT       4u
#define TCAN_WD_STBY_TYPE       0x04u
#define TCAN_WD_LW_SEL_MASK     0x03u
/* WD_CONFIG_2 (9.1.14) */
#define TCAN_WD_TIMER_SHIFT     5u
#define TCAN_WD_ERR_CNT_MASK    0x1Eu
#define TCAN_WD_STBY_DIS        0x01u
#define TCAN_WD_TRIGGER         0xFFu
/* interrupt flags (9.1.63..9.1.66) */
#define TCAN_INT1_WD            0x80u
#define TCAN_INT1_CANINT        0x40u
#define TCAN_INT1_LWU           0x20u
#define TCAN_INT2_SMS           0x80u
#define TCAN_INT2_PWRON         0x40u
#define TCAN_INT3_SPIERR        0x80u
#define TCAN_INT3_CRCERR        0x10u
#define TCAN_INT3_RSRT_CNT      0x04u
#define TCAN_GLOBAL_INT_1       0x40u
#define TCAN_GLOBAL_INT_2       0x20u
#define TCAN_GLOBAL_INT_3       0x10u

/* the chip's state for tests (Restart is not an SBC_MODE_SEL value) */
#define TCAN_MODE_SLEEP         0u
#define TCAN_MODE_STANDBY       1u
#define TCAN_MODE_NORMAL        2u
#define TCAN_MODE_RESTART       3u

#define TCAN_WAKE_CAN           0u      /* CAN bus wake-up pattern: INT_1.CANINT_1 */
#define TCAN_WAKE_LOCAL         1u      /* local wake: INT_1.LWU */

const SpiWire_Slave *DevTcan_Init(void);     /* power-up: Standby, PWRON set, initial long window */
uint8_t DevTcan_Reg(uint8_t addr);           /* register as an SPI read would return it */
uint8_t DevTcan_Mode(void);                  /* TCAN_MODE_... */
int     DevTcan_Vcc1On(void);
int     DevTcan_Nint(void);                  /* level of nINT: 0 = an enabled interrupt is pending */
uint8_t DevTcan_Crc8(uint8_t poly, const uint8_t *data, unsigned n);   /* init FFh, final XOR FFh (Tables 8-5, 8-6) */
void    DevTcan_InjectWake(uint8_t source);  /* R1 test hook: a wake event while in Sleep */

#endif /* DEV_TCAN2451_H */
```

`tools/build.py` (1 edit):

```python id=t1-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND


SUITE_ORDER = ["vmcu", "spi_wire", "dev_eeprom", "dev_sbc", "dspi", "qspi", "port", "dio", "mcu", "gpt", "app", "spi"]   # exercise-step order; other files follow


=======


SUITE_ORDER = ["vmcu", "spi_wire", "dev_eeprom", "dev_sbc", "dev_tcan2451", "dspi", "qspi", "port", "dio", "mcu", "gpt", "app", "spi"]   # exercise-step order; other files follow


>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t1-tests-test-dev-tcan2451-c t1-vmcu-dev-tcan2451-h t1-tools-build-py-1
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the test build does not link (the suite calls functions that do not exist yet; the hash in the object name differs):

```text
    test_dev_tcan2451-b07629.o : error LNK2019: unresolved external symbol DevTcan_Crc8 referenced in function crc_check_values_match_the_datasheet
    test_dev_tcan2451-b07629.o : error LNK2019: unresolved external symbol DevTcan_Mode referenced in function power_up_is_standby_with_pwron
    test_dev_tcan2451-b07629.o : error LNK2019: unresolved external symbol DevTcan_Vcc1On referenced in function power_up_is_standby_with_pwron
    test_dev_tcan2451-b07629.o : error LNK2019: unresolved external symbol DevTcan_Nint referenced in function nint_follows_the_enabled_flags
    D:\Embedded\AUTOSAR\06_mcal_lab\build\aurix\tests.exe : fatal error LNK1120: 6 unresolved externals
    clang: error: linker command failed with exit code 1120 (use -v to see invocation)
```

- [ ] **Step 3: Write the model (`vmcu/dev_tcan2451.c`)**

`vmcu/dev_tcan2451.c`:

```c id=t1-vmcu-dev-tcan2451-c create=vmcu/dev_tcan2451.c
/* dev_tcan2451.c - TI TCAN2451-Q1 system basis chip, the part of it an SPI driver sees (datasheet SLLSFO8C).
 * Frame (8.3.9), MSB first: ADDRESS[6:0] R/W (1 = write), then one data byte; with BYTE_CNT = 1 two data
 * bytes (address and address + 1); with CRC_EN = 1 one data byte (00h filler on a read) and a CRC byte.
 * SDO: INT_GLOBAL during the command byte, then the read data or, on a write, the previous content.
 * A window with the wrong bit count, a bad CRC, or a broken SCLK/CS limit is ignored and sets INT_3
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby and Normal (SBC_CONFIG.SBC_MODE_SEL).
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
#include "dev_tcan2451.h"
#include <string.h>

/* reset values of the documented registers (Table 9-1, 9.1.x headers); -1 = no register */
static const int16_t s_resetValue[128] = {
    0x43, 0x32, 0x34, 0x35, 0x31, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x86, 0xA0, 0x01, 0x00,   /* 00 */
    0x04, 0x00, 0x02, 0x82, 0x60, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x28, -1,   0x00, 0x00,   /* 10 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, -1,   0x40, 0x0C, 0xF0, 0x22, -1,   0x0A, 0x00, 0x3C,   /* 20 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   /* 30 */
    0x00, -1,   -1,   -1,   0x50, 0x00, 0x1F, 0x00, -1,   -1,   -1,   -1,   -1,   0x00, 0x00, 0x00,   /* 40 */
    0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0xFF, 0x7F, 0xFE, 0xBF, 0x00, -1,   0x00, -1,   0x1F, -1,     /* 50 */
    0xC7, -1,   0xFF, -1,   -1,   0x28, -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,     /* 60 */
    -1,   -1,   -1,   -1,   -1,   -1,   -1,   -1,   0x00, 0x66, 0x66, 0x20, -1,   -1,   -1,   -1,     /* 70 */
};

static uint8_t  s_reg[128];
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
static uint8_t  s_out[2];
static uint8_t  s_badWindow;
static SpiWire_Slave s_slave;

uint8_t DevTcan_Crc8(uint8_t poly, const uint8_t *data, unsigned n)
{
    uint8_t c = 0xFFu, k;
    unsigned i;
    for (i = 0u; i < n; i++) {
        c ^= data[i];
        for (k = 0u; k < 8u; k++) c = (uint8_t)((c & 0x80u) ? (uint8_t)(c << 1) ^ poly : (uint8_t)(c << 1));
    }
    return (uint8_t)(c ^ 0xFFu);
}

static uint8_t crc_poly(void) { return (s_reg[TCAN_REG_CRC_POLY_SET] & TCAN_CRC_POLY_J1850) ? 0x1Du : 0x2Fu; }

/* the CRC of a frame: two bytes, the command (or INT_GLOBAL) and the data byte (8.3.9.1) */
static uint8_t crc2(uint8_t a, uint8_t b)
{
    uint8_t d[2];
    d[0] = a;
    d[1] = b;
    return DevTcan_Crc8(crc_poly(), d, 2u);
}
static int two_byte(void) { return (s_reg[TCAN_REG_SPI_CONFIG] & TCAN_SPI_BYTE_CNT) != 0u; }
static int crc_on(void) { return (s_reg[TCAN_REG_CRC_CNTL] & TCAN_CRC_EN) != 0u; }

static uint8_t global(void)
{
    uint8_t g = 0u;
    if (s_reg[TCAN_REG_INT_1]) g |= TCAN_GLOBAL_INT_1;
    if (s_reg[TCAN_REG_INT_2]) g |= TCAN_GLOBAL_INT_2;
    if (s_reg[TCAN_REG_INT_3]) g |= TCAN_GLOBAL_INT_3;
    return g;
}

uint8_t DevTcan_Reg(uint8_t addr)
{
    addr &= 0x7Fu;
    if (s_resetValue[addr] < 0) return 0u;
    switch (addr) {
    case TCAN_REG_SBC_CONFIG:
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) | (s_mode << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
    }
}

uint8_t DevTcan_Mode(void) { return s_mode; }
int DevTcan_Vcc1On(void) { return s_vcc1On; }

int DevTcan_Nint(void)
{
    uint8_t pending = (uint8_t)((s_reg[TCAN_REG_INT_1] & s_reg[TCAN_REG_INT_EN_1]) |
                                (s_reg[TCAN_REG_INT_2] & s_reg[TCAN_REG_INT_EN_2]) |
                                (s_reg[TCAN_REG_INT_3] & s_reg[TCAN_REG_INT_EN_3]));
    return !((s_mode == TCAN_MODE_STANDBY || s_mode == TCAN_MODE_NORMAL) && pending != 0u);
}

/* ---------------------------------------------------------------- SPI format of the chip */
static void apply_spi_config(void)
{
    uint8_t m = s_reg[TCAN_REG_SPI_CONFIG] & TCAN_SPI_MODE_MASK;
    s_slave.cpol = (uint8_t)(m >> 1);
    s_slave.cpha = (uint8_t)(m & 1u);
    s_slave.sclkMaxHz = two_byte() ? 2000000u : 4000000u;   /* fSCK (6.9) */
    if (two_byte() && crc_on()) s_spiDead = 1u;              /* 8.3.9.1 note: only a reset recovers */
}

/* ---------------------------------------------------------------- modes */
static void enter_standby(uint64_t now)
{
    (void)now;
    s_mode = TCAN_MODE_STANDBY;
}

static void request_mode(uint8_t sel, uint64_t now)
{
    if (sel == TCAN_MODE_SEL_NORMAL && s_mode != TCAN_MODE_NORMAL) {
        s_mode = TCAN_MODE_NORMAL;
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
    }
}

void DevTcan_InjectWake(uint8_t source)
{
    if (s_mode != TCAN_MODE_SLEEP) return;
    s_reg[TCAN_REG_INT_1] |= source == TCAN_WAKE_CAN ? TCAN_INT1_CANINT : TCAN_INT1_LWU;
}

/* ---------------------------------------------------------------- registers */
static void write_reg(uint8_t addr, uint8_t v, uint64_t now)
{
    addr &= 0x7Fu;
    if (s_resetValue[addr] < 0 || addr <= TCAN_REG_REV_ID || addr == TCAN_REG_INT_GLOBAL || addr == 0x78u) return;
    switch (addr) {
    case TCAN_REG_SPI_CONFIG:   s_reg[addr] = v & 0x0Fu; apply_spi_config(); return;
    case TCAN_REG_CRC_CNTL:     s_reg[addr] = v & TCAN_CRC_EN; apply_spi_config(); return;
    case TCAN_REG_CRC_POLY_SET: s_reg[addr] = v & TCAN_CRC_POLY_J1850; return;
    case TCAN_REG_SBC_CONFIG:
        s_reg[addr] = (uint8_t)((s_reg[addr] & TCAN_MODE_SEL_MASK) | (v & ~TCAN_MODE_SEL_MASK));
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
    case 0x54u: case 0x55u: case 0x5Au: case 0x5Cu:
        s_reg[addr] = (uint8_t)(s_reg[addr] & ~v);   /* W1C */
        return;
    default:
        s_reg[addr] = v;
        return;
    }
}

/* ---------------------------------------------------------------- the SPI window */
static uint8_t frame_bits(void) { return (two_byte() || crc_on()) ? 24u : 16u; }

static void spi_error(uint8_t flag) { s_reg[TCAN_REG_INT_3] |= flag; }

static void frame_done(uint32_t flags)
{
    uint64_t now = Vmcu_Now();
    uint8_t cmd, addr, d1;
    if (s_spiDead) return;
    if (s_badWindow || (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) ||
        s_inBits != frame_bits()) {
        spi_error(TCAN_INT3_SPIERR);
        return;
    }
    cmd = (uint8_t)(s_in >> (s_inBits - 8u));
    addr = (uint8_t)(cmd >> 1);
    d1 = (uint8_t)(s_in >> (s_inBits - 16u));
    if (crc_on() && crc2(cmd, d1) != (uint8_t)s_in) {
        spi_error(TCAN_INT3_CRCERR);
        return;
    }
    if (!(cmd & 1u)) return;                         /* a read changes nothing */
    write_reg(addr, d1, now);
    if (two_byte()) write_reg((uint8_t)(addr + 1u), (uint8_t)s_in, now);
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        s_global = global();
        s_in = s_inBits = s_outBits = 0u;
        memset(s_out, 0, sizeof s_out);
        s_badWindow = (flags & SPIWIRE_SEL_IDLE_SHORT) ? 1u : 0u;
        return;
    }
    frame_done(flags);
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_in = (s_in << 1) | (uint32_t)(bit & 1);
    s_inBits++;
    if (s_inBits == 8u) {                            /* command byte in: prepare the answer (8.3.9.4) */
        uint8_t addr = (uint8_t)((s_in >> 1) & 0x7Fu);
        s_out[0] = DevTcan_Reg(addr);
        s_out[1] = two_byte() ? DevTcan_Reg((uint8_t)(addr + 1u)) : 0u;
        if (crc_on() && !two_byte()) s_out[1] = crc2(s_global, s_out[0]);
    }
}

static int tx(void *ctx)
{
    uint32_t n = s_outBits++;
    (void)ctx;
    if (s_spiDead) return -1;                        /* SDO high-impedance */
    if (n < 8u) return (s_global >> (7u - n)) & 1u;
    if (n < 24u) return (s_out[(n - 8u) / 8u] >> (7u - (n % 8u))) & 1u;
    return 0;
}

const SpiWire_Slave *DevTcan_Init(void)
{
    unsigned i;
    for (i = 0u; i < 128u; i++) s_reg[i] = s_resetValue[i] < 0 ? 0u : (uint8_t)s_resetValue[i];
    s_reg[TCAN_REG_SBC_CONFIG] &= (uint8_t)~TCAN_MODE_SEL_MASK;
    s_vcc1On = 1u;
    s_spiDead = 0u;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "TCAN2451";
    s_slave.leadMinNs = 100u;    /* tnCSS (6.9) */
    s_slave.trailMinNs = 100u;   /* tnCSH */
    s_slave.idleMinNs = 50u;     /* tnCSD */
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    apply_spi_config();
    enter_standby(Vmcu_Now());
    return &s_slave;
}
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t1-vmcu-dev-tcan2451-c
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: `Step 0 · Tcan2451: 21/21 passed` (every other step 0 suite passes as before).

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 301/301 passed` and `RESULT (spc58, reference): 302/302 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_dev_tcan2451.c tools/build.py vmcu/dev_tcan2451.c vmcu/dev_tcan2451.h
git commit -m "feat(mcal-lab): TCAN2451 model, SPI frames, registers and interrupts" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: Sleep, Restart and wake

**Files:**
- Modify: `vmcu/vmcu.h`, `vmcu/vmcu.c` (`Vmcu_PowerOff`), `vmcu/dev_tcan2451.c`
- Test: `tests/test_dev_tcan2451.c`

**Interfaces:**
- Consumes: everything Task 1 produces; `Vmcu_ExternalReset(source, text)`, `Vmcu_ResetCount()`.
- Produces: `void Vmcu_PowerOff(const char *source, const char *text)` (emits a `power` event with state `off`, ends the app run, is not counted as a reset) and `uint32_t Vmcu_PowerOffCount(void)` (cleared by `Vmcu_Reset`); in the model: Sleep (watchdog off, VCC1 off unless VCC1_CFG = 01b), Restart (nRST low for 2 ms, then Standby, `Vmcu_ExternalReset`), the restart counter RSRT_CNTR (16h) with its limit RSRT_CNTR_SEL (28h[7:4]) sending the chip to Sleep, and `DevTcan_InjectWake` (in Sleep: CANINT_1 or LWU, then Restart).

`Vmcu_PowerOff` is new in `vmcu.h`/`vmcu.c`; the tests need its declaration, so it is written with the tests in Step 1 (it is simulator plumbing, not chip behaviour). Sleep is refused while INT_1 holds a wake flag (§8.4.6).

- [ ] **Step 1: Write the failing tests**

`vmcu/vmcu.h` (1 edit):

```c id=t2-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
void     Vmcu_ExternalReset(const char *source, const char *text);
uint32_t Vmcu_ResetCount(void);

/* ---------- lifecycle ---------- */
=======
void     Vmcu_ExternalReset(const char *source, const char *text);
uint32_t Vmcu_ResetCount(void);
/* an external chip switched the MCU supply off (SBC Sleep): emits a "power" event and ends the run */
void     Vmcu_PowerOff(const char *source, const char *text);
uint32_t Vmcu_PowerOffCount(void);

/* ---------- lifecycle ---------- */
>>>>>>> REPLACE
```

`vmcu/vmcu.c` (3 edits):

```c id=t2-vmcu-vmcu-c-1 replace=vmcu/vmcu.c
<<<<<<< FIND
static const Vmcu_SpiBench *s_bench;
static uint32_t     s_resetCount;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
=======
static const Vmcu_SpiBench *s_bench;
static uint32_t     s_resetCount;
static uint32_t     s_powerOffCount;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
>>>>>>> REPLACE
```

```c id=t2-vmcu-vmcu-c-2 replace=vmcu/vmcu.c
<<<<<<< FIND
    s_shownLock = -1;
    s_resetCount = 0u;
    VmcuF_Reset();
    SpiBench_Reset();
=======
    s_shownLock = -1;
    s_resetCount = 0u;
    s_powerOffCount = 0u;
    VmcuF_Reset();
    SpiBench_Reset();
>>>>>>> REPLACE
```

```c id=t2-vmcu-vmcu-c-3 replace=vmcu/vmcu.c
<<<<<<< FIND
uint32_t Vmcu_ResetCount(void) { return s_resetCount; }

void Vmcu_RunFor(uint64_t ns)
{
=======
uint32_t Vmcu_ResetCount(void) { return s_resetCount; }

void Vmcu_PowerOff(const char *source, const char *text)
{
    s_powerOffCount++;
    Vmcu_Emitf("{\"type\":\"power\",\"t\":%llu,\"state\":\"off\",\"source\":\"%s\",\"text\":\"%s\"}",
               (unsigned long long)s_now, source, text);
    s_running = 0;   /* the MCU has no supply: the app's main loop ends */
}

uint32_t Vmcu_PowerOffCount(void) { return s_powerOffCount; }

void Vmcu_RunFor(uint64_t ns)
{
>>>>>>> REPLACE
```

`tests/test_dev_tcan2451.c` (3 edits):

```c id=t2-tests-test-dev-tcan2451-c-1 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND
#define WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))
#define MODE(m)  (0x82u | ((m) << TCAN_MODE_SEL_SHIFT))   /* SBC_CONFIG reset bits 0x86 with another SBC_MODE_SEL */

static uint32_t crc_frame(uint8_t poly, uint16_t frame16)
=======
#define WR(a, d) (((uint32_t)(a) << 9) | 0x100u | (uint32_t)(d))
#define MODE(m)  (0x82u | ((m) << TCAN_MODE_SEL_SHIFT))   /* SBC_CONFIG reset bits 0x86 with another SBC_MODE_SEL */
#define MS       1000000ull

static uint32_t crc_frame(uint8_t poly, uint16_t frame16)
>>>>>>> REPLACE
```

```c id=t2-tests-test-dev-tcan2451-c-2 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND
}

/* ---------------------------------------------------------------- interrupts (8.3.8, 9.1.63-) */
static void flags_clear_by_writing_one(void)
=======
}

static void sleep_switches_vcc1_and_the_mcu_off(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Vcc1On(), 0);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)), 0xFFFFu);  /* no SPI without VCC1 */
}

static void sleep_keeps_vcc1_when_vcc1_cfg_says_so(void)
{
    (void)tcan(WR(TCAN_REG_VREG_CONFIG1, TCAN_VCC1_ON_IN_SLEEP | 0x20u));
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    EXPECT_EQ(Vmcu_PowerOffCount(), 0u);
    EXPECT_EQ(tcan(RD(TCAN_REG_DEVICE_ID)) & 0xFFu, 0x43u);
}

static void wake_goes_through_restart_to_standby(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTcan_InjectWake(TCAN_WAKE_CAN);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ(DevTcan_Vcc1On(), 1);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_CANINT);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
}

static void local_wake_sets_lwu(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTcan_InjectWake(TCAN_WAKE_LOCAL);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_LWU);
}

static void wake_is_ignored_outside_sleep(void)
{
    DevTcan_InjectWake(TCAN_WAKE_CAN);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void sleep_is_refused_while_a_wake_flag_is_pending(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    DevTcan_InjectWake(TCAN_WAKE_CAN);
    Vmcu_RunFor(2u * MS);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    (void)tcan(WR(TCAN_REG_INT_1, TCAN_INT1_CANINT));
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_SLEEP)));
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
}

/* ---------------------------------------------------------------- interrupts (8.3.8, 9.1.63-) */
static void flags_clear_by_writing_one(void)
>>>>>>> REPLACE
```

```c id=t2-tests-test-dev-tcan2451-c-3 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND
    TLIB_CASE(0, power_up_is_standby_with_pwron),
    TLIB_CASE(0, standby_normal_standby),
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
=======
    TLIB_CASE(0, power_up_is_standby_with_pwron),
    TLIB_CASE(0, standby_normal_standby),
    TLIB_CASE(0, sleep_switches_vcc1_and_the_mcu_off),
    TLIB_CASE(0, sleep_keeps_vcc1_when_vcc1_cfg_says_so),
    TLIB_CASE(0, wake_goes_through_restart_to_standby),
    TLIB_CASE(0, local_wake_sets_lwu),
    TLIB_CASE(0, wake_is_ignored_outside_sleep),
    TLIB_CASE(0, sleep_is_refused_while_a_wake_flag_is_pending),
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t2-vmcu-vmcu-h-1 t2-vmcu-vmcu-c-1 t2-vmcu-vmcu-c-2 t2-vmcu-vmcu-c-3 t2-tests-test-dev-tcan2451-c-1 t2-tests-test-dev-tcan2451-c-2 t2-tests-test-dev-tcan2451-c-3
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the suite builds and 5 cases fail:

```text
    FAIL  [0] Tcan2451 sleep_switches_vcc1_and_the_mcu_off: DevTcan_Mode() == TCAN_MODE_SLEEP: got 1 (0x1), expected 0 (0x0) (test_dev_tcan2451.c:248)
    FAIL  [0] Tcan2451 sleep_keeps_vcc1_when_vcc1_cfg_says_so: DevTcan_Mode() == TCAN_MODE_SLEEP: got 1 (0x1), expected 0 (0x0) (test_dev_tcan2451.c:258)
    FAIL  [0] Tcan2451 wake_goes_through_restart_to_standby: DevTcan_Mode() == TCAN_MODE_RESTART: got 1 (0x1), expected 3 (0x3) (test_dev_tcan2451.c:268)
    FAIL  [0] Tcan2451 local_wake_sets_lwu: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_LWU: got 0 (0x0), expected 32 (0x20) (test_dev_tcan2451.c:281)
    FAIL  [0] Tcan2451 sleep_is_refused_while_a_wake_flag_is_pending: DevTcan_Mode() == TCAN_MODE_SLEEP: got 1 (0x1), expected 0 (0x0) (test_dev_tcan2451.c:300)
    Step 0 · Tcan2451: 22/27 passed
```

- [ ] **Step 3: Add Sleep, Restart and wake to the model**

`vmcu/dev_tcan2451.c` (11 edits):

```c id=t2-vmcu-dev-tcan2451-c-1 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
 * A window with the wrong bit count, a bad CRC, or a broken SCLK/CS limit is ignored and sets INT_3
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby and Normal (SBC_CONFIG.SBC_MODE_SEL).
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
#include "dev_tcan2451.h"
#include <string.h>

/* reset values of the documented registers (Table 9-1, 9.1.x headers); -1 = no register */
=======
 * A window with the wrong bit count, a bad CRC, or a broken SCLK/CS limit is ignored and sets INT_3
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby, Normal, Sleep (SBC_CONFIG.SBC_MODE_SEL) and Restart (nRST low for 2 ms).
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
#include "dev_tcan2451.h"
#include <stdio.h>
#include <string.h>

#define NEVER     UINT64_MAX
#define MS        1000000ull
#define RESTART_NS (2u * MS)              /* typical tNRST_TOG / tRSTN_act with 29h[5] = 0 (6.9) */

/* reset values of the documented registers (Table 9-1, 9.1.x headers); -1 = no register */
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-2 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
=======
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_rsrtCnt;
static uint64_t s_restartEnd;
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-3 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    switch (addr) {
    case TCAN_REG_SBC_CONFIG:
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) | (s_mode << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
=======
    switch (addr) {
    case TCAN_REG_SBC_CONFIG:
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) |
                         ((s_mode == TCAN_MODE_RESTART ? TCAN_MODE_SEL_STANDBY : s_mode) << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-4 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND

/* ---------------------------------------------------------------- modes */
static void enter_standby(uint64_t now)
{
    (void)now;
    s_mode = TCAN_MODE_STANDBY;
}

=======

/* ---------------------------------------------------------------- modes */
static void power_off(const char *why)
{
    char text[128];
    s_vcc1On = 0u;
    snprintf(text, sizeof text, "TCAN2451 %s: VCC1 off", why);
    Vmcu_PowerOff("TCAN2451", text);
}

static void enter_sleep(const char *why)
{
    s_mode = TCAN_MODE_SLEEP;
    if ((s_reg[TCAN_REG_VREG_CONFIG1] & TCAN_VCC1_CFG_MASK) != TCAN_VCC1_ON_IN_SLEEP && s_vcc1On) power_off(why);
}

static void enter_standby(uint64_t now)
{
    (void)now;
    s_mode = TCAN_MODE_STANDBY;
}

static void enter_restart(uint64_t now, int resetEcu, const char *why)
{
    uint8_t limit = (uint8_t)(s_reg[TCAN_REG_RSRT_CNTR] >> 4);
    if (s_rsrtCnt < 15u) s_rsrtCnt++;
    if (limit != 0u && s_rsrtCnt > limit) {   /* restart counter exceeded: to Sleep (fail-safe not modelled) */
        s_reg[TCAN_REG_INT_3] |= TCAN_INT3_RSRT_CNT;
        if (resetEcu) Vmcu_ExternalReset("TCAN2451", why);
        enter_sleep("restart counter exceeded RSRT_CNTR_SEL");
        return;
    }
    s_mode = TCAN_MODE_RESTART;
    s_restartEnd = now + RESTART_NS;
    s_vcc1On = 1u;
    if (resetEcu) Vmcu_ExternalReset("TCAN2451", why);
}

>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-5 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
    }
}
=======
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
    } else if (sel == TCAN_MODE_SEL_SLEEP && s_mode != TCAN_MODE_SLEEP) {
        if (s_reg[TCAN_REG_INT_1] & (TCAN_INT1_CANINT | TCAN_INT1_LWU)) return;   /* wake flags pending (8.4.6) */
        enter_sleep("Sleep by SPI");
    }
}
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-6 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    if (s_mode != TCAN_MODE_SLEEP) return;
    s_reg[TCAN_REG_INT_1] |= source == TCAN_WAKE_CAN ? TCAN_INT1_CANINT : TCAN_INT1_LWU;
}

=======
    if (s_mode != TCAN_MODE_SLEEP) return;
    s_reg[TCAN_REG_INT_1] |= source == TCAN_WAKE_CAN ? TCAN_INT1_CANINT : TCAN_INT1_LWU;
    enter_restart(Vmcu_Now(), 0, "wake");
}

>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-7 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
    case 0x54u: case 0x55u: case 0x5Au: case 0x5Cu:
=======
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_RSRT_CNTR:     s_reg[addr] = v & 0xF0u; return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
    case 0x54u: case 0x55u: case 0x5Au: case 0x5Cu:
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-8 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    uint64_t now = Vmcu_Now();
    uint8_t cmd, addr, d1;
    if (s_spiDead) return;
    if (s_badWindow || (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) ||
        s_inBits != frame_bits()) {
=======
    uint64_t now = Vmcu_Now();
    uint8_t cmd, addr, d1;
    if (s_spiDead || s_mode == TCAN_MODE_RESTART || !s_vcc1On) return;
    if (s_badWindow || (flags & (SPIWIRE_VIOL_OVERCLOCK | SPIWIRE_VIOL_LEAD_SHORT | SPIWIRE_VIOL_TRAIL_SHORT)) ||
        s_inBits != frame_bits()) {
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-9 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    uint32_t n = s_outBits++;
    (void)ctx;
    if (s_spiDead) return -1;                        /* SDO high-impedance */
    if (n < 8u) return (s_global >> (7u - n)) & 1u;
    if (n < 24u) return (s_out[(n - 8u) / 8u] >> (7u - (n % 8u))) & 1u;
    return 0;
}

=======
    uint32_t n = s_outBits++;
    (void)ctx;
    if (s_spiDead || s_mode == TCAN_MODE_RESTART || !s_vcc1On) return -1;   /* SDO high-impedance */
    if (n < 8u) return (s_global >> (7u - n)) & 1u;
    if (n < 24u) return (s_out[(n - 8u) / 8u] >> (7u - (n % 8u))) & 1u;
    return 0;
}

/* ---------------------------------------------------------------- time */
static uint64_t next_event(void *ctx)
{
    (void)ctx;
    return s_mode == TCAN_MODE_RESTART ? s_restartEnd : NEVER;
}

static void process_event(void *ctx, uint64_t t)
{
    (void)ctx;
    if (s_mode == TCAN_MODE_RESTART) enter_standby(t);
}

>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-10 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    s_vcc1On = 1u;
    s_spiDead = 0u;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "TCAN2451";
=======
    s_vcc1On = 1u;
    s_spiDead = 0u;
    s_rsrtCnt = 0u;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "TCAN2451";
>>>>>>> REPLACE
```

```c id=t2-vmcu-dev-tcan2451-c-11 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    s_slave.rx = rx;
    s_slave.tx = tx;
    apply_spi_config();
    enter_standby(Vmcu_Now());
=======
    s_slave.rx = rx;
    s_slave.tx = tx;
    s_slave.nextEvent = next_event;
    s_slave.processEvent = process_event;
    apply_spi_config();
    enter_standby(Vmcu_Now());
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t2-vmcu-dev-tcan2451-c-1 t2-vmcu-dev-tcan2451-c-2 t2-vmcu-dev-tcan2451-c-3 t2-vmcu-dev-tcan2451-c-4 t2-vmcu-dev-tcan2451-c-5 t2-vmcu-dev-tcan2451-c-6 t2-vmcu-dev-tcan2451-c-7 t2-vmcu-dev-tcan2451-c-8
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t2-vmcu-dev-tcan2451-c-9 t2-vmcu-dev-tcan2451-c-10 t2-vmcu-dev-tcan2451-c-11
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: `Step 0 · Tcan2451: 27/27 passed` (every other step 0 suite passes as before).

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 307/307 passed` and `RESULT (spc58, reference): 308/308 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_dev_tcan2451.c vmcu/dev_tcan2451.c vmcu/vmcu.c vmcu/vmcu.h
git commit -m "feat(mcal-lab): TCAN2451 Sleep, Restart, wake and Vmcu_PowerOff" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: Watchdog

**Files:**
- Modify: `vmcu/dev_tcan2451.c`
- Test: `tests/test_dev_tcan2451.c`

**Interfaces:**
- Consumes: everything Tasks 1 and 2 produce.
- Produces: the watchdog in the model: the initial long window (WD_LW_SEL, 150/300/600/1000 ms), timeout and window types, the period WD_TIMER × WD_PRE (Table 8-16 as printed), Standby behaviour (WD_STBY_DIS, WD_STBY_TYPE), the error counter WD_ERR_CNT against WD_ERR_CNT_SET with Restart and `Vmcu_ExternalReset` past the limit, the trigger (FFh to 15h) and the lock of 13h, 14h and 16h.

Each watchdog error sets INT_1.WD and gives a warning; a good trigger counts the error counter down. The window is closed for the first half of tWD and open for the second half.

- [ ] **Step 1: Write the failing tests**

`tests/test_dev_tcan2451.c` (3 edits):

```c id=t3-tests-test-dev-tcan2451-c-1 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND

static void clear_pwron(void) { (void)tcan(WR(TCAN_REG_INT_2, TCAN_INT2_PWRON)); }

/* ---------------------------------------------------------------- frame (8.3.9, 9.1.1) */
=======

static void clear_pwron(void) { (void)tcan(WR(TCAN_REG_INT_2, TCAN_INT2_PWRON)); }
static void trigger(void) { (void)tcan(WR(TCAN_REG_WD_INPUT_TRIG, TCAN_WD_TRIGGER)); }

/* ---------------------------------------------------------------- frame (8.3.9, 9.1.1) */
>>>>>>> REPLACE
```

```c id=t3-tests-test-dev-tcan2451-c-2 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, device_id_reads_c2451),
=======
}

/* ---------------------------------------------------------------- watchdog (8.3.13.8) */
static void initial_long_window_is_600_ms(void)
{
    Vmcu_RunFor(599u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);                    /* the watchdog error and the ECU reset */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
    EXPECT_EQ(Vmcu_ResetCount(), 1u);                   /* WD_ERR_CNT_SET 0: the first error restarts */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_STANDBY);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 1u);
}

static void long_window_follows_wd_lw_sel(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x80u));        /* window, LW 150 ms */
    Vmcu_RunFor(149u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void standby_runs_a_timeout_watchdog_after_the_long_window(void)
{
    Vmcu_RunFor(300u * MS);
    trigger();                                          /* serves the long window */
    Vmcu_RunFor(250u * MS);                             /* tWD 256 ms (WD_TIMER 011, WD_PRE 00) */
    trigger();
    Vmcu_RunFor(10u * MS);
    trigger();                                          /* a timeout watchdog has no closed window */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void wd_timer_and_prescaler_set_the_period(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x52u));        /* timeout, WD_PRE 01 (factor 2), LW 600 ms */
    (void)tcan(WR(TCAN_REG_WD_CONFIG_2, 0x00u));        /* WD_TIMER 000: 8 ms with factor 2 (Table 8-16) */
    trigger();
    Vmcu_RunFor(7u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    Vmcu_RunFor(2u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void normal_window_early_trigger_is_an_error(void)
{
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x20u));       /* WD_ERR_CNT_SET 2 */
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));   /* window, 256 ms */
    Vmcu_RunFor(100u * MS);
    trigger();                                          /* closed half: error */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 1u);
    Vmcu_RunFor(200u * MS);
    trigger();                                          /* open half: good, the count goes down */
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 0u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
}

static void normal_window_open_trigger_is_good(void)
{
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    Vmcu_RunFor(200u * MS);
    trigger();
    Vmcu_RunFor(200u * MS);
    trigger();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), 0x00u);
}

static void errors_past_the_limit_restart_the_chip_and_reset_the_ecu(void)
{
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x10u));       /* WD_ERR_CNT_SET 1 */
    trigger();
    Vmcu_RunFor(257u * MS);                             /* error 1: no restart yet */
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(256u * MS);                             /* error 2 > 1: Restart */
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    EXPECT_EQ((DevTcan_Reg(TCAN_REG_WD_CONFIG_2) & TCAN_WD_ERR_CNT_MASK) >> 1, 0u);
}

static void restart_counter_past_its_limit_sends_the_chip_to_sleep(void)
{
    (void)tcan(WR(TCAN_REG_RSRT_CNTR, 0x10u));          /* RSRT_CNTR_SEL 1 */
    Vmcu_RunFor(601u * MS);                             /* restart 1 */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_RESTART);
    Vmcu_RunFor(603u * MS);                             /* 2 ms Restart, 600 ms long window: restart 2 > 1 */
    EXPECT_EQ(DevTcan_Mode(), TCAN_MODE_SLEEP);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_3) & TCAN_INT3_RSRT_CNT, TCAN_INT3_RSRT_CNT);
    EXPECT_EQ(Vmcu_PowerOffCount(), 1u);
}

static void restart_counter_clears_by_writing_one(void)
{
    Vmcu_RunFor(603u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 1u);
    trigger();                                          /* locks 16h, but RSRT_CNTR stays W1C */
    (void)tcan(WR(TCAN_REG_WD_RST_PULSE, 0x01u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu, 0u);
}

static void watchdog_registers_lock_after_the_first_trigger(void)
{
    trigger();
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x40u));
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x82u);
}

static void re_entering_standby_allows_one_write(void)
{
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x40u));        /* not in Standby: ignored */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x82u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x42u));
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0x82u));        /* the second write is locked out */
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_WD_CONFIG_1), 0x42u);
}

static void standby_watchdog_can_be_disabled(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_2, 0x60u | TCAN_WD_STBY_DIS));
    Vmcu_RunFor(2000u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));   /* Normal still runs its window watchdog */
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static void qa_watchdog_is_not_modelled_and_stays_off(void)
{
    (void)tcan(WR(TCAN_REG_WD_CONFIG_1, 0xC2u));        /* Q&A */
    trigger();
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_NORMAL)));
    Vmcu_RunFor(2000u * MS);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    (void)tcan(WR(TCAN_REG_SBC_CONFIG, MODE(TCAN_MODE_SEL_STANDBY)));  /* Standby falls back to a timeout watchdog */
    Vmcu_RunFor(257u * MS);
    EXPECT_EQ(DevTcan_Reg(TCAN_REG_INT_1), TCAN_INT1_WD);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, device_id_reads_c2451),
>>>>>>> REPLACE
```

```c id=t3-tests-test-dev-tcan2451-c-3 replace=tests/test_dev_tcan2451.c
<<<<<<< FIND
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
};

=======
    TLIB_CASE(0, flags_clear_by_writing_one),
    TLIB_CASE(0, nint_follows_the_enabled_flags),
    TLIB_CASE(0, initial_long_window_is_600_ms),
    TLIB_CASE(0, long_window_follows_wd_lw_sel),
    TLIB_CASE(0, standby_runs_a_timeout_watchdog_after_the_long_window),
    TLIB_CASE(0, wd_timer_and_prescaler_set_the_period),
    TLIB_CASE(0, normal_window_early_trigger_is_an_error),
    TLIB_CASE(0, normal_window_open_trigger_is_good),
    TLIB_CASE(0, errors_past_the_limit_restart_the_chip_and_reset_the_ecu),
    TLIB_CASE(0, restart_counter_past_its_limit_sends_the_chip_to_sleep),
    TLIB_CASE(0, restart_counter_clears_by_writing_one),
    TLIB_CASE(0, watchdog_registers_lock_after_the_first_trigger),
    TLIB_CASE(0, re_entering_standby_allows_one_write),
    TLIB_CASE(0, standby_watchdog_can_be_disabled),
    TLIB_CASE(0, qa_watchdog_is_not_modelled_and_stays_off),
};

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t3-tests-test-dev-tcan2451-c-1 t3-tests-test-dev-tcan2451-c-2 t3-tests-test-dev-tcan2451-c-3
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: 12 cases fail:

```text
    FAIL  [0] Tcan2451 initial_long_window_is_600_ms: Vmcu_WarnCount() == 2u: got 0 (0x0), expected 2 (0x2) (test_dev_tcan2451.c:334)
    FAIL  [0] Tcan2451 long_window_follows_wd_lw_sel: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:349)
    FAIL  [0] Tcan2451 standby_runs_a_timeout_watchdog_after_the_long_window: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:362)
    FAIL  [0] Tcan2451 wd_timer_and_prescaler_set_the_period: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:373)
    FAIL  [0] Tcan2451 normal_window_early_trigger_is_an_error: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:383)
    FAIL  [0] Tcan2451 errors_past_the_limit_restart_the_chip_and_reset_the_ecu: Vmcu_ResetCount() == 1u: got 0 (0x0), expected 1 (0x1) (test_dev_tcan2451.c:410)
    FAIL  [0] Tcan2451 restart_counter_past_its_limit_sends_the_chip_to_sleep: DevTcan_Mode() == TCAN_MODE_RESTART: got 1 (0x1), expected 3 (0x3) (test_dev_tcan2451.c:419)
    FAIL  [0] Tcan2451 restart_counter_clears_by_writing_one: DevTcan_Reg(TCAN_REG_WD_RST_PULSE) & 0x0Fu == 1u: got 0 (0x0), expected 1 (0x1) (test_dev_tcan2451.c:429)
    FAIL  [0] Tcan2451 watchdog_registers_lock_after_the_first_trigger: DevTcan_Reg(TCAN_REG_WD_CONFIG_1) == 0x82u: got 64 (0x40), expected 130 (0x82) (test_dev_tcan2451.c:439)
    FAIL  [0] Tcan2451 re_entering_standby_allows_one_write: DevTcan_Reg(TCAN_REG_WD_CONFIG_1) == 0x82u: got 64 (0x40), expected 130 (0x82) (test_dev_tcan2451.c:446)
    FAIL  [0] Tcan2451 standby_watchdog_can_be_disabled: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:460)
    FAIL  [0] Tcan2451 qa_watchdog_is_not_modelled_and_stays_off: DevTcan_Reg(TCAN_REG_INT_1) == TCAN_INT1_WD: got 0 (0x0), expected 128 (0x80) (test_dev_tcan2451.c:472)
    Step 0 · Tcan2451: 28/40 passed
```

- [ ] **Step 3: Add the watchdog to the model**

`vmcu/dev_tcan2451.c` (13 edits):

```c id=t3-vmcu-dev-tcan2451-c-1 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby, Normal, Sleep (SBC_CONFIG.SBC_MODE_SEL) and Restart (nRST low for 2 ms).
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
=======
 * (SPIERR or CRCERR; the timing case is a model assumption, the datasheet is silent).
 * Modes (8.4): Standby, Normal, Sleep (SBC_CONFIG.SBC_MODE_SEL) and Restart (nRST low for 2 ms).
 * Watchdog (8.3.13.8): timeout or window, WD_TIMER x WD_PRE from Table 8-16 as printed, the initial
 * long window after Restart, the error counter and the configuration lock. Q&A behaves as disabled.
 * Fail-safe, selective wake, high-side switches, PWM, WAKE pins and the regulators are not modelled:
 * their registers are plain storage. */
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-2 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
};

static uint8_t  s_reg[128];
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_rsrtCnt;
static uint64_t s_restartEnd;
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
=======
};

/* Table 8-16 as printed, ms: [WD_TIMER][WD_PRE]; 0 = reserved */
static const uint16_t s_wdTable[8][4] = {
    { 4u, 8u, 12u, 16u }, { 32u, 64u, 96u, 128u }, { 128u, 256u, 384u, 512u }, { 256u, 384u, 512u, 768u },
    { 512u, 1024u, 1536u, 2048u }, { 2048u, 4096u, 6144u, 8192u }, { 10240u, 20240u, 0u, 0u }, { 0u, 0u, 0u, 0u },
};
static const uint16_t s_longWindowMs[4] = { 150u, 300u, 600u, 1000u };

enum { WD_OFF, WD_LONG, WD_TIMEOUT, WD_WINDOW };

static uint8_t  s_reg[128];
static uint8_t  s_mode;
static uint8_t  s_vcc1On, s_spiDead;
static uint8_t  s_wd, s_wdErr, s_rsrtCnt;
static uint64_t s_wdStart, s_restartEnd;
static uint8_t  s_writesLeft;             /* bit 0: 13h, bit 1: 14h, bit 2: 16h may be written once more */
static uint8_t  s_global;                 /* INT_GLOBAL latched at CS fall */
static uint32_t s_in, s_inBits, s_outBits;
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-3 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) |
                         ((s_mode == TCAN_MODE_RESTART ? TCAN_MODE_SEL_STANDBY : s_mode) << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
=======
        return (uint8_t)((s_reg[addr] & ~TCAN_MODE_SEL_MASK) |
                         ((s_mode == TCAN_MODE_RESTART ? TCAN_MODE_SEL_STANDBY : s_mode) << TCAN_MODE_SEL_SHIFT));
    case TCAN_REG_WD_CONFIG_2:   return (uint8_t)((s_reg[addr] & ~TCAN_WD_ERR_CNT_MASK) | (s_wdErr << 1));
    case TCAN_REG_WD_RST_PULSE:  return (uint8_t)((s_reg[addr] & 0xF0u) | s_rsrtCnt);
    case TCAN_REG_INT_GLOBAL:    return global();
    default:                     return s_reg[addr];
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-4 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
}

/* ---------------------------------------------------------------- modes */
static void power_off(const char *why)
=======
}

/* ---------------------------------------------------------------- watchdog */
static uint64_t wd_period_ns(void)
{
    uint8_t timer = (uint8_t)(s_reg[TCAN_REG_WD_CONFIG_2] >> TCAN_WD_TIMER_SHIFT);
    uint8_t pre = (uint8_t)((s_reg[TCAN_REG_WD_CONFIG_1] >> TCAN_WD_PRE_SHIFT) & 3u);
    uint16_t ms = s_wdTable[timer][pre];
    return (uint64_t)(ms != 0u ? ms : 256u) * MS;
}

/* the watchdog type the current mode runs (8.3.13.8) */
static uint8_t wd_type(void)
{
    uint8_t cfg = (uint8_t)(s_reg[TCAN_REG_WD_CONFIG_1] >> TCAN_WD_CONFIG_SHIFT);
    uint8_t normal = cfg == 1u ? WD_TIMEOUT : cfg == 2u ? WD_WINDOW : WD_OFF;   /* Q&A: not modelled */
    if (s_mode == TCAN_MODE_NORMAL) return normal;
    if (s_mode != TCAN_MODE_STANDBY || (s_reg[TCAN_REG_WD_CONFIG_2] & TCAN_WD_STBY_DIS)) return WD_OFF;
    if (s_reg[TCAN_REG_WD_CONFIG_1] & TCAN_WD_STBY_TYPE) return normal;
    return cfg == 0u ? WD_OFF : WD_TIMEOUT;
}

static void wd_start(uint64_t now)
{
    s_wd = wd_type();
    s_wdStart = now;
}

static void enter_restart(uint64_t now, int resetEcu, const char *why);

static void wd_error(uint64_t now, const char *why)
{
    char text[128];
    s_reg[TCAN_REG_INT_1] |= TCAN_INT1_WD;
    if (s_wdErr < 15u) s_wdErr++;
    Vmcu_Warn("TCAN2451 watchdog %s (error count %u, limit WD_ERR_CNT_SET %u)", why, (unsigned)s_wdErr,
              (unsigned)(s_reg[TCAN_REG_WD_RST_PULSE] >> 4));
    if (s_wdErr > (s_reg[TCAN_REG_WD_RST_PULSE] >> 4)) {
        s_wdErr = 0u;
        snprintf(text, sizeof text, "ECU reset by TCAN2451 watchdog (%s)", why);
        enter_restart(now, 1, text);
        return;
    }
    wd_start(now);
}

static void wd_trigger(uint64_t now)
{
    if (s_wd == WD_OFF) return;
    s_writesLeft = 0u;                        /* the first trigger locks 13h, 14h, 16h */
    if (s_wd == WD_WINDOW && now - s_wdStart < wd_period_ns() / 2u) { wd_error(now, "triggered in the closed window"); return; }
    if (s_wdErr > 0u) s_wdErr--;
    wd_start(now);                            /* after the long window, the mode's own watchdog starts */
}

/* ---------------------------------------------------------------- modes */
static void power_off(const char *why)
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-5 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
{
    s_mode = TCAN_MODE_SLEEP;
    if ((s_reg[TCAN_REG_VREG_CONFIG1] & TCAN_VCC1_CFG_MASK) != TCAN_VCC1_ON_IN_SLEEP && s_vcc1On) power_off(why);
}
=======
{
    s_mode = TCAN_MODE_SLEEP;
    s_wd = WD_OFF;
    if ((s_reg[TCAN_REG_VREG_CONFIG1] & TCAN_VCC1_CFG_MASK) != TCAN_VCC1_ON_IN_SLEEP && s_vcc1On) power_off(why);
}
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-6 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
static void enter_standby(uint64_t now)
{
    (void)now;
    s_mode = TCAN_MODE_STANDBY;
}

=======
static void enter_standby(uint64_t now)
{
    s_mode = TCAN_MODE_STANDBY;
    s_writesLeft = 7u;                        /* one write each to 13h, 14h, 16h (8.3.13.8.2.1) */
    wd_start(now);
}

>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-7 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    }
    s_mode = TCAN_MODE_RESTART;
    s_restartEnd = now + RESTART_NS;
    s_vcc1On = 1u;
=======
    }
    s_mode = TCAN_MODE_RESTART;
    s_wd = WD_OFF;
    s_restartEnd = now + RESTART_NS;
    s_vcc1On = 1u;
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-8 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    if (sel == TCAN_MODE_SEL_NORMAL && s_mode != TCAN_MODE_NORMAL) {
        s_mode = TCAN_MODE_NORMAL;
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
=======
    if (sel == TCAN_MODE_SEL_NORMAL && s_mode != TCAN_MODE_NORMAL) {
        s_mode = TCAN_MODE_NORMAL;
        s_writesLeft = 0u;                    /* entering Normal locks the watchdog registers */
        wd_start(now);
    } else if (sel == TCAN_MODE_SEL_STANDBY && s_mode != TCAN_MODE_STANDBY) {
        enter_standby(now);
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-9 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_RSRT_CNTR:     s_reg[addr] = v & 0xF0u; return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
=======
        if (((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT) != 3u) request_mode((uint8_t)((v & TCAN_MODE_SEL_MASK) >> TCAN_MODE_SEL_SHIFT), now);
        return;
    case TCAN_REG_WD_CONFIG_1:
    case TCAN_REG_WD_CONFIG_2:
    case TCAN_REG_WD_RST_PULSE: {
        uint8_t bit = addr == TCAN_REG_WD_CONFIG_1 ? 1u : addr == TCAN_REG_WD_CONFIG_2 ? 2u : 4u;
        if (addr == TCAN_REG_WD_RST_PULSE && (v & 0x0Fu)) s_rsrtCnt = (uint8_t)(s_rsrtCnt & ~(v & 0x0Fu));   /* RSRT_CNTR: W1C */
        if (s_mode != TCAN_MODE_STANDBY || !(s_writesLeft & bit)) return;                                 /* locked */
        s_writesLeft &= (uint8_t)~bit;
        if (addr == TCAN_REG_WD_CONFIG_2) s_reg[addr] = (uint8_t)(v & ~TCAN_WD_ERR_CNT_MASK);
        else if (addr == TCAN_REG_WD_RST_PULSE) s_reg[addr] = v & 0xF0u;
        else s_reg[addr] = v;
        if (addr != TCAN_REG_WD_RST_PULSE && (s_wd != WD_LONG || wd_type() == WD_OFF)) wd_start(now);   /* new timing restarts the timer */
        return;
    }
    case TCAN_REG_WD_INPUT_TRIG: if (v == TCAN_WD_TRIGGER) wd_trigger(now); return;
    case TCAN_REG_RSRT_CNTR:     s_reg[addr] = v & 0xF0u; return;
    case TCAN_REG_INT_1: case TCAN_REG_INT_2: case TCAN_REG_INT_3:
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-10 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
{
    (void)ctx;
    return s_mode == TCAN_MODE_RESTART ? s_restartEnd : NEVER;
}

=======
{
    (void)ctx;
    if (s_mode == TCAN_MODE_RESTART) return s_restartEnd;
    switch (s_wd) {
    case WD_LONG:    return s_wdStart + (uint64_t)s_longWindowMs[s_reg[TCAN_REG_WD_CONFIG_1] & TCAN_WD_LW_SEL_MASK] * MS;
    case WD_TIMEOUT:
    case WD_WINDOW:  return s_wdStart + wd_period_ns();
    default:         return NEVER;
    }
}

>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-11 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
{
    (void)ctx;
    if (s_mode == TCAN_MODE_RESTART) enter_standby(t);
}

=======
{
    (void)ctx;
    if (s_mode == TCAN_MODE_RESTART) {
        enter_standby(t);
        s_wd = WD_LONG;                              /* nRST rises: the initial long window (8.3.13.8) */
        if (wd_type() == WD_OFF) s_wd = WD_OFF;
        return;
    }
    wd_error(t, s_wd == WD_LONG ? "not triggered in the initial long window" : "not triggered before the window closed");
}

>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-12 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    s_vcc1On = 1u;
    s_spiDead = 0u;
    s_rsrtCnt = 0u;
    memset(&s_slave, 0, sizeof s_slave);
=======
    s_vcc1On = 1u;
    s_spiDead = 0u;
    s_wdErr = 0u;
    s_rsrtCnt = 0u;
    memset(&s_slave, 0, sizeof s_slave);
>>>>>>> REPLACE
```

```c id=t3-vmcu-dev-tcan2451-c-13 replace=vmcu/dev_tcan2451.c
<<<<<<< FIND
    apply_spi_config();
    enter_standby(Vmcu_Now());
    return &s_slave;
}
=======
    apply_spi_config();
    enter_standby(Vmcu_Now());
    s_wd = wd_type() == WD_OFF ? WD_OFF : WD_LONG;   /* power-up: the initial long window */
    return &s_slave;
}
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t3-vmcu-dev-tcan2451-c-1 t3-vmcu-dev-tcan2451-c-2 t3-vmcu-dev-tcan2451-c-3 t3-vmcu-dev-tcan2451-c-4 t3-vmcu-dev-tcan2451-c-5 t3-vmcu-dev-tcan2451-c-6 t3-vmcu-dev-tcan2451-c-7 t3-vmcu-dev-tcan2451-c-8
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t3-vmcu-dev-tcan2451-c-9 t3-vmcu-dev-tcan2451-c-10 t3-vmcu-dev-tcan2451-c-11 t3-vmcu-dev-tcan2451-c-12 t3-vmcu-dev-tcan2451-c-13
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: `Step 0 · Tcan2451: 40/40 passed` (every other step 0 suite passes as before).

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 320/320 passed` and `RESULT (spc58, reference): 321/321 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_dev_tcan2451.c vmcu/dev_tcan2451.c
git commit -m "feat(mcal-lab): TCAN2451 watchdog" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: README notes, spec corrections and final verification

**Files:**
- Modify: `README.md` (two bullets under "Simplifications"), `docs/2026-12-08-tcan2451-model-design.md`

**Interfaces:** none (documentation only).

- [ ] **Step 1: Update the README and the spec**

`README.md` (1 edit):

```markdown id=t4-readme-md-1 replace=README.md
<<<<<<< FIND
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- SPI: one unit (QSPI0 or DSPI_0), master only, two CS lines, no DMA and no interrupts yet (milestone 3). The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0; DSPI has no EOQ queues and no continuous SCK.

### Differences from the design document
=======
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.
- SPI: one unit (QSPI0 or DSPI_0), master only, two CS lines, no DMA and no interrupts yet (milestone 3). The SPI module clock is a fixed frequency per MCU variant instead of coming from the clock tree. QSPI has no long-frame (`BACON.BYTE`) mode and `GLOBALCON.TQ` stays 0; DSPI has no EOQ queues and no continuous SCK.
- TCAN2451-Q1 model (`vmcu/dev_tcan2451.c`, real-board track R1, tested by `tests/test_dev_tcan2451.c`; not on the lab board until R3): a driver-focused subset of TI SLLSFO8C. Where the datasheet is silent or the model is simpler: a frame that breaks a timing limit (SCLK, tnCSS, tnCSH, tnCSD) is ignored and sets INT_3.SPIERR; watchdog times are nominal (no oscillator tolerance); the Q&A watchdog (WD_CONFIG = 11b) behaves as disabled; a write other than FFh to WD_INPUT_TRIG (15h) is ignored; every Restart holds nRST low for 2 ms (typical tNRST_TOG); there is no fail-safe mode, so a restart count past RSRT_CNTR_SEL sets INT_3.RSRT_CNT and the chip goes to Sleep. The watchdog periods follow Table 8-16 as printed, including its uneven WD_TIMER = 011b row (256/384/512/768 ms) and 20240 ms at WD_TIMER = 110b, WD_PRE = 01b; reserved entries run as 256 ms. SBC_CONFIG reads back the current mode in SBC_MODE_SEL.
- TCAN2451 datasheet inconsistency: §8.4 says the modes are selected in 8'h10[2:0], but §9.1.6 places SBC_MODE_SEL in SBC_CONFIG (0Ch) bits [3:2], and 10h is CAN_CNTRL_1. The model follows the register table.

### Differences from the design document
>>>>>>> REPLACE
```

`docs/2026-12-08-tcan2451-model-design.md` (2 edits):

```markdown id=t4-docs-2026-12-08-tcan2451-model-design-md-1 replace=docs/2026-12-08-tcan2451-model-design.md
<<<<<<< FIND
- Sleep through SBC_MODE_SEL: refused while INT_1 holds a wake flag (CANINT_1 or LWU) (§8.4.6 note). Entered: watchdog off; if VCC1_CFG = 10b, VCC1 turns off and the chip calls `Vmcu_PowerOff("TCAN2451", ...)`.
- Restart: nRST low for 2 ms, then Standby. 2 ms is the typical tNRST_TOG and tRSTN_act with nRST_GFO_CNTL 29h[5] = 0 (§6.9); the model uses it for both entries and ignores 29h[5] and the VCC1 ramp time. Entered from a watchdog error past the limit, and from Sleep on a wake event.
- RSRT_CNTR counts entries to Restart; past its limit it sets INT_3.RSRT_CNT (fail-safe is out of scope, so the chip goes on to Standby).

### Watchdog (§8.3.13.8)

- Types: window (default) and timeout; disabled with WD_CONFIG = 00b, and in Standby with WD_STBY_DIS = 1. Q&A is out of scope and behaves as disabled.
- Period tWD = WD_TIMER × WD_PRE from Table 8-16 (ms). Window: closed for the first half of tWD, open for the second half; a trigger in the closed half is an error, no trigger by the end of tWD is an error. Timeout: no trigger within tWD is an error. The model uses nominal times (the ±10 %/±15 % oscillator tolerance is not simulated).
- Initial long window: after Restart (and at power-up) the first trigger must come within WD_LW_SEL (150/300/600/1000 ms, default 600 ms); then the configured watchdog starts.
- In Standby the type is timeout unless WD_STBY_TYPE = 1.
=======
- Sleep through SBC_MODE_SEL: refused while INT_1 holds a wake flag (CANINT_1 or LWU) (§8.4.6 note). Entered: watchdog off; if VCC1_CFG = 10b, VCC1 turns off and the chip calls `Vmcu_PowerOff("TCAN2451", ...)`.
- Restart: nRST low for 2 ms, then Standby. 2 ms is the typical tNRST_TOG and tRSTN_act with nRST_GFO_CNTL 29h[5] = 0 (§6.9); the model uses it for both entries and ignores 29h[5] and the VCC1 ramp time. Entered from a watchdog error past the limit, and from Sleep on a wake event.
- RSRT_CNTR counts entries to Restart; past its limit it sets INT_3.RSRT_CNT and the chip goes to Sleep (§8.4.4; fail-safe is out of scope).

### Watchdog (§8.3.13.8)

- Types: window (default) and timeout; disabled with WD_CONFIG = 00b, and in Standby with WD_STBY_DIS = 1. Q&A is out of scope and behaves as disabled.
- Period tWD = WD_TIMER × WD_PRE from Table 8-16 (ms), as printed (its WD_TIMER = 011b row and the 20240 ms entry look like misprints; reserved entries run as 256 ms). Window: closed for the first half of tWD, open for the second half; a trigger in the closed half is an error, no trigger by the end of tWD is an error. Timeout: no trigger within tWD is an error. The model uses nominal times (the ±10 %/±15 % oscillator tolerance is not simulated).
- Initial long window: after Restart (and at power-up) the first trigger must come within WD_LW_SEL (150/300/600/1000 ms, default 600 ms); then the configured watchdog starts.
- In Standby the type is timeout unless WD_STBY_TYPE = 1.
>>>>>>> REPLACE
```

```markdown id=t4-docs-2026-12-08-tcan2451-model-design-md-2 replace=docs/2026-12-08-tcan2451-model-design.md
<<<<<<< FIND
- New: `vmcu/dev_tcan2451.c` and `vmcu/dev_tcan2451.h`.
  - `const SpiWire_Slave *DevTcan_Init(void)`: a `SpiWire_Slave` with select/rx/tx/nextEvent/processEvent. The chip keeps its slave struct in static storage and updates `cpol`, `cpha` and `sclkMaxHz` when SPI_CONFIG changes; the wire reads them at the start of each CS window.
  - Test access: `DevTcan_Reg(addr)`, `DevTcan_Mode()`, `DevTcan_Vcc1On()`, `DevTcan_Nint()`, `DevTcan_Crc8(poly, a, b)`, `DevTcan_InjectWake(source)`.
- `vmcu.h`/`vmcu.c`: `void Vmcu_PowerOff(const char *source, const char *text)` — logs, emits `{"type":"power","state":"off",...}`, ends the app run like `Vmcu_ExternalReset`, but is not counted as a reset.
- `tools/build.py`: registers the new suite like `test_dev_sbc.c`, in both flavours.
- `README.md`: the deviations list gets the model's assumptions (timing violation = SPIERR, nominal watchdog times, Q&A as disabled, Restart without fail-safe) and the mode-register inconsistency.
- Unchanged: the LSBC and LEE25 models, the bench (`Vmcu_SetSpiBench`), the variant files, steps 8–12, the generator, datasheet pages, dashboard.

=======
- New: `vmcu/dev_tcan2451.c` and `vmcu/dev_tcan2451.h`.
  - `const SpiWire_Slave *DevTcan_Init(void)`: a `SpiWire_Slave` with select/rx/tx/nextEvent/processEvent. The chip keeps its slave struct in static storage and updates `cpol`, `cpha` and `sclkMaxHz` when SPI_CONFIG changes; the wire reads them at the start of each CS window.
  - Test access: `DevTcan_Reg(addr)`, `DevTcan_Mode()`, `DevTcan_Vcc1On()`, `DevTcan_Nint()`, `DevTcan_Crc8(poly, data, n)`, `DevTcan_InjectWake(source)`.
- `vmcu.h`/`vmcu.c`: `void Vmcu_PowerOff(const char *source, const char *text)` — logs, emits `{"type":"power","state":"off",...}`, ends the app run like `Vmcu_ExternalReset`, but is not counted as a reset.
- `tools/build.py`: registers the new suite like `test_dev_sbc.c`, in both flavours.
- `README.md`: the deviations list gets the model's assumptions (timing violation = SPIERR, nominal watchdog times, Q&A as disabled, Restart without fail-safe and restart-counter overflow to Sleep, Table 8-16 as printed) and the mode-register inconsistency.
- Unchanged: the LSBC and LEE25 models, the bench (`Vmcu_SetSpiBench`), the variant files, steps 8–12, the generator, datasheet pages, dashboard.

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-tcan2451-model-plan.md . t4-readme-md-1 t4-docs-2026-12-08-tcan2451-model-design-md-1 t4-docs-2026-12-08-tcan2451-model-design-md-2
```

- [ ] **Step 2: Reference builds, both flavours**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 320/320 passed` and `RESULT (spc58, reference): 321/321 passed`.

- [ ] **Step 3: Learner builds**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: `RESULT (aurix): 251/320 passed` and `RESULT (spc58): 252/321 passed`: the same 69 failures as before this plan (the step 8 check and the Spi cases of steps 9–12); the `Tcan2451` suite passes.

- [ ] **Step 4: Dashboard**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`.

- [ ] **Step 5: Commit**

```bash
git add README.md docs/2026-12-08-tcan2451-model-design.md
git commit -m "docs(mcal-lab): TCAN2451 model notes and spec corrections" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

- [ ] **Step 6: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output, apart from files that were untracked before Task 1.

## What comes next

R2 (separate spec and plan): the L9966 model — 32-bit frames, parity, chip address, check byte, burst, several chips on one CS line. Then R3 (real board and switch-over), R4 (CAN wake path with the TJA1463 partner node, replacing `DevTcan_InjectWake`'s caller) and R5 (the checker).
