# MCAL Lab, Sub-project 2, Milestone 1a: SPI wire, chips and SPI units — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the virtual MCU an SPI bus: a bit-level SPI wire, the LEE25 EEPROM and LSBC system basis chip models, and one SPI hardware unit per flavour (SPC58 DSPI_0, AURIX QSPI0), each tested at step 0. Nothing learner-facing changes yet: the Spi driver, its configuration and exercise steps come in Milestone 1b.

**Architecture:** The flavour's SPI unit model (`vmcu/spc58/dspi.c`, `vmcu/aurix/qspi.c`) turns FIFO entries into `SpiWire_Frame`s, one frame per step in virtual time. At the frame's end it hands the frame to `SpiWire_Transfer` (`vmcu/spi_wire.c`), which clocks it edge by edge into the chip selected on that CS line, as the chip's own SPI mode samples it, and returns MISO as the master sampled it. The chips (`vmcu/dev_eeprom.c`, `vmcu/dev_sbc.c`) see only select/rx/tx callbacks. Which chips sit on which CS line, the pins and the MCU's SPI clock come from a `Vmcu_SpiBench` the program registers with `Vmcu_SetSpiBench` (tests use the fixture in `tests/spi_test.h`; M1b generates one from the variant set).

**Tech Stack:** C99 compiled by clang (as sub-project 1); Python 3 standard library for `tools/build.py`.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-08-spi-lab-design.md` (§3.2, §3.3, §4, §5.1 and §5.2 without interrupts and DMA, §6.1, §6.2, §14 "Wire", "Devices", "Peripherals").

**How this plan was made:** every block below was built and run before the plan was written, and the plan was then replayed from a clean copy of the lab with the block tool. With the blocks exactly as given, both flavours pass 140/140 (AURIX) and 140/140 (SPC58) reference tests, and the dashboard smoke test passes 17/17 on both. If your result differs from an "Expected" line, the transcription differs from the plan: compare before changing code.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`.
- **Before Task 1:** the working tree must be clean. The FIND texts below match the lab as it stands after the learner's uncommitted changes of 2026-12-08 (`README.md`, `app/App.c`, `tests/test_main.c`, `tools/build.py`, `tools/dashboard.html`, `vmcu/vmcu.c`); commit those first.
- Toolchain as sub-project 1: `clang -std=c99 -Wall -Wextra`, `-Werror` for reference builds. Python 3 standard library only. Node 22, no npm packages.
- Register access only through `VMCU_READ32`, `VMCU_WRITE32`, `VMCU_MODIFY32`, `VMCU_READ8`, `VMCU_WRITE8` (tests included). Peripheral models may touch their own register structs directly.
- `vmcu/spi_wire.h` is vmcu-internal: drivers and `app/` must not include it. Tests may.
- Chips are lab parts: `LSBC` and `LEE25`. Copy no real datasheet text.
- Step 0 tests use the fixture bench `SpiTest_Bench` in `tests/spi_test.h` (SBC-A on CS0, EE-A on CS1, board pull-up on MISO, FIFO depth 4).
- Text files use LF line endings (the block tool writes LF).
- Commit messages: English, `feat(mcal-lab): ...`, ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec (decided while pre-building)

- `vmcu/spi_wire.h` holds the wire, the bench lifecycle **and** the chip APIs (one internal header instead of `spi_wire.h` plus device headers).
- DSPI frames are 4..16 bits, as on the real part. The 24-bit CRC frames of SBC-B/C are sent as three 8-bit frames with `PUSHR.CONT = 1`; the SBC counts bits per CS window, so this is what a real driver does too. QSPI frames are 2..32 bits.
- AURIX `ECONz.CPH` has the TC3xx meaning: **CPH = 1 latches on the leading edge**, i.e. SPI CPHA = 0. It is the classic mix-up scenario 1 and 11 build on.
- `QSPI_SSOC.OEN = 0` leaves the CS output passive (high): no chip is selected. A CS pin that is not in its SPI function still carries its GPIO, pull or floating level, as in the spec.
- Lab layout: `SIUL2_IMCR[40]` is the DSPI_0 SIN (MISO) input mux; the QSPI `ERRORFLAGS` bits 3, 5, 6 are TX overflow, RX overflow, RX underflow; `STATUS.PT1F` is set at the end of every `BACON.LAST` frame; the BACON prescalers are dropped, one delay unit is `(TQ + 1)(Q + 1)` module clocks.
- In M1a the SPI units set flags only. Interrupt and DMA requests (`RSER`, `SRC_QSPIx`) arrive with Milestone 3, as the spec's milestone list says.
- Test files are named after what they test: `test_spi_wire.c`, `test_dev_eeprom.c`, `test_dev_sbc.c`, `test_dspi_spc58.c`, `test_qspi_aurix.c`. `build.py` now skips any test ending in `_<other flavour>.c`.

## Applying code blocks

New files are fenced blocks with the info string `id=<block-id> create=<path>`. Changes to existing files are `id=<block-id> replace=<path>` blocks:

```text
<<<<<<< FIND
the old text, which must occur exactly once in the file
=======
the new text
>>>>>>> REPLACE
```

Apply them by hand or with the block tool, which writes LF endings, creates folders and refuses a FIND text that is missing or not unique:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `vmcu/vmcu.h`, `vmcu/vmcu.c` | `Vmcu_SpiBench` types, `Vmcu_SetSpiBench`, `Vmcu_ExternalReset`, one event timeline for peripherals and chips | 1 |
| `vmcu/spi_wire.h`, `vmcu/spi_wire.c` | the wire: CS windows, edge-by-edge clocking, pads, timing checks, `spi` event; bench reset | 1 (2, 3 attach the chips) |
| `tools/build.py` | compile every `vmcu/*.c`, skip the other flavour's `_<flavour>.c` tests, new suite order | 1 |
| `tests/spi_test.h`, `tests/test_spi_wire.c` | fixture bench, pad helpers; wire tests | 1 |
| `vmcu/dev_eeprom.c`, `tests/test_dev_eeprom.c` | LEE25 EEPROM and its tests | 2 |
| `vmcu/dev_sbc.c`, `tests/test_dev_sbc.c` | LSBC SBC and its tests | 3 |
| `vmcu/spc58/regs.h`, `dspi.h`, `dspi.c`, `spc58.c`, `meta.c`, `tests/test_dspi_spc58.c` | SPC58 DSPI_0 and IMCR | 4 |
| `vmcu/aurix/regs.h`, `qspi.h`, `qspi.c`, `aurix.c`, `meta.c`, `tests/test_qspi_aurix.c` | AURIX QSPI0 | 5 |

---
### Task 1: SPI bench, wire and build plumbing

**Files:**
- Modify: `vmcu/vmcu.h`, `vmcu/vmcu.c`, `tools/build.py`
- Create: `vmcu/spi_wire.h`, `vmcu/spi_wire.c`, `tests/spi_test.h`, `tests/test_spi_wire.c`

**Interfaces:**
- Consumes: sub-project 1's `vmcu.h` (`VmcuF_PinInfo`, `Vmcu_PinLevel`, `Vmcu_Warn`, `Vmcu_Emitf`, `Vmcu_Now`, `Vmcu_RunFor`), `tlib.h`.
- Produces:
  - `vmcu.h`: `VMCU_SPI_CS_LINES` (2), `Vmcu_SpiBenchMcu {sclk, mosi, miso, cs[2], sclkAlt, mosiAlt, csAlt[2], misoSelect, misoBoardPull, clockDiv, fifoDepth}`, `Vmcu_SbcParams {cpol, cpha, frameBits, crc, crcPoly, crcInit, devId, wdFailLimit, sclkMaxHz, leadMinNs, trailMinNs, idleMinNs, wdOpenUs, wdCloseUs}`, `Vmcu_EepromParams {addrBytes, pageSize, sizeBytes, twcNs, sclkMaxHz, leadMinNs, trailMinNs, idleMinNs}`, `Vmcu_SpiBench {name, mcu, sbc, sbcCs, eeprom, eepromCs}`, `Vmcu_SetSpiBench(const Vmcu_SpiBench *)`, `Vmcu_GetSpiBench()`, `Vmcu_ExternalReset(source, text)`, `Vmcu_ResetCount()`.
  - `spi_wire.h`: `SpiWire_Slave {name, cpol, cpha, autoMode, sclkMaxHz, leadMinNs, trailMinNs, idleMinNs, select(ctx, selected, flags), rx(ctx, bit), tx(ctx) -> bit or -1, nextEvent(ctx), processEvent(ctx, t), ctx}`, `SPIWIRE_SEL_IDLE_SHORT`, `SpiWire_Frame {cs, cpol, cpha, lsbFirst, bits, cont, csDriven, csIdleHigh, misoRouted, halfPeriodNs, leadNs, trailNs, startNs, mosi}`, `SpiWire_Duration(const SpiWire_Frame *)`, `SpiWire_Transfer(const SpiWire_Frame *) -> uint32_t`, `SpiWire_Selected(cs)`, `SpiWire_Reset`, `SpiWire_Attach(cs, slave)`, `SpiWire_NextEvent`, `SpiWire_ProcessEvent(t)`, `SpiBench_Reset`; the chip APIs and register/command macros used by Tasks 2 and 3.
  - `spi_test.h`: `T_SCLK`, `T_MOSI`, `T_MISO`, `T_CS0`, `T_CS1`, `T_ALT`, `T_ALT1`, `T_MISO_SELECT`, `T_CLOCK_DIV`, `SpiTest_Bench`, `SpiTest_PinFunction(pin, alt)`, `SpiTest_PinInput(pin)`, `SpiTest_PinGpioOut(pin, level)`, `SpiTest_RoutePins()`, `SpiTest_Fresh()`.

Wire rules the tests pin down (spec §4.2): each side samples and shifts on the edges its **own** mode names, sampling before shifting at an edge; a CPHA = 0 chip puts its first bit out when CS falls. A pin that is not in its SPI function carries its GPIO, pull or floating level. Lead below the chip's minimum loses its first sample, trail below the minimum loses its last, CS high shorter than the minimum is passed to the chip as `SPIWIRE_SEL_IDLE_SHORT`, an SCLK above the maximum flips seeded bits; each warns once per line until the next reset.

- [ ] **Step 1: Write the fixture and the failing wire tests**

`tests/spi_test.h`:

```c id=t1-spi-test-h create=tests/spi_test.h
/* spi_test.h - shared set-up for the SPI bench tests: a fixture bench and raw pin helpers.
 * Tests may write pad registers directly; drivers may not. */
#ifndef SPI_TEST_H
#define SPI_TEST_H

#include "tlib.h"
#include "spi_wire.h"

#if defined(VMCU_AURIX)
#define T_SCLK  VMCU_PIN_ID(15u, 3u)   /* P15.3 */
#define T_MOSI  VMCU_PIN_ID(15u, 5u)   /* P15.5 */
#define T_MISO  VMCU_PIN_ID(15u, 7u)   /* P15.7 */
#define T_CS0   VMCU_PIN_ID(15u, 2u)   /* P15.2 */
#define T_CS1   VMCU_PIN_ID(15u, 1u)   /* P15.1 */
#define T_ALT   3u
#define T_ALT1  3u
#define T_MISO_SELECT 0u
#define T_CLOCK_DIV   1u   /* fQSPI = fSOURCE = 100 MHz after reset */
#else
#define T_SCLK  VMCU_PIN_ID(1u, 2u)    /* PB2 */
#define T_MOSI  VMCU_PIN_ID(1u, 3u)    /* PB3 */
#define T_MISO  VMCU_PIN_ID(1u, 4u)    /* PB4 */
#define T_CS0   VMCU_PIN_ID(1u, 5u)    /* PB5 */
#define T_CS1   VMCU_PIN_ID(1u, 6u)    /* PB6 */
#define T_ALT   1u
#define T_ALT1  2u
#define T_MISO_SELECT 2u
#define T_CLOCK_DIV   1u
#endif

/* SBC-A on CS0, EE-A on CS1, pull-up on MISO */
static const Vmcu_SpiBench SpiTest_Bench = {
    "SBC-A,EE-A,test",
    { T_SCLK, T_MOSI, T_MISO, { T_CS0, T_CS1 }, T_ALT, T_ALT, { T_ALT, T_ALT1 }, T_MISO_SELECT, VMCU_PULL_UP, T_CLOCK_DIV, 4u },
    { 0u, 1u, 16u, 0u, 0u, 0u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },
    0u,
    { 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },
    1u,
};

#if defined(VMCU_AURIX)
static inline void SpiTest_Pc(uint16_t pin, uint32_t pc)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(i)], PORT_IOCR_PC_MASK(i), pc << PORT_IOCR_PC_SHIFT(i));
}
static inline void SpiTest_PinFunction(uint16_t pin, uint8_t alt) { SpiTest_Pc(pin, PORT_PC_OUTPUT | alt); }
static inline void SpiTest_PinInput(uint16_t pin) { SpiTest_Pc(pin, PORT_PC_INPUT_NOPULL); }
static inline void SpiTest_PinGpioOut(uint16_t pin, int level)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    VMCU_WRITE32(p->OMR, level ? PORT_OMR_PS(i) : PORT_OMR_PCL(i));
    SpiTest_Pc(pin, PORT_PC_OUTPUT);
}
#else
static inline void SpiTest_PinFunction(uint16_t pin, uint8_t alt) { VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_OBE | SIUL2_MSCR_IBE | alt); }
static inline void SpiTest_PinInput(uint16_t pin) { VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_IBE); }
static inline void SpiTest_PinGpioOut(uint16_t pin, int level)
{
    VMCU_WRITE8(SIUL2->GPDO[pin], level ? 1u : 0u);
    VMCU_WRITE32(SIUL2->MSCR[pin], SIUL2_MSCR_OBE | SIUL2_MSCR_IBE);
}
#endif

/* every SPI pin in its function, MISO an input */
static inline void SpiTest_RoutePins(void)
{
    SpiTest_PinFunction(T_SCLK, T_ALT);
    SpiTest_PinFunction(T_MOSI, T_ALT);
    SpiTest_PinFunction(T_CS0, T_ALT);
    SpiTest_PinFunction(T_CS1, T_ALT1);
    SpiTest_PinInput(T_MISO);
}

/* the fixture bench, wired and at reset */
static inline void SpiTest_Fresh(void)
{
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&SpiTest_Bench);
    Vmcu_Reset();
}

#endif /* SPI_TEST_H */
```

`tests/test_spi_wire.c`:

```c id=t1-test-spi-wire-c create=tests/test_spi_wire.c
/* test_spiwire.c - step 0: the SPI wire (no SPI unit, no MCAL code: frames go straight to the wire) */
#include "spi_test.h"
#include <string.h>

/* a probe chip on CS0: records what it samples, drives a fixed byte */
static struct {
    uint32_t rx, rxBits, selects, deselects, flags;
    uint8_t  txByte;
    uint32_t txBits;
} s_probe;

static void probe_select(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) { s_probe.selects++; s_probe.flags |= flags; s_probe.txBits = 0u; }
    else s_probe.deselects++;
}
static void probe_rx(void *ctx, int bit) { (void)ctx; s_probe.rx = (s_probe.rx << 1) | (uint32_t)bit; s_probe.rxBits++; }
static int probe_tx(void *ctx)
{
    uint32_t n = s_probe.txBits++;
    (void)ctx;
    return n < 8u ? (s_probe.txByte >> (7u - n)) & 1u : 0;
}

static SpiWire_Slave s_probeSlave = {
    "probe", 0u, 0u, 0u, 10000000u, 50u, 50u, 100u, probe_select, probe_rx, probe_tx, NULL, NULL, NULL
};

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    memset(&s_probe, 0, sizeof s_probe);
    s_probe.txByte = 0x2Du;
    s_probeSlave.cpol = 0u;
    s_probeSlave.cpha = 0u;
    SpiWire_Attach(0u, &s_probeSlave);
}

/* an 8-bit frame on CS0 at 1 MHz, mode 0, starting now */
static SpiWire_Frame frame(uint32_t mosi)
{
    SpiWire_Frame f;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.bits = 8u;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 100u;
    f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    f.mosi = mosi;
    return f;
}

static uint32_t run(SpiWire_Frame *f)
{
    uint32_t w;
    Vmcu_RunFor(SpiWire_Duration(f));
    w = SpiWire_Transfer(f);
    Vmcu_RunFor(1000u);
    return w;
}

static void matching_modes_carry_both_directions(void)
{
    uint8_t m;
    for (m = 0u; m < 4u; m++) {
        SpiWire_Frame f = frame(0xB4u);
        f.cpol = m >> 1;
        f.cpha = m & 1u;
        s_probeSlave.cpol = f.cpol;
        s_probeSlave.cpha = f.cpha;
        s_probe.rx = s_probe.rxBits = 0u;
        EXPECT_EQ(run(&f), 0x2Du);
        EXPECT_EQ(s_probe.rx, 0xB4u);
        EXPECT_EQ(s_probe.rxBits, 8u);
    }
    EXPECT_EQ(s_probe.selects, 4u);
    EXPECT_EQ(s_probe.deselects, 4u);
}

static void master_mode0_chip_mode1_shifts_the_read(void)
{
    SpiWire_Frame f = frame(0xB4u);
    s_probeSlave.cpha = 1u;   /* the chip shifts on rising edges, after the master sampled them */
    EXPECT_EQ(run(&f), 0x80u | (0x2Du >> 1));   /* first bit: nobody drives, the pull-up reads 1 */
    EXPECT_EQ(s_probe.rx, 0xB4u);               /* MOSI still arrives: the chip samples on falling edges */
}

static void master_mode1_chip_mode0_shifts_the_write(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.cpha = 1u;              /* the master puts bit 0 out only on the first edge, after the chip sampled */
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_probe.rx, 0xB4u >> 1);
}

static void lsb_first_master_reverses_the_byte(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.lsbFirst = 1u;
    EXPECT_EQ(run(&f), 0xB4u);                  /* 0x2D bit-reversed, as the master assembles it */
    EXPECT_EQ(s_probe.rx, 0x2Du);               /* 0xB4 bit-reversed */
}

static void cs_pin_not_in_function_selects_nothing(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinInput(T_CS0);   /* no pull, no driver: a 1 MHz frame sees whatever the pad floats to... */
    SpiTest_PinGpioOut(T_CS0, 1);   /* ...so hold it high as a GPIO */
    EXPECT_EQ(run(&f), 0xFFu);                  /* MISO undriven: the board pull-up */
    EXPECT_EQ(s_probe.selects, 0u);
    EXPECT_EQ(s_probe.rxBits, 0u);
}

static void cs_held_low_by_gpio_selects_the_chip(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinGpioOut(T_CS0, 0);
    EXPECT_EQ(run(&f), 0x2Du);
    EXPECT_EQ(s_probe.rx, 0xB4u);
    EXPECT_EQ(s_probe.deselects, 0u);           /* the window stays open: CS never rises */
}

static void sclk_not_in_function_clocks_nothing(void)
{
    SpiWire_Frame f = frame(0xB4u);
    SpiTest_PinInput(T_SCLK);
    EXPECT_EQ(run(&f), 0u);
    EXPECT_EQ(s_probe.selects, 1u);
    EXPECT_EQ(s_probe.rxBits, 0u);
}

static void miso_not_routed_reads_zero(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.misoRouted = 0u;
    EXPECT_EQ(run(&f), 0u);
    EXPECT_EQ(s_probe.rx, 0xB4u);
}

static void cs_inactive_level_low_keeps_the_chip_selected(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.csIdleHigh = 0u;        /* SPC58 MCR.PCSIS left 0: the line idles low */
    EXPECT_EQ(run(&f), 0xFFu);   /* the unit drives the line HIGH during the frame: nobody answers */
    EXPECT_EQ(s_probe.selects, 0u);
}

static void continuous_frames_share_one_window(void)
{
    SpiWire_Frame a = frame(0x12u), b;
    a.cont = 1u;
    (void)run(&a);
    b = frame(0x34u);
    EXPECT_EQ(SpiWire_Duration(&b), 16u * 500u + 100u);   /* no lead: CS is already low */
    (void)run(&b);
    EXPECT_EQ(s_probe.selects, 1u);
    EXPECT_EQ(s_probe.deselects, 1u);
    EXPECT_EQ(s_probe.rx, 0x1234u);
    EXPECT_EQ(s_probe.rxBits, 16u);
}

static void duration_counts_lead_bits_and_trail(void)
{
    SpiWire_Frame f = frame(0u);
    EXPECT_EQ(SpiWire_Duration(&f), 100u + 16u * 500u + 100u);
    f.cont = 1u;
    EXPECT_EQ(SpiWire_Duration(&f), 100u + 16u * 500u);
}

static void short_lead_loses_the_first_bit(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.leadNs = 20u;           /* the probe needs 50 ns */
    (void)run(&f);
    EXPECT_EQ(s_probe.rxBits, 7u);
    EXPECT_EQ(s_probe.rx, 0xB4u & 0x7Fu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void short_trail_loses_the_last_bit(void)
{
    SpiWire_Frame f = frame(0xB4u);
    f.trailNs = 20u;
    (void)run(&f);
    EXPECT_EQ(s_probe.rxBits, 7u);
    EXPECT_EQ(s_probe.rx, 0xB4u >> 1);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void short_idle_is_flagged_to_the_chip(void)
{
    SpiWire_Frame f = frame(0xB4u), g;
    (void)SpiWire_Transfer(&f);               /* CS rises at the frame's end */
    g = frame(0xB4u);
    g.startNs = f.startNs + SpiWire_Duration(&f) + 50u;   /* 50 ns later; the probe needs 100 ns */
    (void)SpiWire_Transfer(&g);
    EXPECT_EQ(s_probe.flags, SPIWIRE_SEL_IDLE_SHORT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void overclocking_corrupts_bits_the_same_way_each_run(void)
{
    SpiWire_Frame f = frame(0xFFFFu);
    uint32_t first;
    f.bits = 16u;
    f.halfPeriodNs = 25u;     /* 20 MHz, the probe allows 10 MHz */
    (void)run(&f);
    first = s_probe.rx;
    EXPECT_TRUE(first != 0xFFFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    setup();
    f = frame(0xFFFFu);
    f.bits = 16u;
    f.halfPeriodNs = 25u;
    (void)run(&f);
    EXPECT_EQ(s_probe.rx, first);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, matching_modes_carry_both_directions),
    TLIB_CASE(0, master_mode0_chip_mode1_shifts_the_read),
    TLIB_CASE(0, master_mode1_chip_mode0_shifts_the_write),
    TLIB_CASE(0, lsb_first_master_reverses_the_byte),
    TLIB_CASE(0, cs_pin_not_in_function_selects_nothing),
    TLIB_CASE(0, cs_held_low_by_gpio_selects_the_chip),
    TLIB_CASE(0, sclk_not_in_function_clocks_nothing),
    TLIB_CASE(0, miso_not_routed_reads_zero),
    TLIB_CASE(0, cs_inactive_level_low_keeps_the_chip_selected),
    TLIB_CASE(0, continuous_frames_share_one_window),
    TLIB_CASE(0, duration_counts_lead_bits_and_trail),
    TLIB_CASE(0, short_lead_loses_the_first_bit),
    TLIB_CASE(0, short_trail_loses_the_last_bit),
    TLIB_CASE(0, short_idle_is_flagged_to_the_chip),
    TLIB_CASE(0, overclocking_corrupts_bits_the_same_way_each_run),
};

const Tlib_Suite Suite_SpiWire = { "SpiWire", setup, s_cases, TLIB_COUNT(s_cases) };
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the build stops with `fatal error: 'spi_wire.h' file not found` (included from `tests/spi_test.h`).

- [ ] **Step 3: Add the bench to the vmcu core and the build**

`vmcu/vmcu.h` (1 edit):

```c id=t1-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
int  Vmcu_PinState(uint16_t pin);   /* 0, 1, or -1 when floating (no randomness; for display/tests) */
int  Vmcu_LedOn(uint16_t pin);

/* ---------- lifecycle ---------- */
=======
int  Vmcu_PinState(uint16_t pin);   /* 0, 1, or -1 when floating (no randomness; for display/tests) */
int  Vmcu_LedOn(uint16_t pin);

/* ---------- SPI bench: the chips on the SPI bus and how the board wires them (generated Bench_Cfg.c) ---------- */
#define VMCU_SPI_CS_LINES 2u

typedef struct {
    uint16_t sclk, mosi, miso;           /* pin IDs of the SPI unit's signals on this board */
    uint16_t cs[VMCU_SPI_CS_LINES];      /* pin of chip-select line 0 and 1 */
    uint8_t  sclkAlt, mosiAlt;           /* alternate function that connects the pin to the SPI unit */
    uint8_t  csAlt[VMCU_SPI_CS_LINES];
    uint8_t  misoSelect;                 /* SPC58 IMCR / AURIX PISEL.MRIS value that selects the MISO pin */
    uint8_t  misoBoardPull;              /* VMCU_PULL_*: resistor on the board's MISO net */
    uint8_t  clockDiv;                   /* SPI module clock = AURIX fSOURCE / clockDiv, SPC58 fPER / clockDiv */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
} Vmcu_SpiBenchMcu;

typedef struct {
    uint8_t  cpol, cpha;                 /* the SBC's SPI mode */
    uint8_t  frameBits;                  /* 16, or 24 with CRC */
    uint8_t  crc;                        /* 1: the last 8 bits are a CRC-8 over the first 16 */
    uint8_t  crcPoly, crcInit;
    uint8_t  devId;
    uint8_t  wdFailLimit;                /* watchdog fails until the SBC resets the ECU */
    uint32_t sclkMaxHz;
    uint32_t leadMinNs, trailMinNs, idleMinNs;
    uint32_t wdOpenUs, wdCloseUs;        /* a trigger must come inside [open, close] after the previous one */
} Vmcu_SbcParams;

typedef struct {
    uint8_t  addrBytes;                  /* 2 or 3 */
    uint16_t pageSize;
    uint32_t sizeBytes;
    uint32_t twcNs;                      /* write cycle time */
    uint32_t sclkMaxHz;
    uint32_t leadMinNs, trailMinNs, idleMinNs;
} Vmcu_EepromParams;

typedef struct {
    const char        *name;             /* variant set, e.g. "SBC-A,EE-A,aurix-1" */
    Vmcu_SpiBenchMcu   mcu;
    Vmcu_SbcParams     sbc;
    uint8_t            sbcCs;            /* CS line the board connects the SBC to */
    Vmcu_EepromParams  eeprom;
    uint8_t            eepromCs;
} Vmcu_SpiBench;

void                 Vmcu_SetSpiBench(const Vmcu_SpiBench *bench);   /* call before Vmcu_Start/Vmcu_Reset; NULL = no SPI bus */
const Vmcu_SpiBench *Vmcu_GetSpiBench(void);

/* an external chip reset the ECU (SBC watchdog): emits a "reset" event and ends the run */
void     Vmcu_ExternalReset(const char *source, const char *text);
uint32_t Vmcu_ResetCount(void);

/* ---------- lifecycle ---------- */
>>>>>>> REPLACE
```

`vmcu/vmcu.c` (6 edits):

```c id=t1-vmcu-c-1 replace=vmcu/vmcu.c
<<<<<<< FIND
/* vmcu.c - virtual microcontroller core: time, register access, interrupts, pins, events */
#include "vmcu.h"
#include <stdio.h>
#include <stdarg.h>
=======
/* vmcu.c - virtual microcontroller core: time, register access, interrupts, pins, events */
#include "vmcu.h"
#include "spi_wire.h"
#include <stdio.h>
#include <stdarg.h>
>>>>>>> REPLACE
```

```c id=t1-vmcu-c-2 replace=vmcu/vmcu.c
<<<<<<< FIND
static int          s_paused;
static const Vmcu_BoardItem *s_board;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
=======
static int          s_paused;
static const Vmcu_BoardItem *s_board;
static const Vmcu_SpiBench *s_bench;
static uint32_t     s_resetCount;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
>>>>>>> REPLACE
```

```c id=t1-vmcu-c-3 replace=vmcu/vmcu.c
<<<<<<< FIND
}

static void advance_to(uint64_t t)
{
    uint64_t e;
    if (s_maxNs != 0u && t > s_maxNs + 1000000ull) stop_runaway();
    while ((e = VmcuF_NextEvent()) <= t) {
        if (e > s_now) s_now = e;
        VmcuF_ProcessEvent(s_now);
        emit_clock();
    }
=======
}

/* peripheral events (flavour models) and chip events (SPI bench) share one timeline */
static uint64_t next_event(void)
{
    uint64_t a = VmcuF_NextEvent(), b = SpiWire_NextEvent();
    return a < b ? a : b;
}

static void advance_to(uint64_t t)
{
    uint64_t e;
    if (s_maxNs != 0u && t > s_maxNs + 1000000ull) stop_runaway();
    while ((e = next_event()) <= t) {
        if (e > s_now) s_now = e;
        VmcuF_ProcessEvent(s_now);
        SpiWire_ProcessEvent(s_now);
        emit_clock();
    }
>>>>>>> REPLACE
```

```c id=t1-vmcu-c-4 replace=vmcu/vmcu.c
<<<<<<< FIND
    s_shownSys = s_shownTimer = 0u;
    s_shownLock = -1;
    VmcuF_Reset();
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
=======
    s_shownSys = s_shownTimer = 0u;
    s_shownLock = -1;
    s_resetCount = 0u;
    VmcuF_Reset();
    SpiBench_Reset();
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
>>>>>>> REPLACE
```

```c id=t1-vmcu-c-5 replace=vmcu/vmcu.c
<<<<<<< FIND
}

void Vmcu_RunFor(uint64_t ns)
{
    uint64_t target = s_now + ns, next;
    dispatch();
    while ((next = VmcuF_NextEvent()) <= target) {
        advance_to(next);
        dispatch();
=======
}

void Vmcu_SetSpiBench(const Vmcu_SpiBench *bench) { s_bench = bench; }
const Vmcu_SpiBench *Vmcu_GetSpiBench(void) { return s_bench; }

void Vmcu_ExternalReset(const char *source, const char *text)
{
    s_resetCount++;
    Vmcu_Warn("%s", text);
    Vmcu_Emitf("{\"type\":\"reset\",\"t\":%llu,\"source\":\"%s\",\"text\":\"%s\"}", (unsigned long long)s_now, source, text);
    s_running = 0;   /* the app's main loop ends: the ECU went through reset */
}

uint32_t Vmcu_ResetCount(void) { return s_resetCount; }

void Vmcu_RunFor(uint64_t ns)
{
    uint64_t target = s_now + ns, next;
    dispatch();
    while ((next = next_event()) <= target) {
        advance_to(next);
        dispatch();
>>>>>>> REPLACE
```

```c id=t1-vmcu-c-6 replace=vmcu/vmcu.c
<<<<<<< FIND
    uint64_t next;
    if (any_pending()) { dispatch(); return; }
    next = VmcuF_NextEvent();
    if (s_maxNs != 0u && next > s_maxNs) next = s_maxNs;
    if (s_pace > 0.0) {
=======
    uint64_t next;
    if (any_pending()) { dispatch(); return; }
    next = next_event();
    if (s_maxNs != 0u && next > s_maxNs) next = s_maxNs;
    if (s_pace > 0.0) {
>>>>>>> REPLACE
```

`tools/build.py` (3 edits):

```python id=t1-build-py-1 replace=tools/build.py
<<<<<<< FIND

def common(flavor, ref, gendir):
    sources = [os.path.join(ROOT, "vmcu", "vmcu.c")] + sorted(glob.glob(os.path.join(ROOT, "vmcu", flavor, "*.c")))
    sources += [os.path.join(ROOT, "det", "Det.c")] + driver_sources(flavor, ref) + sorted(glob.glob(os.path.join(gendir, "*.c")))
    includes = [os.path.join(ROOT, d) for d in ("vmcu", "det", os.path.join("mcal", "include"), "app")] + [gendir]
=======

def common(flavor, ref, gendir):
    sources = sorted(glob.glob(os.path.join(ROOT, "vmcu", "*.c"))) + sorted(glob.glob(os.path.join(ROOT, "vmcu", flavor, "*.c")))
    sources += [os.path.join(ROOT, "det", "Det.c")] + driver_sources(flavor, ref) + sorted(glob.glob(os.path.join(gendir, "*.c")))
    includes = [os.path.join(ROOT, d) for d in ("vmcu", "det", os.path.join("mcal", "include"), "app")] + [gendir]
>>>>>>> REPLACE
```

```python id=t1-build-py-2 replace=tools/build.py
<<<<<<< FIND


SUITE_ORDER = ["vmcu", "port", "dio", "mcu", "gpt", "app"]   # exercise-step order; other files follow


def suite_rank(path):
    stem = os.path.basename(path)[len("test_"):-len(".c")].split("_")[0]
    return (SUITE_ORDER.index(stem) if stem in SUITE_ORDER else len(SUITE_ORDER), path)


=======


SUITE_ORDER = ["vmcu", "spi_wire", "dev_eeprom", "dev_sbc", "dspi", "qspi", "port", "dio", "mcu", "gpt", "app"]   # exercise-step order; other files follow


def suite_rank(path):
    stem = os.path.basename(path)[len("test_"):-len(".c")]
    ranks = [i for i, s in enumerate(SUITE_ORDER) if stem == s or stem.startswith(s + "_")]
    return (ranks[0] if ranks else len(SUITE_ORDER), path)


>>>>>>> REPLACE
```

```python id=t1-build-py-3 replace=tools/build.py
<<<<<<< FIND
    other = "spc58" if flavor == "aurix" else "aurix"
    tests = [f for f in sorted(glob.glob(os.path.join(ROOT, "tests", "test_*.c")))
             if os.path.basename(f) not in ("test_main.c", "test_vmcu_%s.c" % other)]
    sources += [os.path.join(ROOT, "app", "App.c"), os.path.join(ROOT, "app", "DoorLock.c"),
                os.path.join(ROOT, "tests", "test_main.c")] + tests + [write_suites(flavor, tests)]
=======
    other = "spc58" if flavor == "aurix" else "aurix"
    tests = [f for f in sorted(glob.glob(os.path.join(ROOT, "tests", "test_*.c")))
             if os.path.basename(f) != "test_main.c" and not os.path.basename(f).endswith("_%s.c" % other)]
    sources += [os.path.join(ROOT, "app", "App.c"), os.path.join(ROOT, "app", "DoorLock.c"),
                os.path.join(ROOT, "tests", "test_main.c")] + tests + [write_suites(flavor, tests)]
>>>>>>> REPLACE
```

`vmcu/spi_wire.h`:

```c id=t1-spi-wire-h create=vmcu/spi_wire.h
/* spi_wire.h - vmcu-internal: the SPI wire and the chips on it.
 * The flavour models (DSPI, QSPI) hand each frame to SpiWire_Transfer; the wire clocks it bit by bit
 * into the selected chip as that chip's own SPI mode samples it. Tests include this header too. */
#ifndef SPI_WIRE_H
#define SPI_WIRE_H

#include "vmcu.h"

/* ---------- a chip on the bus ---------- */
#define SPIWIRE_SEL_IDLE_SHORT 1u   /* CS was high for less than the chip's minimum before this window */

typedef struct {
    const char *name;
    uint8_t     cpol, cpha;          /* the chip's sampling mode */
    uint8_t     autoMode;            /* 1: mode 0 or 3, from the SCLK level when CS falls (25xx EEPROMs) */
    uint32_t    sclkMaxHz, leadMinNs, trailMinNs, idleMinNs;
    void      (*select)(void *ctx, int selected, uint32_t flags);   /* CS fell (1) or rose (0) */
    void      (*rx)(void *ctx, int bit);                            /* a bit sampled on MOSI */
    int       (*tx)(void *ctx);                                     /* next bit on MISO, -1 = not driving */
    uint64_t  (*nextEvent)(void *ctx);                              /* UINT64_MAX if none */
    void      (*processEvent)(void *ctx, uint64_t t);
    void       *ctx;
} SpiWire_Slave;

/* ---------- one frame as the SPI unit clocks it ---------- */
typedef struct {
    uint8_t  cs;                     /* CS line 0..VMCU_SPI_CS_LINES-1, 0xFF = none */
    uint8_t  cpol, cpha, lsbFirst;   /* master format (SPI mode numbering: CPHA 0 = sample on leading edge) */
    uint8_t  bits;                   /* 1..32 */
    uint8_t  cont;                   /* keep CS asserted after this frame */
    uint8_t  csDriven;               /* the unit drives the CS output (AURIX SSOC.OEN) */
    uint8_t  csIdleHigh;             /* level the unit drives while CS is inactive (SPC58 MCR.PCSIS, AURIX !SSOC.AOL) */
    uint8_t  misoRouted;             /* the unit's MISO input selects the board's MISO pin */
    uint32_t halfPeriodNs;           /* half an SCLK period */
    uint32_t leadNs, trailNs;        /* CS to first edge, last edge to CS */
    uint64_t startNs;                /* when CS (or, inside a window, the frame) starts */
    uint32_t mosi;
} SpiWire_Frame;

uint64_t SpiWire_Duration(const SpiWire_Frame *f);   /* lead (new window) + bits x 2 x half + trail (unless cont) */
uint32_t SpiWire_Transfer(const SpiWire_Frame *f);   /* clocks the frame; returns MISO as the master sampled it */
int      SpiWire_Selected(uint8_t cs);               /* CS line currently inside a window */

/* ---------- bench lifecycle (vmcu.c) ---------- */
void     SpiWire_Reset(void);
void     SpiWire_Attach(uint8_t cs, const SpiWire_Slave *slave);   /* NULL detaches */
uint64_t SpiWire_NextEvent(void);
void     SpiWire_ProcessEvent(uint64_t t);
void     SpiBench_Reset(void);                       /* wire + chips from the bench set with Vmcu_SetSpiBench */

/* ---------- the chips ---------- */
const SpiWire_Slave *DevEeprom_Init(const Vmcu_EepromParams *p);
const SpiWire_Slave *DevSbc_Init(const Vmcu_SbcParams *p);

/* test access to chip state */
uint8_t  DevEeprom_Peek(uint32_t addr);
void     DevEeprom_Poke(uint32_t addr, uint8_t v);
uint8_t  DevEeprom_Status(void);
uint8_t  DevSbc_Reg(uint8_t addr);
uint8_t  DevSbc_Crc8(uint8_t hi, uint8_t lo);

/* SBC register map (LSBC datasheet section 5) */
#define SBC_REG_DEV_ID  0x00u
#define SBC_REG_MODE    0x01u
#define SBC_REG_WD_CFG  0x02u
#define SBC_REG_WD_TRIG 0x03u
#define SBC_REG_STATUS  0x04u
#define SBC_REG_RST_CNT 0x05u
#define SBC_MODE_INIT    0u
#define SBC_MODE_NORMAL  1u
#define SBC_MODE_STANDBY 2u
#define SBC_MODE_SLEEP   3u
#define SBC_WD_CFG_EN    0x01u
#define SBC_ST_SPIERR    0x01u
#define SBC_ST_CRCERR    0x02u
#define SBC_ST_WDFAIL    0x04u
#define SBC_ST_WAKE      0x08u

/* EEPROM commands and status (LEE25 datasheet sections 5 and 6) */
#define EE_CMD_WRSR 0x01u
#define EE_CMD_WRITE 0x02u
#define EE_CMD_READ 0x03u
#define EE_CMD_WRDI 0x04u
#define EE_CMD_RDSR 0x05u
#define EE_CMD_WREN 0x06u
#define EE_ST_WIP 0x01u
#define EE_ST_WEL 0x02u
#define EE_ST_BP_SHIFT 2u
#define EE_ST_BP_MASK  0x0Cu

#endif /* SPI_WIRE_H */
```

`vmcu/spi_wire.c`:

```c id=t1-spi-wire-c create=vmcu/spi_wire.c
/* spi_wire.c - the SPI bus between the MCU's SPI unit and the chips on the board.
 * Each frame is clocked edge by edge: the master and the chip each sample and shift on the edges
 * their OWN SPI mode names, so a mode, bit-order or length mismatch corrupts data as on real hardware.
 * The pads decide what reaches the wire: a pin not in its SPI function carries its GPIO level instead. */
#include "spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

/* warnings, once per line and kind until the next reset */
#define W_IDLE  1u
#define W_LEAD  2u
#define W_TRAIL 4u
#define W_FAST  8u

static const SpiWire_Slave *s_slave[VMCU_SPI_CS_LINES];
static uint8_t  s_inWindow[VMCU_SPI_CS_LINES];   /* chip was told it is selected */
static uint8_t  s_unitOpen[VMCU_SPI_CS_LINES];   /* the unit's last frame on this line kept CS asserted */
static uint64_t s_releasedAt[VMCU_SPI_CS_LINES]; /* when CS last rose, NEVER since reset */
static uint8_t  s_cpolS[VMCU_SPI_CS_LINES], s_cphaS[VMCU_SPI_CS_LINES];   /* chip mode in this window */
static int      s_misoLine[VMCU_SPI_CS_LINES];   /* bit the chip drives on MISO, -1 = not driving */
static uint8_t  s_dropFirst[VMCU_SPI_CS_LINES];  /* lead too short: the chip misses its first sample */
static uint8_t  s_warned[VMCU_SPI_CS_LINES];
static uint32_t s_rng;

static uint32_t rnd(void)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return s_rng >> 16;
}

void SpiWire_Reset(void)
{
    uint8_t i;
    memset(s_slave, 0, sizeof s_slave);
    memset(s_inWindow, 0, sizeof s_inWindow);
    memset(s_unitOpen, 0, sizeof s_unitOpen);
    memset(s_dropFirst, 0, sizeof s_dropFirst);
    memset(s_warned, 0, sizeof s_warned);
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        s_releasedAt[i] = NEVER;
        s_misoLine[i] = -1;
    }
    s_rng = 0xC0FFEEu;
}

void SpiWire_Attach(uint8_t cs, const SpiWire_Slave *slave)
{
    if (cs < VMCU_SPI_CS_LINES) s_slave[cs] = slave;
}

int SpiWire_Selected(uint8_t cs)
{
    return cs < VMCU_SPI_CS_LINES && s_inWindow[cs];
}

uint64_t SpiWire_NextEvent(void)
{
    uint64_t e = NEVER, x;
    uint8_t i;
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        if (s_slave[i] == NULL || s_slave[i]->nextEvent == NULL) continue;
        x = s_slave[i]->nextEvent(s_slave[i]->ctx);
        if (x < e) e = x;
    }
    return e;
}

void SpiWire_ProcessEvent(uint64_t t)
{
    uint8_t i;
    for (i = 0u; i < VMCU_SPI_CS_LINES; i++) {
        if (s_slave[i] == NULL || s_slave[i]->nextEvent == NULL) continue;
        if (s_slave[i]->nextEvent(s_slave[i]->ctx) <= t) s_slave[i]->processEvent(s_slave[i]->ctx, t);
    }
}

void SpiBench_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    SpiWire_Reset();
    if (b == NULL) return;
}

uint64_t SpiWire_Duration(const SpiWire_Frame *f)
{
    uint64_t d = (uint64_t)f->bits * 2u * f->halfPeriodNs;
    if (f->cs >= VMCU_SPI_CS_LINES || !s_unitOpen[f->cs]) d += f->leadNs;
    if (!f->cont) d += f->trailNs;
    return d;
}

/* ---------------------------------------------------------------- pads */
static int pin_in_function(uint16_t pin, uint8_t alt)
{
    Vmcu_PinCfg c;
    return VmcuF_PinInfo(pin, &c) && c.isOutput && c.mode == alt;
}

static int miso_undriven_level(const Vmcu_SpiBench *b)
{
    Vmcu_PinCfg c;
    if (b->mcu.misoBoardPull == VMCU_PULL_UP) return 1;
    if (b->mcu.misoBoardPull == VMCU_PULL_DOWN) return 0;
    if (VmcuF_PinInfo(b->mcu.miso, &c) && c.pull == VMCU_PULL_UP) return 1;
    if (VmcuF_PinInfo(b->mcu.miso, &c) && c.pull == VMCU_PULL_DOWN) return 0;
    return (int)(rnd() & 1u);   /* floating */
}

/* what the master's MISO input reads for one sample */
static int miso_sample(const Vmcu_SpiBench *b, const SpiWire_Frame *f, int driven)
{
    Vmcu_PinCfg c;
    if (!f->misoRouted || !VmcuF_PinInfo(b->mcu.miso, &c) || !c.inputEnabled) return 0;
    if (c.isOutput) return c.outLevel;   /* the pin drives the net itself */
    return driven >= 0 ? driven : miso_undriven_level(b);
}

static void warn_once(uint8_t cs, uint8_t kind, const char *fmt, unsigned long a, unsigned long b2)
{
    if (s_warned[cs] & kind) return;
    s_warned[cs] |= kind;
    Vmcu_Warn(fmt, (unsigned)cs, s_slave[cs]->name, a, b2);
}

/* ---------------------------------------------------------------- one frame */
uint32_t SpiWire_Transfer(const SpiWire_Frame *f)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    const SpiWire_Slave *sl = NULL;
    uint64_t end = f->startNs + SpiWire_Duration(f);
    uint32_t w = 0u, mask = f->bits >= 32u ? 0xFFFFFFFFu : ((1u << f->bits) - 1u), slaveRx = 0u;
    unsigned slaveRxBits = 0u, slaveSamples = 0u, slaveSeen = 0u, e, nEdges;
    int lowDuring = 0, lowAfter = 0, active = 0, fast = 0, mosiFn, trailShort = 0;
    int mIdx, clk;
    uint8_t cs = f->cs, cpolS = 0u, cphaS = 0u;

    if (b == NULL) return 0u;
    if (cs < VMCU_SPI_CS_LINES) {
        sl = s_slave[cs];
        if (pin_in_function(b->mcu.cs[cs], b->mcu.csAlt[cs])) {
            if (f->csDriven) {
                lowDuring = f->csIdleHigh ? 1 : 0;         /* chips are active low */
                lowAfter = f->cont ? lowDuring : !f->csIdleHigh;
            }                                              /* else the unit's CS output stays passive (high) */
        } else {
            lowDuring = lowAfter = Vmcu_PinLevel(b->mcu.cs[cs]) == 0;   /* GPIO level, pull or floating */
        }
    }
    if (sl != NULL) {
        if (s_inWindow[cs] && !lowDuring) {                /* CS went high between frames */
            sl->select(sl->ctx, 0, 0u);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = f->startNs;
        }
        if (lowDuring && !s_inWindow[cs]) {                /* CS falls: a new window */
            uint32_t flags = 0u;
            if (s_releasedAt[cs] != NEVER && f->startNs - s_releasedAt[cs] < sl->idleMinNs) {
                flags |= SPIWIRE_SEL_IDLE_SHORT;
                warn_once(cs, W_IDLE, "SPI CS%u (%s): CS high for %lu ns before this frame, the chip needs %lu ns (datasheet section 3)",
                          (unsigned long)(f->startNs - s_releasedAt[cs]), (unsigned long)sl->idleMinNs);
            }
            s_cpolS[cs] = sl->autoMode ? f->cpol : sl->cpol;
            s_cphaS[cs] = sl->autoMode ? f->cpol : sl->cpha;
            s_dropFirst[cs] = 0u;
            if (f->leadNs < sl->leadMinNs) {
                s_dropFirst[cs] = 1u;
                warn_once(cs, W_LEAD, "SPI CS%u (%s): CS lead time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its first bit is lost",
                          (unsigned long)f->leadNs, (unsigned long)sl->leadMinNs);
            }
            sl->select(sl->ctx, 1, flags);
            s_inWindow[cs] = 1u;
            s_misoLine[cs] = -1;
            if (s_cphaS[cs] == 0u) s_misoLine[cs] = sl->tx(sl->ctx);   /* CPHA 0: first bit valid at CS fall */
        }
        active = s_inWindow[cs];
        cpolS = s_cpolS[cs];
        cphaS = s_cphaS[cs];
        if (active && f->halfPeriodNs > 0u && 1000000000ull > (uint64_t)sl->sclkMaxHz * 2u * f->halfPeriodNs) {
            fast = 1;
            warn_once(cs, W_FAST, "SPI CS%u (%s): SCLK %lu Hz is above the chip's maximum %lu Hz (datasheet section 3): bits are corrupted",
                      (unsigned long)(1000000000ull / (2ull * f->halfPeriodNs)), (unsigned long)sl->sclkMaxHz);
        }
        if (active && !lowAfter && f->trailNs < sl->trailMinNs) {
            trailShort = 1;
            warn_once(cs, W_TRAIL, "SPI CS%u (%s): CS trail time %lu ns is below the chip's minimum %lu ns (datasheet section 3): its last bit is lost",
                      (unsigned long)f->trailNs, (unsigned long)sl->trailMinNs);
        }
    }

    nEdges = pin_in_function(b->mcu.sclk, b->mcu.sclkAlt) ? 2u * f->bits : 0u;
    mosiFn = pin_in_function(b->mcu.mosi, b->mcu.mosiAlt);
    if (active && trailShort) {                          /* count the chip's samples to know which is last */
        int c = f->cpol;
        for (e = 0u; e < nEdges; e++) {
            c ^= 1;
            if ((cphaS == 0u) == ((uint8_t)c != cpolS)) slaveSamples++;
        }
    }

    mIdx = f->cpha == 0u ? 0 : -1;                       /* CPHA 0: the master presents bit 0 before the first edge */
    clk = f->cpol;
    for (e = 0u; e < nEdges; e++) {
        int mosiNow, misoNow, mLead, sLead;
        clk ^= 1;
        mLead = (uint8_t)clk != f->cpol;                 /* edge away from the master's idle level */
        sLead = (uint8_t)clk != cpolS;
        if (!mosiFn) mosiNow = Vmcu_PinLevel(b->mcu.mosi);
        else if (mIdx < 0) mosiNow = 0;
        else {
            unsigned k = (unsigned)mIdx < f->bits ? (unsigned)mIdx : f->bits - 1u;
            mosiNow = (int)((f->lsbFirst ? f->mosi >> k : f->mosi >> (f->bits - 1u - k)) & 1u);
        }
        misoNow = miso_sample(b, f, active ? s_misoLine[cs] : -1);
        /* sample first (the value before this edge's shift), then shift */
        if (active && ((cphaS == 0u) == sLead)) {
            int bit = mosiNow ^ (fast && (rnd() & 7u) == 0u);
            slaveSeen++;
            if (s_dropFirst[cs]) s_dropFirst[cs] = 0u;
            else if (!(trailShort && slaveSeen == slaveSamples)) {
                sl->rx(sl->ctx, bit);
                slaveRx = (slaveRx << 1) | (uint32_t)bit;
                slaveRxBits++;
            }
        }
        if ((f->cpha == 0u) == mLead) {
            int bit = misoNow ^ (fast && (rnd() & 7u) == 0u);
            if (f->lsbFirst) w = (w >> 1) | ((uint32_t)bit << (f->bits - 1u));
            else w = (w << 1) | (uint32_t)bit;
        }
        if ((f->cpha == 0u) != mLead) mIdx++;            /* the master shifts on its other edge */
        if (active && ((cphaS == 0u) != sLead)) s_misoLine[cs] = sl->tx(sl->ctx);
    }
    w &= mask;

    if (cs < VMCU_SPI_CS_LINES) {
        s_unitOpen[cs] = f->cont;
        if (sl != NULL && s_inWindow[cs] && !lowAfter) {
            sl->select(sl->ctx, 0, 0u);
            s_inWindow[cs] = 0u;
            s_releasedAt[cs] = end;
        } else if (sl == NULL && !lowAfter) {
            s_releasedAt[cs] = end;
        }
    }
    Vmcu_Emitf("{\"type\":\"spi\",\"t\":%llu,\"t0\":%llu,\"cs\":%d,\"slave\":\"%s\",\"bits\":%u,\"cpol\":%u,\"cpha\":%u,\"lsb\":%u,"
               "\"halfPeriodNs\":%lu,\"tLeadNs\":%lu,\"tTrailNs\":%lu,\"cont\":%u,\"mosi\":%lu,\"miso\":%lu,\"slaveRx\":%lu,\"slaveRxBits\":%u}",
               (unsigned long long)end, (unsigned long long)f->startNs, cs < VMCU_SPI_CS_LINES ? (int)cs : -1,
               sl != NULL ? sl->name : "none", (unsigned)f->bits, (unsigned)f->cpol, (unsigned)f->cpha, (unsigned)f->lsbFirst,
               (unsigned long)f->halfPeriodNs, (unsigned long)f->leadNs, (unsigned long)f->trailNs, (unsigned)f->cont,
               (unsigned long)(f->mosi & mask), (unsigned long)w, (unsigned long)slaveRx, slaveRxBits);
    return w;
}
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . t1-vmcu-h-1 t1-vmcu-c-1 t1-vmcu-c-2 t1-vmcu-c-3 t1-vmcu-c-4 t1-vmcu-c-5 t1-vmcu-c-6 t1-build-py-1 t1-build-py-2 t1-build-py-3 t1-spi-wire-h t1-spi-wire-c
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0` and `python tools/build.py test --flavor spc58 --ref --step 0`
Expected: `Step 0 · SpiWire: 15/15 passed`, then `RESULT (aurix, reference): 33/33 passed` and `RESULT (spc58, reference): 32/32 passed`.

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 101/101 passed` and `RESULT (spc58, reference): 100/100 passed` (sub-project 1's tests are unchanged).

- [ ] **Step 5: Commit**

```bash
git add vmcu/vmcu.h vmcu/vmcu.c vmcu/spi_wire.h vmcu/spi_wire.c tools/build.py tests/spi_test.h tests/test_spi_wire.c
git commit -m "feat(mcal-lab): add SPI bench and bit-level SPI wire with timing checks" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: LEE25 EEPROM

**Files:**
- Create: `vmcu/dev_eeprom.c`, `tests/test_dev_eeprom.c`
- Modify: `vmcu/spi_wire.c` (attach the EEPROM in `SpiBench_Reset`)

**Interfaces:**
- Consumes: Task 1's `SpiWire_Slave`, `SpiWire_Frame`, `SpiWire_Transfer`, `SpiWire_Duration`, `SpiTest_*`, and the `EE_CMD_*` / `EE_ST_*` macros in `spi_wire.h`.
- Produces: `DevEeprom_Init(const Vmcu_EepromParams *) -> const SpiWire_Slave *`, `DevEeprom_Peek(addr)`, `DevEeprom_Poke(addr, v)`, `DevEeprom_Status()` (status register incl. live `WIP`). The bench attaches the EEPROM on `bench->eepromCs`.

Behaviour (spec §6.1): mode 0 or 3 picked from the SCLK level at CS fall, MSB first; command, address and data in one CS window. `WREN` / `WRDI` / `WRSR` / `WRITE` act when CS rises on a whole byte; a `WRITE` is latched into a page buffer that wraps inside the page, skips protected blocks (`BP1:BP0` = none, upper quarter, upper half, all), clears `WEL` and leaves the part busy for tWC, answering only `RDSR`. SO is driven only for `RDSR` data and `READ` data; otherwise the board pull decides. The array starts erased (0xFF).

- [ ] **Step 1: Write the failing EEPROM tests**

`tests/test_dev_eeprom.c`:

```c id=t2-test-dev-eeprom-c create=tests/test_dev_eeprom.c
/* test_eeprom.c - step 0: the LEE25 EEPROM on CS1, driven straight through the wire */
#include "spi_test.h"
#include <string.h>

static uint8_t s_cpol, s_cpha;

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    s_cpol = 0u;
    s_cpha = 0u;
}

/* one CS window on CS1: n bytes at 1 MHz, CS held between them; rx gets MISO as the master read it */
static void xfer(const uint8_t *tx, uint8_t *rx, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n; i++) {
        SpiWire_Frame f;
        uint32_t w;
        memset(&f, 0, sizeof f);
        f.cs = 1u;
        f.cpol = s_cpol;
        f.cpha = s_cpha;
        f.bits = 8u;
        f.cont = (i + 1u < n) ? 1u : 0u;
        f.csDriven = 1u;
        f.csIdleHigh = 1u;
        f.misoRouted = 1u;
        f.halfPeriodNs = 500u;
        f.leadNs = 200u;
        f.trailNs = 200u;
        f.startNs = Vmcu_Now();
        f.mosi = tx[i];
        Vmcu_RunFor(SpiWire_Duration(&f));
        w = SpiWire_Transfer(&f);
        if (rx) rx[i] = (uint8_t)w;
    }
    Vmcu_RunFor(1000u);   /* CS high longer than tCSH */
}

static void cmd(uint8_t c) { xfer(&c, NULL, 1u); }

static uint8_t rdsr(void)
{
    uint8_t tx[2] = { EE_CMD_RDSR, 0u }, rx[2];
    xfer(tx, rx, 2u);
    return rx[1];
}

static void read_bytes(uint16_t addr, uint8_t *out, uint32_t n)
{
    uint8_t tx[16] = { EE_CMD_READ, (uint8_t)(addr >> 8), (uint8_t)addr }, rx[16];
    xfer(tx, rx, 3u + n);
    memcpy(out, &rx[3], n);
}

static void write_bytes(uint16_t addr, const uint8_t *data, uint32_t n)
{
    uint8_t tx[16] = { EE_CMD_WRITE, (uint8_t)(addr >> 8), (uint8_t)addr };
    memcpy(&tx[3], data, n);
    xfer(tx, NULL, 3u + n);
}

static void read_returns_the_array(void)
{
    uint8_t got[2];
    DevEeprom_Poke(0x0100u, 0x5Au);
    read_bytes(0x0100u, got, 2u);
    EXPECT_EQ(got[0], 0x5Au);
    EXPECT_EQ(got[1], 0xFFu);   /* erased */
}

static void so_is_not_driven_during_command_and_address(void)
{
    uint8_t tx[4] = { EE_CMD_READ, 0x00u, 0x00u, 0x00u }, rx[4];
    DevEeprom_Poke(0u, 0x00u);
    xfer(tx, rx, 4u);
    EXPECT_EQ(rx[0], 0xFFu);    /* the board pull-up */
    EXPECT_EQ(rx[2], 0xFFu);
    EXPECT_EQ(rx[3], 0x00u);
}

static void write_without_wren_is_ignored(void)
{
    uint8_t d = 0x11u;
    write_bytes(0x0010u, &d, 1u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xFFu);
    EXPECT_EQ(rdsr(), 0u);
}

static void wren_sets_wel(void)
{
    cmd(EE_CMD_WREN);
    EXPECT_EQ(rdsr(), EE_ST_WEL);
    cmd(EE_CMD_WRDI);
    EXPECT_EQ(rdsr(), 0u);
}

static void write_commits_at_cs_rise_and_stays_busy_for_twc(void)
{
    uint8_t d[2] = { 0xAAu, 0xBBu };
    cmd(EE_CMD_WREN);
    write_bytes(0x0010u, d, 2u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xAAu);
    EXPECT_EQ(DevEeprom_Peek(0x0011u), 0xBBu);
    EXPECT_EQ(rdsr(), EE_ST_WIP);            /* WEL cleared, busy */
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(rdsr(), 0u);
}

static void busy_part_answers_only_rdsr(void)
{
    uint8_t d = 0x22u, got;
    DevEeprom_Poke(0x0040u, 0x33u);
    cmd(EE_CMD_WREN);
    write_bytes(0x0010u, &d, 1u);
    read_bytes(0x0040u, &got, 1u);
    EXPECT_EQ(got, 0xFFu);                   /* ignored: SO floats to the pull-up */
    Vmcu_RunFor(5000000u);
    read_bytes(0x0040u, &got, 1u);
    EXPECT_EQ(got, 0x33u);
}

static void write_wraps_inside_the_page(void)
{
    uint8_t d[2] = { 0x01u, 0x02u };
    cmd(EE_CMD_WREN);
    write_bytes(0x001Fu, d, 2u);             /* 32-byte pages: 0x1F then back to 0x00 */
    EXPECT_EQ(DevEeprom_Peek(0x001Fu), 0x01u);
    EXPECT_EQ(DevEeprom_Peek(0x0000u), 0x02u);
    EXPECT_EQ(DevEeprom_Peek(0x0020u), 0xFFu);
}

static void write_ending_off_a_byte_boundary_is_aborted(void)
{
    uint8_t tx[4] = { EE_CMD_WRITE, 0x00u, 0x10u, 0x44u };
    SpiWire_Frame f;
    cmd(EE_CMD_WREN);
    /* the whole write, then 4 extra bits before CS rises */
    {
        uint32_t i;
        for (i = 0u; i < 5u; i++) {
            memset(&f, 0, sizeof f);
            f.cs = 1u;
            f.bits = (i == 4u) ? 4u : 8u;
            f.cont = (i < 4u) ? 1u : 0u;
            f.csDriven = 1u;
            f.csIdleHigh = 1u;
            f.misoRouted = 1u;
            f.halfPeriodNs = 500u;
            f.leadNs = 200u;
            f.trailNs = 200u;
            f.startNs = Vmcu_Now();
            f.mosi = (i < 4u) ? tx[i] : 0u;
            Vmcu_RunFor(SpiWire_Duration(&f));
            (void)SpiWire_Transfer(&f);
        }
    }
    Vmcu_RunFor(1000u);
    EXPECT_EQ(DevEeprom_Peek(0x0010u), 0xFFu);
    EXPECT_EQ(rdsr(), EE_ST_WEL);            /* nothing programmed, WEL still set */
}

static void block_protect_all_blocks_every_write(void)
{
    uint8_t tx[2] = { EE_CMD_WRSR, 0x0Cu }, d = 0x55u;
    cmd(EE_CMD_WREN);
    xfer(tx, NULL, 2u);
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(rdsr(), 0x0Cu);
    cmd(EE_CMD_WREN);
    write_bytes(0x0000u, &d, 1u);
    EXPECT_EQ(DevEeprom_Peek(0x0000u), 0xFFu);
}

static void mode3_works_too(void)
{
    uint8_t got;
    s_cpol = 1u;
    s_cpha = 1u;
    DevEeprom_Poke(0x0200u, 0xC3u);
    read_bytes(0x0200u, &got, 1u);
    EXPECT_EQ(got, 0xC3u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, read_returns_the_array),
    TLIB_CASE(0, so_is_not_driven_during_command_and_address),
    TLIB_CASE(0, write_without_wren_is_ignored),
    TLIB_CASE(0, wren_sets_wel),
    TLIB_CASE(0, write_commits_at_cs_rise_and_stays_busy_for_twc),
    TLIB_CASE(0, busy_part_answers_only_rdsr),
    TLIB_CASE(0, write_wraps_inside_the_page),
    TLIB_CASE(0, write_ending_off_a_byte_boundary_is_aborted),
    TLIB_CASE(0, block_protect_all_blocks_every_write),
    TLIB_CASE(0, mode3_works_too),
};

const Tlib_Suite Suite_Eeprom = { "Eeprom", setup, s_cases, TLIB_COUNT(s_cases) };
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the link stops with `unresolved external symbol DevEeprom_Poke` (the linker may name another `DevEeprom_*` symbol first).

- [ ] **Step 3: Write the EEPROM and attach it**

`vmcu/dev_eeprom.c`:

```c id=t2-dev-eeprom-c create=vmcu/dev_eeprom.c
/* dev_eeprom.c - LEE25: a lab SPI EEPROM that behaves like the common 25xx parts.
 * Mode 0 or 3 (it samples SI on rising SCLK edges, shifts SO on falling ones), MSB first, 8-bit words.
 * Command, address and data travel in one CS window. A WRITE is latched and programmed when CS rises
 * on a whole byte; the part is then busy for tWC and answers only RDSR. */
#include "spi_wire.h"
#include <string.h>

#define EE_MAX_SIZE (128u * 1024u)
#define EE_MAX_PAGE 256u

typedef enum { PH_CMD, PH_ADDR, PH_DATA, PH_IGNORE } Phase;

static Vmcu_EepromParams s_p;
static uint8_t  s_mem[EE_MAX_SIZE];
static uint8_t  s_status;          /* WEL and BP bits; WIP is computed from s_busyUntil */
static uint64_t s_busyUntil;
static Phase    s_phase;
static uint8_t  s_cmd, s_byte, s_bitsIn, s_addrBytesIn;
static uint32_t s_addr, s_rxBits;
static uint8_t  s_out;             /* byte being shifted out */
static uint32_t s_txBits;          /* bits shifted out in this window */
static uint8_t  s_pend[EE_MAX_PAGE];
static uint8_t  s_pendSet[EE_MAX_PAGE];
static uint32_t s_pendCount;
static uint8_t  s_newSr;           /* value written by WRSR */
static SpiWire_Slave s_slave;

static uint8_t status_now(void)
{
    return (uint8_t)(s_status | (Vmcu_Now() < s_busyUntil ? EE_ST_WIP : 0u));
}

uint8_t DevEeprom_Status(void) { return status_now(); }
uint8_t DevEeprom_Peek(uint32_t addr) { return addr < s_p.sizeBytes ? s_mem[addr] : 0xFFu; }
void    DevEeprom_Poke(uint32_t addr, uint8_t v) { if (addr < s_p.sizeBytes) s_mem[addr] = v; }

/* BP1:BP0 protect none, the upper quarter, the upper half or all of the array */
static int protected_addr(uint32_t a)
{
    uint8_t bp = (uint8_t)((s_status & EE_ST_BP_MASK) >> EE_ST_BP_SHIFT);
    static const uint8_t quarters[4] = { 0u, 1u, 2u, 4u };
    return a >= s_p.sizeBytes - s_p.sizeBytes / 4u * quarters[bp];
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        s_phase = (flags & SPIWIRE_SEL_IDLE_SHORT) ? PH_IGNORE : PH_CMD;
        s_bitsIn = 0u;
        s_byte = 0u;
        s_rxBits = 0u;
        s_txBits = 0u;
        s_addrBytesIn = 0u;
        s_addr = 0u;
        s_pendCount = 0u;
        memset(s_pendSet, 0, sizeof s_pendSet);
        return;
    }
    /* CS rises: execute what needs a complete window */
    if (s_rxBits % 8u != 0u || s_phase == PH_IGNORE) return;   /* not on a byte boundary: aborted */
    if (s_cmd == EE_CMD_WREN && s_rxBits == 8u) s_status |= EE_ST_WEL;
    else if (s_cmd == EE_CMD_WRDI && s_rxBits == 8u) s_status &= (uint8_t)~EE_ST_WEL;
    else if (s_cmd == EE_CMD_WRSR && s_rxBits == 16u && (s_status & EE_ST_WEL)) {
        s_status = (uint8_t)(s_newSr & EE_ST_BP_MASK);         /* clears WEL */
        s_busyUntil = Vmcu_Now() + s_p.twcNs;
    } else if (s_cmd == EE_CMD_WRITE && s_phase == PH_DATA && s_pendCount > 0u && (s_status & EE_ST_WEL)) {
        uint32_t page = s_addr / s_p.pageSize * s_p.pageSize, i;
        for (i = 0u; i < s_p.pageSize; i++) {
            if (s_pendSet[i] && !protected_addr(page + i)) s_mem[page + i] = s_pend[i];
        }
        s_status &= (uint8_t)~EE_ST_WEL;
        s_busyUntil = Vmcu_Now() + s_p.twcNs;
    }
}

static void byte_in(uint8_t v)
{
    switch (s_phase) {
    case PH_CMD:
        s_cmd = v;
        if (Vmcu_Now() < s_busyUntil && v != EE_CMD_RDSR) { s_phase = PH_IGNORE; break; }   /* busy: only RDSR */
        if (v == EE_CMD_READ || v == EE_CMD_WRITE) s_phase = PH_ADDR;
        else if (v == EE_CMD_WRSR || v == EE_CMD_RDSR || v == EE_CMD_WREN || v == EE_CMD_WRDI) s_phase = PH_DATA;
        else s_phase = PH_IGNORE;
        break;
    case PH_ADDR:
        s_addr = (s_addr << 8) | v;
        if (++s_addrBytesIn == s_p.addrBytes) {
            s_addr %= s_p.sizeBytes;
            s_phase = PH_DATA;
        }
        break;
    case PH_DATA:
        if (s_cmd == EE_CMD_WRSR && s_rxBits == 16u) s_newSr = v;
        else if (s_cmd == EE_CMD_WRITE) {   /* latch into the page buffer; wraps at the page end */
            uint32_t off = (s_addr % s_p.pageSize + s_pendCount) % s_p.pageSize;
            s_pend[off] = v;
            s_pendSet[off] = 1u;
            s_pendCount++;
        }
        break;
    case PH_IGNORE:
        break;
    }
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_byte = (uint8_t)((s_byte << 1) | (bit & 1));
    s_rxBits++;
    if (++s_bitsIn == 8u) {
        s_bitsIn = 0u;
        byte_in(s_byte);
        s_byte = 0u;
    }
}

/* SO is driven only while the part has something to say: status after RDSR, data after READ's address */
static int tx(void *ctx)
{
    uint32_t n = s_txBits++;
    (void)ctx;
    if (n % 8u == 0u) {
        uint32_t byteIdx = n / 8u;
        if (s_phase == PH_DATA && s_cmd == EE_CMD_RDSR && byteIdx >= 1u) s_out = status_now();
        else if (s_phase == PH_DATA && s_cmd == EE_CMD_READ && byteIdx >= 1u + s_p.addrBytes) {
            s_out = s_mem[s_addr];
            s_addr = (s_addr + 1u) % s_p.sizeBytes;
        } else return -1;
    } else if (!(s_phase == PH_DATA && (s_cmd == EE_CMD_RDSR || s_cmd == EE_CMD_READ))) {
        return -1;
    }
    return (s_out >> (7u - n % 8u)) & 1u;
}

const SpiWire_Slave *DevEeprom_Init(const Vmcu_EepromParams *p)
{
    s_p = *p;
    if (s_p.sizeBytes > EE_MAX_SIZE) s_p.sizeBytes = EE_MAX_SIZE;
    if (s_p.pageSize > EE_MAX_PAGE) s_p.pageSize = EE_MAX_PAGE;
    memset(s_mem, 0xFF, sizeof s_mem);    /* erased */
    s_status = 0u;
    s_busyUntil = 0u;
    s_phase = PH_IGNORE;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "EEPROM";
    s_slave.autoMode = 1u;
    s_slave.sclkMaxHz = p->sclkMaxHz;
    s_slave.leadMinNs = p->leadMinNs;
    s_slave.trailMinNs = p->trailMinNs;
    s_slave.idleMinNs = p->idleMinNs;
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    return &s_slave;
}
```

`vmcu/spi_wire.c` (1 edit):

```c id=t2-spi-wire-c-1 replace=vmcu/spi_wire.c
<<<<<<< FIND
    SpiWire_Reset();
    if (b == NULL) return;
}

=======
    SpiWire_Reset();
    if (b == NULL) return;
    SpiWire_Attach(b->eepromCs, DevEeprom_Init(&b->eeprom));
}

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . t2-dev-eeprom-c t2-spi-wire-c-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0` and `python tools/build.py test --flavor spc58 --ref --step 0`
Expected: `Step 0 · Eeprom: 10/10 passed`, then `RESULT (aurix, reference): 43/43 passed` and `RESULT (spc58, reference): 42/42 passed`.

- [ ] **Step 5: Commit**

```bash
git add vmcu/dev_eeprom.c vmcu/spi_wire.c tests/test_dev_eeprom.c
git commit -m "feat(mcal-lab): add LEE25 SPI EEPROM model" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: LSBC system basis chip

**Files:**
- Create: `vmcu/dev_sbc.c`, `tests/test_dev_sbc.c`
- Modify: `vmcu/spi_wire.c` (attach the SBC in `SpiBench_Reset`)

**Interfaces:**
- Consumes: Task 1's wire and fixture, the `SBC_REG_*`, `SBC_MODE_*`, `SBC_WD_CFG_EN`, `SBC_ST_*` macros in `spi_wire.h`, `Vmcu_ExternalReset`, `Vmcu_ResetCount`.
- Produces: `DevSbc_Init(const Vmcu_SbcParams *) -> const SpiWire_Slave *`, `DevSbc_Reg(addr)`, `DevSbc_Crc8(hi, lo)` (CRC-8 with the variant's polynomial and init). The bench attaches the SBC on `bench->sbcCs`.

Behaviour (spec §6.2): frame = R/W bit, 7-bit address, 8-bit data (+ CRC byte in CRC variants), MSB first. The reply is **one frame late**: MISO in frame N carries `STATUS` and the data of frame N−1. A window with the wrong bit count, a bad CRC or a too-short CS-high time before it is ignored and sets `SPIERR` / `CRCERR`. `MODE` accepts 1..3; INIT → NORMAL starts the window watchdog when `WD_CFG.EN` = 1; `WD_CFG` is writable only in INIT. A `WD_TRIG` before the window opens, or no trigger before it closes, is a fail; at `wdFailLimit` fails the SBC calls `Vmcu_ExternalReset("SBC", ...)`, counts `RST_CNT` and returns to INIT. Reading `STATUS` clears it.

- [ ] **Step 1: Write the failing SBC tests**

`tests/test_dev_sbc.c`:

```c id=t3-test-dev-sbc-c create=tests/test_dev_sbc.c
/* test_sbc.c - step 0: the LSBC system basis chip on CS0, driven straight through the wire */
#include "spi_test.h"
#include <string.h>

static Vmcu_SpiBench s_bench;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
    SpiTest_RoutePins();
}

/* the CRC variant: 24-bit frames, CRC-8 poly 0x1D init 0xFF */
static void use_crc_variant(void)
{
    s_bench.sbc.crc = 1u;
    s_bench.sbc.frameBits = 24u;
    s_bench.sbc.crcPoly = 0x1Du;
    s_bench.sbc.crcInit = 0xFFu;
    Vmcu_Reset();
    SpiTest_RoutePins();
}

/* one frame on CS0 in mode 1 at 1 MHz, then CS high for 2 us; returns MISO */
static uint32_t frame_bits(uint32_t word, uint8_t bits, uint32_t gapNs)
{
    SpiWire_Frame f;
    uint32_t w;
    memset(&f, 0, sizeof f);
    f.cs = 0u;
    f.cpha = 1u;
    f.bits = bits;
    f.csDriven = 1u;
    f.csIdleHigh = 1u;
    f.misoRouted = 1u;
    f.halfPeriodNs = 500u;
    f.leadNs = 300u;
    f.trailNs = 300u;
    f.startNs = Vmcu_Now();
    f.mosi = word;
    Vmcu_RunFor(SpiWire_Duration(&f));
    w = SpiWire_Transfer(&f);
    Vmcu_RunFor(gapNs);
    return w;
}

static uint32_t sbc(uint32_t word) { return frame_bits(word, 16u, 2000u); }
#define RD(a)    ((uint32_t)(a) << 8)
#define WR(a, d) (0x8000u | ((uint32_t)(a) << 8) | (d))

static void reply_comes_one_frame_late(void)
{
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), 0x0000u);
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), 0x00A1u);
}

static void normal_mode_is_entered(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_NORMAL);
    EXPECT_EQ(sbc(RD(SBC_REG_MODE)), 0x0001u);   /* the write's read-back */
}

static void invalid_mode_sets_spierr(void)
{
    (void)sbc(WR(SBC_REG_MODE, 5u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void wd_cfg_is_locked_after_init(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    (void)sbc(WR(SBC_REG_WD_CFG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_WD_CFG), SBC_WD_CFG_EN);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void reading_status_clears_it(void)
{
    (void)sbc(WR(SBC_REG_DEV_ID, 0u));           /* read-only: SPIERR */
    (void)sbc(RD(SBC_REG_STATUS));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
    EXPECT_EQ(sbc(RD(SBC_REG_DEV_ID)), SBC_ST_SPIERR);   /* the cleared status, and the value read */
}

static void wrong_length_frame_is_ignored(void)
{
    (void)frame_bits(SBC_MODE_NORMAL, 8u, 2000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static void too_short_cs_high_time_is_ignored(void)
{
    (void)frame_bits(RD(SBC_REG_DEV_ID), 16u, 500u);   /* the SBC needs 1000 ns */
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void trigger_inside_the_window_is_good(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(15000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    Vmcu_RunFor(15000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void early_trigger_fails(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(2000000u);
    (void)sbc(WR(SBC_REG_WD_TRIG, 0u));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_WDFAIL);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void missed_windows_reset_the_ecu(void)
{
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(31000000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_WDFAIL);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    Vmcu_RunFor(60000000u);                      /* fails 2 and 3 */
    EXPECT_EQ(Vmcu_ResetCount(), 1u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_RST_CNT), 1u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void watchdog_disabled_in_init_never_fails(void)
{
    (void)sbc(WR(SBC_REG_WD_CFG, 0u));
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    Vmcu_RunFor(100000000u);
    EXPECT_EQ(Vmcu_ResetCount(), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static uint32_t crc_frame(uint16_t payload)
{
    return ((uint32_t)payload << 8) | DevSbc_Crc8((uint8_t)(payload >> 8), (uint8_t)payload);
}

static void crc_variant_accepts_good_crc(void)
{
    uint32_t r;
    use_crc_variant();
    (void)frame_bits(crc_frame(RD(SBC_REG_DEV_ID)), 24u, 2000u);
    r = frame_bits(crc_frame(RD(SBC_REG_DEV_ID)), 24u, 2000u);
    EXPECT_EQ(r, crc_frame(0x00A1u));
}

static void crc_variant_rejects_bad_crc(void)
{
    use_crc_variant();
    (void)frame_bits(crc_frame(WR(SBC_REG_MODE, SBC_MODE_NORMAL)) ^ 1u, 24u, 2000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_CRCERR);
}

static void crc_variant_rejects_16_bit_frames(void)
{
    use_crc_variant();
    (void)sbc(WR(SBC_REG_MODE, SBC_MODE_NORMAL));
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reply_comes_one_frame_late),
    TLIB_CASE(0, normal_mode_is_entered),
    TLIB_CASE(0, invalid_mode_sets_spierr),
    TLIB_CASE(0, wd_cfg_is_locked_after_init),
    TLIB_CASE(0, reading_status_clears_it),
    TLIB_CASE(0, wrong_length_frame_is_ignored),
    TLIB_CASE(0, too_short_cs_high_time_is_ignored),
    TLIB_CASE(0, trigger_inside_the_window_is_good),
    TLIB_CASE(0, early_trigger_fails),
    TLIB_CASE(0, missed_windows_reset_the_ecu),
    TLIB_CASE(0, watchdog_disabled_in_init_never_fails),
    TLIB_CASE(0, crc_variant_accepts_good_crc),
    TLIB_CASE(0, crc_variant_rejects_bad_crc),
    TLIB_CASE(0, crc_variant_rejects_16_bit_frames),
};

const Tlib_Suite Suite_Sbc = { "Sbc", setup, s_cases, TLIB_COUNT(s_cases) };
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the link stops with `unresolved external symbol DevSbc_Reg` (or another `DevSbc_*` symbol).

- [ ] **Step 3: Write the SBC and attach it**

`vmcu/dev_sbc.c`:

```c id=t3-dev-sbc-c create=vmcu/dev_sbc.c
/* dev_sbc.c - LSBC: a lab system basis chip.
 * Frame (MSB first): R/W (1 = write) | 7-bit address | 8-bit data, plus a CRC-8 byte in CRC variants.
 * The reply is ONE FRAME LATE: MISO in frame N carries the status byte and the data of frame N-1.
 * A frame with the wrong length, a bad CRC or too short a CS-high time before it is ignored and flagged.
 * Window watchdog: from INIT -> NORMAL on, WD_TRIG writes must land inside [open, close] after the
 * previous trigger; after wdFailLimit fails the SBC resets the ECU. */
#include "spi_wire.h"
#include <stdio.h>
#include <string.h>

#define NEVER UINT64_MAX

static Vmcu_SbcParams s_p;
static uint8_t  s_mode, s_wdCfg, s_status, s_rstCnt, s_lastData, s_fails;
static uint32_t s_reply;          /* word shifted out in this window */
static uint32_t s_in;             /* bits shifted in */
static uint32_t s_inBits, s_outBits;
static uint8_t  s_badWindow;      /* CS idle too short: ignore this window */
static uint64_t s_lastTrig;       /* start of the current watchdog window */
static uint8_t  s_wdRunning;
static SpiWire_Slave s_slave;

uint8_t DevSbc_Crc8(uint8_t hi, uint8_t lo)
{
    uint8_t c = s_p.crcInit, bytes[2], i, k;
    bytes[0] = hi;
    bytes[1] = lo;
    for (i = 0u; i < 2u; i++) {
        c ^= bytes[i];
        for (k = 0u; k < 8u; k++) c = (uint8_t)((c & 0x80u) ? (uint8_t)(c << 1) ^ s_p.crcPoly : (uint8_t)(c << 1));
    }
    return c;
}

uint8_t DevSbc_Reg(uint8_t addr)
{
    switch (addr) {
    case SBC_REG_DEV_ID:  return s_p.devId;
    case SBC_REG_MODE:    return s_mode;
    case SBC_REG_WD_CFG:  return s_wdCfg;
    case SBC_REG_STATUS:  return s_status;
    case SBC_REG_RST_CNT: return s_rstCnt;
    default:              return 0u;
    }
}

static void wd_fail(const char *why)
{
    char text[128];
    s_status |= SBC_ST_WDFAIL;
    s_fails++;
    Vmcu_Warn("SBC watchdog %s (fail %u of %u)", why, (unsigned)s_fails, (unsigned)s_p.wdFailLimit);
    if (s_fails >= s_p.wdFailLimit) {
        snprintf(text, sizeof text, "ECU reset by SBC watchdog after %u fails", (unsigned)s_fails);
        s_mode = SBC_MODE_INIT;
        s_wdRunning = 0u;
        s_fails = 0u;
        s_rstCnt++;
        Vmcu_ExternalReset("SBC", text);
    }
}

static void write_reg(uint8_t addr, uint8_t v)
{
    uint64_t now = Vmcu_Now();
    switch (addr) {
    case SBC_REG_MODE:
        if (v < SBC_MODE_NORMAL || v > SBC_MODE_SLEEP) { s_status |= SBC_ST_SPIERR; return; }
        if (s_mode == SBC_MODE_INIT && v == SBC_MODE_NORMAL && (s_wdCfg & SBC_WD_CFG_EN)) {
            s_wdRunning = 1u;
            s_lastTrig = now;
        }
        if (v != SBC_MODE_NORMAL) s_wdRunning = 0u;
        s_mode = v;
        return;
    case SBC_REG_WD_CFG:
        if (s_mode != SBC_MODE_INIT) { s_status |= SBC_ST_SPIERR; return; }   /* locked after INIT */
        s_wdCfg = v & SBC_WD_CFG_EN;
        return;
    case SBC_REG_WD_TRIG:
        if (!s_wdRunning) return;
        if (now - s_lastTrig < (uint64_t)s_p.wdOpenUs * 1000u) wd_fail("triggered too early");
        s_lastTrig = now;
        return;
    default:
        s_status |= SBC_ST_SPIERR;   /* read-only or unknown register */
        return;
    }
}

static void frame_done(void)
{
    uint32_t payload;
    uint8_t addr, data;
    if (s_badWindow || s_inBits != s_p.frameBits) {
        s_status |= SBC_ST_SPIERR;
        s_lastData = 0u;
        return;
    }
    payload = s_p.crc ? s_in >> 8 : s_in;
    if (s_p.crc && DevSbc_Crc8((uint8_t)(payload >> 8), (uint8_t)payload) != (uint8_t)s_in) {
        s_status |= SBC_ST_CRCERR;
        s_lastData = 0u;
        return;
    }
    addr = (uint8_t)((payload >> 8) & 0x7Fu);
    data = (uint8_t)payload;
    if (payload & 0x8000u) {
        write_reg(addr, data);
        s_lastData = DevSbc_Reg(addr);
    } else {
        s_lastData = DevSbc_Reg(addr);
        if (addr == SBC_REG_STATUS) s_status = 0u;   /* read clears */
    }
}

static void sel(void *ctx, int selected, uint32_t flags)
{
    (void)ctx;
    if (selected) {
        uint32_t w = ((uint32_t)s_status << 8) | s_lastData;
        s_reply = s_p.crc ? (w << 8) | DevSbc_Crc8(s_status, s_lastData) : w;
        s_in = 0u;
        s_inBits = s_outBits = 0u;
        s_badWindow = (flags & SPIWIRE_SEL_IDLE_SHORT) ? 1u : 0u;
        return;
    }
    frame_done();
}

static void rx(void *ctx, int bit)
{
    (void)ctx;
    s_in = (s_in << 1) | (uint32_t)(bit & 1);
    s_inBits++;
}

static int tx(void *ctx)
{
    uint32_t n = s_outBits++;
    (void)ctx;
    if (n >= s_p.frameBits) return 0;
    return (int)((s_reply >> (s_p.frameBits - 1u - n)) & 1u);
}

static uint64_t next_event(void *ctx)
{
    (void)ctx;
    return s_wdRunning ? s_lastTrig + (uint64_t)s_p.wdCloseUs * 1000u : NEVER;
}

static void process_event(void *ctx, uint64_t t)
{
    (void)ctx;
    s_lastTrig = t;                 /* the next window starts where the missed one closed */
    wd_fail("not triggered before the window closed");
}

const SpiWire_Slave *DevSbc_Init(const Vmcu_SbcParams *p)
{
    s_p = *p;
    s_mode = SBC_MODE_INIT;
    s_wdCfg = SBC_WD_CFG_EN;
    s_status = 0u;
    s_rstCnt = 0u;
    s_lastData = 0u;
    s_fails = 0u;
    s_wdRunning = 0u;
    memset(&s_slave, 0, sizeof s_slave);
    s_slave.name = "SBC";
    s_slave.cpol = p->cpol;
    s_slave.cpha = p->cpha;
    s_slave.sclkMaxHz = p->sclkMaxHz;
    s_slave.leadMinNs = p->leadMinNs;
    s_slave.trailMinNs = p->trailMinNs;
    s_slave.idleMinNs = p->idleMinNs;
    s_slave.select = sel;
    s_slave.rx = rx;
    s_slave.tx = tx;
    s_slave.nextEvent = next_event;
    s_slave.processEvent = process_event;
    return &s_slave;
}
```

`vmcu/spi_wire.c` (1 edit):

```c id=t3-spi-wire-c-1 replace=vmcu/spi_wire.c
<<<<<<< FIND
    SpiWire_Reset();
    if (b == NULL) return;
    SpiWire_Attach(b->eepromCs, DevEeprom_Init(&b->eeprom));
}
=======
    SpiWire_Reset();
    if (b == NULL) return;
    SpiWire_Attach(b->sbcCs, DevSbc_Init(&b->sbc));
    SpiWire_Attach(b->eepromCs, DevEeprom_Init(&b->eeprom));
}
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . t3-dev-sbc-c t3-spi-wire-c-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0` and `python tools/build.py test --flavor spc58 --ref --step 0`
Expected: `Step 0 · Sbc: 14/14 passed`, then `RESULT (aurix, reference): 57/57 passed` and `RESULT (spc58, reference): 56/56 passed`.

- [ ] **Step 5: Commit**

```bash
git add vmcu/dev_sbc.c vmcu/spi_wire.c tests/test_dev_sbc.c
git commit -m "feat(mcal-lab): add LSBC system basis chip model with window watchdog" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: SPC58 DSPI_0 and the MISO input mux

**Files:**
- Modify: `vmcu/spc58/regs.h`, `vmcu/spc58/spc58.c`, `vmcu/spc58/meta.c`
- Create: `vmcu/spc58/dspi.h`, `vmcu/spc58/dspi.c`, `tests/test_dspi_spc58.c`

**Interfaces:**
- Consumes: Tasks 1–3 (wire, both chips, fixture), `VmcuF_TimerClockHz()` (fPER).
- Produces: `SIUL2->IMCR[64]`, `SIUL2_IMCR_SSS_MASK`, `SIUL2_IMCR_DSPI0_SIN` (40); `DSPI_0` (`MCR, TCR, CTAR[2], SR, RSER, PUSHR, POPR`) with `DSPI_MCR_*`, `DSPI_CTAR_*`, `DSPI_PUSHR_*`, `DSPI_SR_*` (incl. `DSPI_SR_W1C`, `DSPI_SR_TXCTR_SHIFT`, `DSPI_SR_RXCTR_SHIFT`, `DSPI_SR_CTR_MASK`), `DSPI_RSER_*`; flavour-internal `Dspi_Reset`, `Dspi_OnRead`, `Dspi_OnWrite`, `Dspi_NextEvent`, `Dspi_ProcessEvent`.

Model (spec §5.1): reset `MCR = MDIS | HALT`, `CTAR = 0x78000000`. The unit sends while `MSTR = 1`, `HALT = 0`, `MDIS = 0`, `EOQF = 0`. SCK = fPER / clockDiv / PBR × (1 + DBR) / BR; lead, trail and idle = prescaler × 2^(scaler + 1) module clocks; the idle (DT) delay holds the next frame that opens a new CS window. `PCSISn` gives the inactive CS level; `IMCR[40]` must select the board's MISO pad. A full TX FIFO drops the push and warns; a full RX FIFO sets `RFOF` and drops the frame (`ROOE = 0`) or overwrites the newest entry (`ROOE = 1`); `POPR` on an empty FIFO warns and returns the stale value.

- [ ] **Step 1: Write the failing DSPI tests**

`tests/test_dspi_spc58.c`:

```c id=t4-test-dspi-spc58-c create=tests/test_dspi_spc58.c
/* test_dspi_spc58.c - step 0: the DSPI_0 model with the SBC on CS0 and the EEPROM on CS1.
 * fPER after reset = 16 MHz (IRC, SC_DC0 divide by 1), clockDiv 1: one module clock = 62.5 ns. */
#include "spi_test.h"
#include <string.h>

/* SBC: mode 1, 16 bits, SCK 16 MHz / 2 / 4 = 2 MHz, lead and trail 8 clocks = 500 ns, idle 32 clocks = 2000 ns */
#define CTAR_SBC  ((15u << DSPI_CTAR_FMSZ_SHIFT) | DSPI_CTAR_CPHA | (1u << DSPI_CTAR_BR_SHIFT) | \
                   (2u << DSPI_CTAR_CSSCK_SHIFT) | (2u << DSPI_CTAR_ASC_SHIFT) | (4u << DSPI_CTAR_DT_SHIFT))
/* EEPROM: mode 0, 8 bits, 2 MHz, lead, trail and idle 2 clocks = 125 ns */
#define CTAR_EE   ((7u << DSPI_CTAR_FMSZ_SHIFT) | (1u << DSPI_CTAR_BR_SHIFT))
#define SBC_FRAME_NS (500u + 16u * 500u + 500u)
#define TO_SBC(w)    (DSPI_PUSHR_PCS(0u) | (w))
#define TO_EE(b, c)  (DSPI_PUSHR_PCS(1u) | (1u << DSPI_PUSHR_CTAS_SHIFT) | ((c) ? DSPI_PUSHR_CONT : 0u) | (b))

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], T_MISO_SELECT);
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC);
    VMCU_WRITE32(DSPI_0->CTAR[1], CTAR_EE);
}

static void start(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_PCSIS(0u) | DSPI_MCR_PCSIS(1u));
}

static uint32_t sr(void) { return VMCU_READ32(DSPI_0->SR); }
static uint32_t rxctr(void) { return (sr() >> DSPI_SR_RXCTR_SHIFT) & DSPI_SR_CTR_MASK; }
static uint32_t txctr(void) { return (sr() >> DSPI_SR_TXCTR_SHIFT) & DSPI_SR_CTR_MASK; }
static uint32_t pop(void) { return VMCU_READ32(DSPI_0->POPR); }
static void push(uint32_t v) { VMCU_WRITE32(DSPI_0->PUSHR, v); }

static void reset_values(void)
{
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR), DSPI_MCR_MDIS | DSPI_MCR_HALT);
    EXPECT_EQ(sr(), DSPI_SR_TFFF);
    SpiTest_Fresh();
    EXPECT_EQ(VMCU_READ32(DSPI_0->CTAR[0]), 0x78000000u);
}

static void halted_unit_keeps_frames_queued(void)
{
    push(TO_SBC(0u));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txctr(), 0u);              /* MDIS = 1: lost */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_PCSIS(0u) | DSPI_MCR_HALT);
    push(TO_SBC(0u));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_EQ(rxctr(), 0u);
    EXPECT_EQ(sr() & DSPI_SR_TXRXS, 0u);
}

static void sbc_reply_through_the_fifos(void)
{
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 2u);
    EXPECT_TRUE(sr() & DSPI_SR_TCF);
    EXPECT_TRUE(sr() & DSPI_SR_RFDF);
    EXPECT_EQ(pop(), 0x0000u);
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(sr() & DSPI_SR_RFDF, 0u);
}

static void frame_lasts_lead_bits_and_trail(void)
{
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void baud_follows_pbr_br_and_dbr(void)
{
    /* PBR = 5, BR = 8: SCK = 16 MHz / 40 = 400 kHz, 8 bits = 20 us, + 125 + 125 */
    uint32_t ctar = (7u << DSPI_CTAR_FMSZ_SHIFT) | (2u << DSPI_CTAR_PBR_SHIFT) | (3u << DSPI_CTAR_BR_SHIFT);
    VMCU_WRITE32(DSPI_0->CTAR[1], ctar);
    start();
    push(TO_EE(0u, 0));
    Vmcu_RunFor(20150u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
    (void)pop();
    VMCU_WRITE32(DSPI_0->CTAR[1], ctar | DSPI_CTAR_DBR);   /* double: 800 kHz, 10 us */
    push(TO_EE(0u, 0));
    Vmcu_RunFor(10150u);
    EXPECT_EQ(rxctr(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxctr(), 1u);
}

static void eoq_stops_the_queue_until_eoqf_is_cleared(void)
{
    start();
    push(TO_SBC(0u) | DSPI_PUSHR_EOQ);
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 1u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_TRUE(sr() & DSPI_SR_EOQF);
    EXPECT_EQ(sr() & DSPI_SR_TXRXS, 0u);
    VMCU_WRITE32(DSPI_0->SR, DSPI_SR_EOQF);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 2u);
}

static void full_tx_fifo_loses_the_entry(void)
{
    uint8_t i;
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR | DSPI_MCR_HALT);
    for (i = 0u; i < 5u; i++) push(TO_SBC(0u));
    EXPECT_EQ(txctr(), 4u);
    EXPECT_EQ(sr() & DSPI_SR_TFFF, 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void full_rx_fifo_sets_rfof_and_drops_the_frame(void)
{
    uint8_t i;
    start();
    for (i = 0u; i < 4u; i++) push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(100000u);
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 4u);
    EXPECT_TRUE(sr() & DSPI_SR_RFOF);
    EXPECT_EQ(pop(), 0x0000u);           /* the oldest frame is kept */
}

static void popr_on_empty_fifo_warns(void)
{
    (void)pop();
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void clr_rxf_flushes_the_rx_fifo(void)
{
    start();
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxctr(), 1u);
    VMCU_WRITE32(DSPI_0->MCR, VMCU_READ32(DSPI_0->MCR) | DSPI_MCR_CLR_RXF);
    EXPECT_EQ(rxctr(), 0u);
    EXPECT_EQ(VMCU_READ32(DSPI_0->MCR) & DSPI_MCR_CLR_RXF, 0u);   /* self-clearing */
}

static void eeprom_read_with_cont_frames(void)
{
    DevEeprom_Poke(0x0123u, 0x6Bu);
    start();
    push(TO_EE(EE_CMD_READ, 1));
    push(TO_EE(0x01u, 1));
    push(TO_EE(0x23u, 1));
    push(TO_EE(0x00u, 0));
    Vmcu_RunFor(100000u);
    EXPECT_EQ(rxctr(), 4u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x6Bu);
}

static void imcr_not_selecting_miso_reads_zero(void)
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], 0u);
    start();
    push(TO_EE(EE_CMD_READ, 1));
    push(TO_EE(0x00u, 1));
    push(TO_EE(0x00u, 1));
    push(TO_EE(0x00u, 0));
    Vmcu_RunFor(100000u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x00u);
}

static void pcsis_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_MSTR);
    push(TO_SBC(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void mstr_zero_sends_nothing(void)
{
    VMCU_WRITE32(DSPI_0->MCR, DSPI_MCR_PCSIS(0u));
    push(TO_SBC(0u));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(txctr(), 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void mode0_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC & ~DSPI_CTAR_CPHA);
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x8050u);           /* 0x00A1 one bit late, the pull-up in front */
}

static void too_short_dt_makes_the_sbc_drop_frames(void)
{
    VMCU_WRITE32(DSPI_0->CTAR[0], CTAR_SBC & ~(DSPI_CTAR_S_MASK << DSPI_CTAR_DT_SHIFT));   /* 125 ns, the SBC needs 1000 */
    start();
    push(TO_SBC(SBC_REG_DEV_ID << 8));
    push(TO_SBC(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL));
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_STATUS), SBC_ST_SPIERR);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reset_values),
    TLIB_CASE(0, halted_unit_keeps_frames_queued),
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, baud_follows_pbr_br_and_dbr),
    TLIB_CASE(0, eoq_stops_the_queue_until_eoqf_is_cleared),
    TLIB_CASE(0, full_tx_fifo_loses_the_entry),
    TLIB_CASE(0, full_rx_fifo_sets_rfof_and_drops_the_frame),
    TLIB_CASE(0, popr_on_empty_fifo_warns),
    TLIB_CASE(0, clr_rxf_flushes_the_rx_fifo),
    TLIB_CASE(0, eeprom_read_with_cont_frames),
    TLIB_CASE(0, imcr_not_selecting_miso_reads_zero),
    TLIB_CASE(0, pcsis_zero_never_selects_the_chip),
    TLIB_CASE(0, mstr_zero_sends_nothing),
    TLIB_CASE(0, mode0_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, too_short_dt_makes_the_sbc_drop_frames),
};

const Tlib_Suite Suite_Dspi = { "Dspi", setup, s_cases, TLIB_COUNT(s_cases) };
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor spc58 --ref --step 0`
Expected: the compile stops with `error: no member named 'IMCR' in 'Vmcu_Siul2Regs'`, followed by errors for the undeclared `DSPI_*` names.

- [ ] **Step 3: Add the DSPI model**

`vmcu/spc58/regs.h` (2 edits):

```c id=t4-regs-h-1 replace=vmcu/spc58/regs.h
<<<<<<< FIND
    volatile uint8_t  GPDO[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDO in bit 0 */
    volatile uint8_t  GPDI[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDI in bit 0, read-only */
} Vmcu_Siul2Regs;
extern Vmcu_Siul2Regs Vmcu_Spc58Siul2;
=======
    volatile uint8_t  GPDO[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDO in bit 0 */
    volatile uint8_t  GPDI[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDI in bit 0, read-only */
    volatile uint32_t IMCR[64];             /* input mux: which pad feeds a peripheral input, SSS in bits 3:0 */
} Vmcu_Siul2Regs;
extern Vmcu_Siul2Regs Vmcu_Spc58Siul2;
>>>>>>> REPLACE
```

```c id=t4-regs-h-2 replace=vmcu/spc58/regs.h
<<<<<<< FIND
#define SIUL2_MSCR_SSS_SHIFT  0u           /* source signal select: 0 = GPIO (GPDO), 1..15 = alternate */
#define SIUL2_MSCR_SSS_MASK   0xFu

/* ---------------- PIT: periodic interrupt timer, 4 channels ---------------- */
=======
#define SIUL2_MSCR_SSS_SHIFT  0u           /* source signal select: 0 = GPIO (GPDO), 1..15 = alternate */
#define SIUL2_MSCR_SSS_MASK   0xFu

#define SIUL2_IMCR_SSS_MASK   0xFu
#define SIUL2_IMCR_DSPI0_SIN  40u          /* lab layout: IMCR index of the DSPI_0 SIN (MISO) input */

/* ---------------- DSPI_0: SPI unit, master mode only (bit positions as in the manual, LSB = 0) ---------------- */
typedef struct {
    volatile uint32_t MCR;       /* module configuration */
    volatile uint32_t TCR;       /* transfer count (not modelled) */
    volatile uint32_t CTAR[2];   /* clock and transfer attributes */
    volatile uint32_t SR;        /* status, write 1 to clear */
    volatile uint32_t RSER;      /* interrupt and DMA request select and enable */
    volatile uint32_t PUSHR;     /* TX FIFO push: command bits 31:16, data 15:0 */
    volatile uint32_t POPR;      /* RX FIFO pop, read-only */
} Vmcu_DspiRegs;
extern Vmcu_DspiRegs Vmcu_Spc58Dspi0;
#define DSPI_0 (&Vmcu_Spc58Dspi0)

#define DSPI_MCR_MSTR        (1u << 31)
#define DSPI_MCR_CONT_SCKE   (1u << 30)
#define DSPI_MCR_ROOE        (1u << 24)   /* RX FIFO overflow: 1 = overwrite the newest entry, 0 = drop the new frame */
#define DSPI_MCR_PCSIS_SHIFT 16u          /* PCSISn = bit 16 + n: inactive level of CSn, 1 = high */
#define DSPI_MCR_PCSIS(n)    (1u << (16u + (n)))
#define DSPI_MCR_MDIS        (1u << 14)
#define DSPI_MCR_CLR_TXF     (1u << 11)
#define DSPI_MCR_CLR_RXF     (1u << 10)
#define DSPI_MCR_HALT        (1u << 0)
#define DSPI_MCR_RESET       (DSPI_MCR_MDIS | DSPI_MCR_HALT)

#define DSPI_CTAR_DBR        (1u << 31)
#define DSPI_CTAR_FMSZ_SHIFT 27u          /* frame size - 1, 3..15 */
#define DSPI_CTAR_FMSZ_MASK  0xFu
#define DSPI_CTAR_CPOL       (1u << 26)
#define DSPI_CTAR_CPHA       (1u << 25)
#define DSPI_CTAR_LSBFE      (1u << 24)
#define DSPI_CTAR_PCSSCK_SHIFT 22u        /* CS-to-SCK prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PASC_SHIFT   20u        /* after-SCK prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PDT_SHIFT    18u        /* delay-after-transfer prescaler 1, 3, 5, 7 */
#define DSPI_CTAR_PBR_SHIFT    16u        /* baud prescaler 2, 3, 5, 7 */
#define DSPI_CTAR_CSSCK_SHIFT  12u        /* CS-to-SCK scaler 2^(n+1) */
#define DSPI_CTAR_ASC_SHIFT    8u         /* after-SCK scaler 2^(n+1) */
#define DSPI_CTAR_DT_SHIFT     4u         /* delay-after-transfer scaler 2^(n+1) */
#define DSPI_CTAR_BR_SHIFT     0u         /* baud scaler 2, 4, 6, 8, 16 ... 32768 */
#define DSPI_CTAR_P_MASK       0x3u
#define DSPI_CTAR_S_MASK       0xFu
#define DSPI_CTAR_RESET        (15u << DSPI_CTAR_FMSZ_SHIFT)   /* 16-bit frames */

#define DSPI_PUSHR_CONT        (1u << 31)
#define DSPI_PUSHR_CTAS_SHIFT  28u        /* which CTAR, 0..1 in the lab */
#define DSPI_PUSHR_CTAS_MASK   0x7u
#define DSPI_PUSHR_EOQ         (1u << 27)
#define DSPI_PUSHR_PCS_SHIFT   16u        /* PCSn = bit 16 + n: 1 = assert CSn for this frame */
#define DSPI_PUSHR_PCS(n)      (1u << (16u + (n)))
#define DSPI_PUSHR_TXDATA_MASK 0xFFFFu

#define DSPI_SR_TCF          (1u << 31)
#define DSPI_SR_TXRXS        (1u << 30)
#define DSPI_SR_EOQF         (1u << 28)
#define DSPI_SR_TFUF         (1u << 27)
#define DSPI_SR_TFFF         (1u << 25)
#define DSPI_SR_RFOF         (1u << 19)
#define DSPI_SR_RFDF         (1u << 17)
#define DSPI_SR_TXCTR_SHIFT  12u
#define DSPI_SR_RXCTR_SHIFT  4u
#define DSPI_SR_CTR_MASK     0xFu
#define DSPI_SR_W1C          (DSPI_SR_TCF | DSPI_SR_EOQF | DSPI_SR_TFUF | DSPI_SR_TFFF | DSPI_SR_RFOF | DSPI_SR_RFDF)

#define DSPI_RSER_TCF_RE     (1u << 31)
#define DSPI_RSER_EOQF_RE    (1u << 28)
#define DSPI_RSER_TFUF_RE    (1u << 27)
#define DSPI_RSER_TFFF_RE    (1u << 25)
#define DSPI_RSER_TFFF_DIRS  (1u << 24)
#define DSPI_RSER_RFOF_RE    (1u << 19)
#define DSPI_RSER_RFDF_RE    (1u << 17)
#define DSPI_RSER_RFDF_DIRS  (1u << 16)

#define DSPI_FIFO_MAX        16u

/* ---------------- PIT: periodic interrupt timer, 4 channels ---------------- */
>>>>>>> REPLACE
```

`vmcu/spc58/dspi.h`:

```c id=t4-dspi-h create=vmcu/spc58/dspi.h
/* spc58/dspi.h - flavour-internal: the DSPI_0 model, called from spc58.c */
#ifndef VMCU_SPC58_DSPI_H
#define VMCU_SPC58_DSPI_H

#include "../vmcu.h"

void     Dspi_Reset(void);
int      Dspi_OnRead(const volatile void *addr, uint32_t *value);   /* 1 if addr is a DSPI register */
int      Dspi_OnWrite(volatile void *addr, uint32_t v);             /* 1 if addr is a DSPI register */
uint64_t Dspi_NextEvent(void);
void     Dspi_ProcessEvent(uint64_t t);

#endif /* VMCU_SPC58_DSPI_H */
```

`vmcu/spc58/dspi.c`:

```c id=t4-dspi-c create=vmcu/spc58/dspi.c
/* spc58/dspi.c - DSPI_0 in master mode.
 * PUSHR entries queue in the TX FIFO. While MCR.MSTR = 1, HALT = 0, MDIS = 0 and EOQF = 0 the unit takes
 * one entry at a time, clocks it on the wire as one frame (one step in virtual time) and, at the frame's
 * end, pushes what MISO carried into the RX FIFO. Interrupt and DMA requests come with milestone 3. */
#include "dspi.h"
#include "../spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

Vmcu_DspiRegs Vmcu_Spc58Dspi0;

static uint32_t s_tx[DSPI_FIFO_MAX], s_rx[DSPI_FIFO_MAX];
static uint8_t  s_txHead, s_txCount, s_rxHead, s_rxCount, s_depth;
static uint8_t  s_busy;
static SpiWire_Frame s_frame;      /* the frame on the wire */
static uint32_t s_framePushr;      /* its PUSHR command bits */
static uint64_t s_endAt;           /* when it ends */
static uint64_t s_idleUntil;       /* CS has been high since the last frame; the DT delay ends here */
static uint32_t s_lastPop;
static uint8_t  s_warned;

#define W_MSTR  1u
#define W_CLK   2u
#define W_FMSZ  4u
#define W_PCS   8u
#define W_POP   16u
#define W_FULL  32u
#define W_MDIS  64u

static void warn_once(uint8_t kind, const char *text)
{
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("%s", text);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

/* SR's counters and level flags follow the FIFOs */
static void update_sr(void)
{
    uint32_t sr = DSPI_0->SR & (DSPI_SR_TCF | DSPI_SR_EOQF | DSPI_SR_TFUF | DSPI_SR_RFOF);
    uint32_t mcr = DSPI_0->MCR;
    if (s_txCount < s_depth) sr |= DSPI_SR_TFFF;
    if (s_rxCount > 0u) sr |= DSPI_SR_RFDF;
    if (!(mcr & DSPI_MCR_HALT) && !(mcr & DSPI_MCR_MDIS) && !(sr & DSPI_SR_EOQF)) sr |= DSPI_SR_TXRXS;
    sr |= (uint32_t)s_txCount << DSPI_SR_TXCTR_SHIFT;
    sr |= (uint32_t)s_rxCount << DSPI_SR_RXCTR_SHIFT;
    DSPI_0->SR = sr;
}

void Dspi_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(&Vmcu_Spc58Dspi0, 0, sizeof Vmcu_Spc58Dspi0);
    DSPI_0->MCR = DSPI_MCR_RESET;
    DSPI_0->CTAR[0] = DSPI_0->CTAR[1] = DSPI_CTAR_RESET;
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > DSPI_FIFO_MAX) s_depth = DSPI_FIFO_MAX;
    s_txHead = s_txCount = s_rxHead = s_rxCount = 0u;
    s_busy = 0u;
    s_endAt = NEVER;
    s_idleUntil = 0u;
    s_lastPop = 0u;
    s_warned = 0u;
    update_sr();
}

/* ---------------------------------------------------------------- timing from CTAR */
static const uint32_t s_pbr[4] = { 2u, 3u, 5u, 7u };
static const uint32_t s_pre[4] = { 1u, 3u, 5u, 7u };
static const uint32_t s_br[16] = { 2u, 4u, 6u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u };

static uint32_t ns_of(uint64_t cycles, uint32_t hz) { return (uint32_t)((cycles * 1000000000ull + hz / 2u) / hz); }

static uint32_t delay_ns(uint32_t ctar, unsigned preShift, unsigned scShift, uint32_t hz)
{
    uint64_t c = (uint64_t)s_pre[field(ctar, preShift, DSPI_CTAR_P_MASK)] << (field(ctar, scShift, DSPI_CTAR_S_MASK) + 1u);
    return ns_of(c, hz);
}

/* the module clock the DSPI divides: fPER / clockDiv of the MCU variant */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t div = (b != NULL && b->mcu.clockDiv > 0u) ? b->mcu.clockDiv : 1u;
    return VmcuF_TimerClockHz() / div;
}

static int can_run(void)
{
    uint32_t mcr = DSPI_0->MCR;
    return !(mcr & (DSPI_MCR_HALT | DSPI_MCR_MDIS)) && !(DSPI_0->SR & DSPI_SR_EOQF);
}

/* take the next TX FIFO entry and put it on the wire */
static void kick(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t pushr, ctar, hz, pcs, fmsz;
    uint8_t cs = 0xFFu, n;
    if (s_busy || s_txCount == 0u || !can_run()) return;
    if (!(DSPI_0->MCR & DSPI_MCR_MSTR)) {
        warn_once(W_MSTR, "DSPI_0 MCR.MSTR = 0: slave mode is not modelled, the TX FIFO is not sent");
        return;
    }
    hz = module_hz();
    if (hz == 0u) {
        warn_once(W_CLK, "DSPI_0 has no clock (peripheral clock off): the TX FIFO is not sent");
        return;
    }
    pushr = s_tx[s_txHead];
    s_txHead = (uint8_t)((s_txHead + 1u) % DSPI_FIFO_MAX);
    s_txCount--;
    ctar = DSPI_0->CTAR[field(pushr, DSPI_PUSHR_CTAS_SHIFT, DSPI_PUSHR_CTAS_MASK) & 1u];
    fmsz = field(ctar, DSPI_CTAR_FMSZ_SHIFT, DSPI_CTAR_FMSZ_MASK);
    if (fmsz < 3u) {
        warn_once(W_FMSZ, "DSPI_0 CTAR.FMSZ < 3 is reserved (frames are 4..16 bits): 4 bits are sent");
        fmsz = 3u;
    }
    pcs = field(pushr, DSPI_PUSHR_PCS_SHIFT, 0xFFu);
    for (n = 0u; n < VMCU_SPI_CS_LINES; n++) {
        if (pcs & (1u << n)) { cs = n; break; }
    }
    if (pcs != 0u && (pcs & (pcs - 1u)) != 0u) warn_once(W_PCS, "DSPI_0 PUSHR.PCS asserts more than one chip select: only the lowest is modelled");

    memset(&s_frame, 0, sizeof s_frame);
    s_frame.cs = cs;
    s_frame.cpol = (ctar & DSPI_CTAR_CPOL) ? 1u : 0u;
    s_frame.cpha = (ctar & DSPI_CTAR_CPHA) ? 1u : 0u;
    s_frame.lsbFirst = (ctar & DSPI_CTAR_LSBFE) ? 1u : 0u;
    s_frame.bits = (uint8_t)(fmsz + 1u);
    s_frame.cont = (pushr & DSPI_PUSHR_CONT) ? 1u : 0u;
    s_frame.csDriven = 1u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (DSPI_0->MCR & DSPI_MCR_PCSIS(cs))) ? 1u : 0u;
    s_frame.misoRouted = (b != NULL && (SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN] & SIUL2_IMCR_SSS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    /* SCK = fP / PBR x (1 + DBR) / BR */
    s_frame.halfPeriodNs = ns_of((uint64_t)s_pbr[field(ctar, DSPI_CTAR_PBR_SHIFT, DSPI_CTAR_P_MASK)] *
                                 s_br[field(ctar, DSPI_CTAR_BR_SHIFT, DSPI_CTAR_S_MASK)],
                                 hz * ((ctar & DSPI_CTAR_DBR) ? 2u : 1u) * 2u);
    s_frame.leadNs = delay_ns(ctar, DSPI_CTAR_PCSSCK_SHIFT, DSPI_CTAR_CSSCK_SHIFT, hz);
    s_frame.trailNs = delay_ns(ctar, DSPI_CTAR_PASC_SHIFT, DSPI_CTAR_ASC_SHIFT, hz);
    s_frame.startNs = Vmcu_Now();
    if (cs >= VMCU_SPI_CS_LINES || !SpiWire_Selected(cs)) {
        if (s_frame.startNs < s_idleUntil) s_frame.startNs = s_idleUntil;   /* the DT delay after the last frame */
    }
    s_frame.mosi = pushr & DSPI_PUSHR_TXDATA_MASK & ((1u << s_frame.bits) - 1u);
    s_framePushr = pushr;
    s_endAt = s_frame.startNs + SpiWire_Duration(&s_frame);
    if (!s_frame.cont) s_idleUntil = s_endAt + delay_ns(ctar, DSPI_CTAR_PDT_SHIFT, DSPI_CTAR_DT_SHIFT, hz);
    s_busy = 1u;
    update_sr();
}

static void push_rx(uint32_t w)
{
    if (s_rxCount >= s_depth) {
        DSPI_0->SR |= DSPI_SR_RFOF;
        if (DSPI_0->MCR & DSPI_MCR_ROOE) s_rx[(s_rxHead + s_rxCount - 1u) % DSPI_FIFO_MAX] = w;
        return;
    }
    s_rx[(s_rxHead + s_rxCount) % DSPI_FIFO_MAX] = w;
    s_rxCount++;
}

static void finish_frame(void)
{
    uint32_t w = SpiWire_Transfer(&s_frame);
    s_busy = 0u;
    s_endAt = NEVER;
    push_rx(w);
    DSPI_0->SR |= DSPI_SR_TCF;
    if (s_framePushr & DSPI_PUSHR_EOQ) DSPI_0->SR |= DSPI_SR_EOQF;
    update_sr();
}

uint64_t Dspi_NextEvent(void) { return s_busy ? s_endAt : NEVER; }

void Dspi_ProcessEvent(uint64_t t)
{
    if (!s_busy || s_endAt > t) return;
    finish_frame();
    kick();
}

/* ---------------------------------------------------------------- register access */
int Dspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &DSPI_0->POPR) {
        if (s_rxCount == 0u) {
            warn_once(W_POP, "DSPI_0 POPR read with the RX FIFO empty (SR.RFDF = 0): the value is stale");
            *value = s_lastPop;
            return 1;
        }
        s_lastPop = s_rx[s_rxHead];
        s_rxHead = (uint8_t)((s_rxHead + 1u) % DSPI_FIFO_MAX);
        s_rxCount--;
        update_sr();
        DSPI_0->POPR = s_lastPop;
        *value = s_lastPop;
        return 1;
    }
    if (addr == &DSPI_0->SR) {
        update_sr();
        *value = DSPI_0->SR;
        return 1;
    }
    return 0;
}

int Dspi_OnWrite(volatile void *addr, uint32_t v)
{
    if (addr == &DSPI_0->MCR) {
        if (v & DSPI_MCR_CLR_TXF) { s_txHead = 0u; s_txCount = 0u; }
        if (v & DSPI_MCR_CLR_RXF) { s_rxHead = 0u; s_rxCount = 0u; }
        DSPI_0->MCR = v & ~(DSPI_MCR_CLR_TXF | DSPI_MCR_CLR_RXF);   /* self-clearing */
        update_sr();
        kick();
        return 1;
    }
    if (addr == &DSPI_0->SR) {
        DSPI_0->SR &= ~(v & DSPI_SR_W1C);
        update_sr();
        kick();   /* clearing EOQF lets the queue run again */
        return 1;
    }
    if (addr == &DSPI_0->PUSHR) {
        DSPI_0->PUSHR = v;
        if (DSPI_0->MCR & DSPI_MCR_MDIS) {
            warn_once(W_MDIS, "DSPI_0 PUSHR written while MCR.MDIS = 1: the module is disabled, the entry is lost");
            return 1;
        }
        if (s_txCount >= s_depth) {
            warn_once(W_FULL, "DSPI_0 PUSHR written with the TX FIFO full (SR.TFFF = 0): the entry is lost");
            return 1;
        }
        s_tx[(s_txHead + s_txCount) % DSPI_FIFO_MAX] = v;
        s_txCount++;
        update_sr();
        kick();
        return 1;
    }
    if (addr == &DSPI_0->POPR) {
        Vmcu_Warn("write to read-only DSPI_0_POPR ignored");
        return 1;
    }
    if (addr == &DSPI_0->CTAR[0] || addr == &DSPI_0->CTAR[1] || addr == &DSPI_0->RSER || addr == &DSPI_0->TCR) {
        *(volatile uint32_t *)addr = v;
        return 1;
    }
    return 0;
}
```

`vmcu/spc58/spc58.c` (6 edits):

```c id=t4-spc58-c-1 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
/* spc58/spc58.c - behaviour of the SPC58-style peripherals */
#include "../vmcu.h"
#include <string.h>
#include <stdio.h>
=======
/* spc58/spc58.c - behaviour of the SPC58-style peripherals */
#include "../vmcu.h"
#include "dspi.h"
#include <string.h>
#include <stdio.h>
>>>>>>> REPLACE
```

```c id=t4-spc58-c-2 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
    s_keyStage = 0;
    update_clocks();
}

=======
    s_keyStage = 0;
    update_clocks();
    Dspi_Reset();
}

>>>>>>> REPLACE
```

```c id=t4-spc58-c-3 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
{
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) {
        uint16_t pin = (uint16_t)off;
=======
{
    size_t off;
    uint32_t v;
    (void)size;
    if (Dspi_OnRead(addr, &v)) return v;
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) {
        uint16_t pin = (uint16_t)off;
>>>>>>> REPLACE
```

```c id=t4-spc58-c-4 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) { SIUL2->GPDO[off] = (uint8_t)(v & 1u); return; }
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) { read_only("SIUL2_GPDI"); return; }
=======
    size_t off;
    (void)size;
    if (Dspi_OnWrite(addr, v)) return;
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) { SIUL2->GPDO[off] = (uint8_t)(v & 1u); return; }
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) { read_only("SIUL2_GPDI"); return; }
>>>>>>> REPLACE
```

```c id=t4-spc58-c-5 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
    int c;
    for (c = 0; c < 4; c++) if (s_pit[c].next < e) e = s_pit[c].next;
    return e;
}
=======
    int c;
    for (c = 0; c < 4; c++) if (s_pit[c].next < e) e = s_pit[c].next;
    if (Dspi_NextEvent() < e) e = Dspi_NextEvent();
    return e;
}
>>>>>>> REPLACE
```

```c id=t4-spc58-c-6 replace=vmcu/spc58/spc58.c
<<<<<<< FIND
    }
    if (s_transEnd <= t) finish_transition();
    for (c = 0; c < 4; c++) {
        PitState *p = &s_pit[c];
=======
    }
    if (s_transEnd <= t) finish_transition();
    Dspi_ProcessEvent(t);
    for (c = 0; c < 4; c++) {
        PitState *p = &s_pit[c];
>>>>>>> REPLACE
```

`vmcu/spc58/meta.c` (2 edits):

```c id=t4-meta-c-1 replace=vmcu/spc58/meta.c
<<<<<<< FIND
        strcpy(periph, "INTC");
        sprintf(name, "PSR%u", (unsigned)(off / 4u));
        return 1;
    }
=======
        strcpy(periph, "INTC");
        sprintf(name, "PSR%u", (unsigned)(off / 4u));
        return 1;
    }
    if (in_block(addr, SIUL2->IMCR, sizeof SIUL2->IMCR, &off) && off % 4u == 0u) {
        strcpy(periph, "SIUL2_IMCR");
        sprintf(name, "IMCR%u", (unsigned)(off / 4u));
        return 1;
    }
    if (in_block(addr, DSPI_0, sizeof *DSPI_0, &off) && off % 4u == 0u) {
        static const char *const regs[] = { "MCR", "TCR", "CTAR0", "CTAR1", "SR", "RSER", "PUSHR", "POPR" };
        strcpy(periph, "DSPI_0");
        strcpy(name, regs[off / 4u]);
        return 1;
    }
>>>>>>> REPLACE
```

```c id=t4-meta-c-2 replace=vmcu/spc58/meta.c
<<<<<<< FIND
    reg("SC_DC0", MC_CGM->SC_DC0, "[\"DIV\",16,4],[\"DE\",31,1]");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < VMCU_NUM_PINS; pin++) {
=======
    reg("SC_DC0", MC_CGM->SC_DC0, "[\"DIV\",16,4],[\"DE\",31,1]");
    end_list();
    put("]},{\"name\":\"SIUL2_IMCR\",\"regs\":[");
    reg("IMCR40", SIUL2->IMCR[SIUL2_IMCR_DSPI0_SIN], "[\"SSS\",0,4]");
    end_list();
    put("]},{\"name\":\"DSPI_0\",\"regs\":[");
    reg("MCR", DSPI_0->MCR, "[\"HALT\",0,1],[\"CLR_RXF\",10,1],[\"CLR_TXF\",11,1],[\"MDIS\",14,1],[\"PCSIS\",16,8],[\"ROOE\",24,1],[\"MSTR\",31,1]");
    for (i = 0u; i < 2u; i++) {
        sprintf(nm, "CTAR%u", i);
        reg(nm, DSPI_0->CTAR[i], "[\"BR\",0,4],[\"DT\",4,4],[\"ASC\",8,4],[\"CSSCK\",12,4],[\"PBR\",16,2],[\"PDT\",18,2],[\"PASC\",20,2],[\"PCSSCK\",22,2],[\"LSBFE\",24,1],[\"CPHA\",25,1],[\"CPOL\",26,1],[\"FMSZ\",27,4],[\"DBR\",31,1]");
    }
    reg("SR", DSPI_0->SR, "[\"RXCTR\",4,4],[\"TXCTR\",12,4],[\"RFDF\",17,1],[\"RFOF\",19,1],[\"TFFF\",25,1],[\"TFUF\",27,1],[\"EOQF\",28,1],[\"TXRXS\",30,1],[\"TCF\",31,1]");
    reg("RSER", DSPI_0->RSER, "[\"RFDF_DIRS\",16,1],[\"RFDF_RE\",17,1],[\"RFOF_RE\",19,1],[\"TFFF_DIRS\",24,1],[\"TFFF_RE\",25,1],[\"TFUF_RE\",27,1],[\"EOQF_RE\",28,1],[\"TCF_RE\",31,1]");
    reg("PUSHR", DSPI_0->PUSHR, "[\"TXDATA\",0,16],[\"PCS\",16,8],[\"EOQ\",27,1],[\"CTAS\",28,3],[\"CONT\",31,1]");
    reg("POPR", DSPI_0->POPR, "");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < VMCU_NUM_PINS; pin++) {
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . t4-regs-h-1 t4-regs-h-2 t4-dspi-h t4-dspi-c t4-spc58-c-1 t4-spc58-c-2 t4-spc58-c-3 t4-spc58-c-4 t4-spc58-c-5 t4-spc58-c-6 t4-meta-c-1 t4-meta-c-2
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor spc58 --ref`
Expected: `Step 0 · Dspi: 16/16 passed` and `RESULT (spc58, reference): 140/140 passed`.

Run: `node tests/test_dashboard.mjs --flavor spc58`
Expected: `RESULT dashboard (spc58): 17/17 passed` (the `meta` event now lists `SIUL2_IMCR` and `DSPI_0`).

- [ ] **Step 5: Commit**

```bash
git add vmcu/spc58 tests/test_dspi_spc58.c
git commit -m "feat(mcal-lab): add SPC58 DSPI_0 model with FIFOs, CTAR timing and IMCR" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 5: AURIX QSPI0

**Files:**
- Modify: `vmcu/aurix/regs.h`, `vmcu/aurix/aurix.c`, `vmcu/aurix/meta.c`
- Create: `vmcu/aurix/qspi.h`, `vmcu/aurix/qspi.c`, `tests/test_qspi_aurix.c`

**Interfaces:**
- Consumes: Tasks 1–3, `VmcuF_SysClockHz()` (fSOURCE).
- Produces: `QSPI0` (`GLOBALCON, ECON[8], STATUS, SSOC, PISEL, FLAGSCLEAR, BACONENTRY, DATAENTRY, RXEXIT`) with `QSPI_GLOBALCON_*`, `QSPI_ECON_*`, `QSPI_BACON_*`, `QSPI_STATUS_*`, `QSPI_SSOC_AOL(cs)`, `QSPI_SSOC_OEN(cs)`, `QSPI_PISEL_MRIS_MASK`; flavour-internal `Qspi_Reset`, `Qspi_OnRead`, `Qspi_OnWrite`, `Qspi_NextEvent`, `Qspi_ProcessEvent`.

Model (spec §5.2, lab layout where marked): everything resets to 0. A `DATAENTRY` write queues `{BACONENTRY, data}`; the unit sends while `GLOBALCON.EN = 1` and `MS = 0`. The channel is `BACON.CS` and selects `ECON[CS]`. SCLK = fQSPI / ((TQ + 1)(Q + 1)(A + B + C + 1)); lead, trail and idle = (field + 1)(TQ + 1)(Q + 1) clocks. `CPH = 1` latches on the leading edge (CPHA 0). `BACON.LAST = 0` keeps CS asserted; a `LAST` frame sets `PT1F`. `SSOC.OEN` must enable the CS output, `SSOC.AOL = 1` makes it active high (wrong for both chips), `PISEL.MRIS` must select the board's MISO pad. FIFO overflow and underflow set `ERRORFLAGS` bits; `FLAGSCLEAR` clears by position.

- [ ] **Step 1: Write the failing QSPI tests**

`tests/test_qspi_aurix.c`:

```c id=t5-test-qspi-aurix-c create=tests/test_qspi_aurix.c
/* test_qspi_aurix.c - step 0: the QSPI0 model with the SBC on CS0 and the EEPROM on CS1.
 * fQSPI = 100 MHz after reset (back-up clock, clockDiv 1). TQ = 4 and Q = 4: one delay unit = 25 clocks = 250 ns. */
#include "spi_test.h"
#include <string.h>

#define GLOBALCON_RUN (QSPI_GLOBALCON_EN | (4u << QSPI_GLOBALCON_TQ_SHIFT))
/* SCLK = 100 MHz / (5 x 5 x 2) = 2 MHz */
#define ECON_2MHZ     ((4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT))
#define ECON_SBC      ECON_2MHZ                       /* mode 1: CPH = 0 latches on the trailing edge */
#define ECON_EE       (ECON_2MHZ | QSPI_ECON_CPH)     /* mode 0 */
/* SBC: 16 bits, MSB first, lead and trail 2 units = 500 ns, idle 5 units = 1250 ns */
#define BACON_SBC     ((15u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (1u << QSPI_BACON_LEAD_SHIFT) | \
                       (1u << QSPI_BACON_TRAIL_SHIFT) | (4u << QSPI_BACON_IDLE_SHIFT) | (0u << QSPI_BACON_CS_SHIFT))
/* EEPROM: 8 bits, lead, trail and idle 1 unit = 250 ns */
#define BACON_EE      ((7u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | (1u << QSPI_BACON_CS_SHIFT))
#define SBC_FRAME_NS  (500u + 16u * 500u + 500u)

static void setup(void)
{
    SpiTest_Fresh();
    SpiTest_RoutePins();
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(QSPI0->ECON[0], ECON_SBC);
    VMCU_WRITE32(QSPI0->ECON[1], ECON_EE);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u));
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

static void reset_values(void)
{
    SpiTest_Fresh();
    EXPECT_EQ(VMCU_READ32(QSPI0->GLOBALCON), 0u);
    EXPECT_EQ(status(), 0u);
    EXPECT_EQ(VMCU_READ32(QSPI0->SSOC), 0u);
}

static void disabled_unit_keeps_frames_queued(void)
{
    sbc(0u);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(rxlevel(), 0u);
}

static void sbc_reply_through_the_fifos(void)
{
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 2u);
    EXPECT_TRUE(status() & QSPI_STATUS_RXF);
    EXPECT_TRUE(status() & QSPI_STATUS_TXF);
    EXPECT_EQ(pop(), 0x0000u);
    EXPECT_EQ(pop(), 0x00A1u);
    EXPECT_EQ(rxlevel(), 0u);
}

static void frame_lasts_lead_bits_and_trail(void)
{
    start();
    sbc(0u);
    Vmcu_RunFor(SBC_FRAME_NS - 100u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void baud_follows_tq_q_and_abc(void)
{
    /* A + B + C + 1 = 1 + 2 + 1 + 1 = 5: SCLK = 100 MHz / (5 x 5 x 5) = 800 kHz, 8 bits = 10 us, + 250 + 250 */
    VMCU_WRITE32(QSPI0->ECON[1], QSPI_ECON_CPH | (4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) |
                                 (2u << QSPI_ECON_B_SHIFT) | (1u << QSPI_ECON_C_SHIFT));
    start();
    ee(0u, 1);
    Vmcu_RunFor(10400u);
    EXPECT_EQ(rxlevel(), 0u);
    Vmcu_RunFor(200u);
    EXPECT_EQ(rxlevel(), 1u);
}

static void full_tx_fifo_sets_the_overflow_flag(void)
{
    uint8_t i;
    for (i = 0u; i < 5u; i++) sbc(0u);
    EXPECT_EQ(txlevel(), 4u);
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(QSPI0->FLAGSCLEAR, QSPI_STATUS_ERR_TXOVF);
    EXPECT_EQ(status() & QSPI_STATUS_ERR_TXOVF, 0u);
}

static void full_rx_fifo_sets_the_overflow_flag(void)
{
    uint8_t i;
    start();
    for (i = 0u; i < 4u; i++) sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(100000u);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(rxlevel(), 4u);
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXOVF);
    EXPECT_EQ(pop(), 0x0000u);
}

static void rxexit_on_empty_fifo_warns(void)
{
    (void)pop();
    EXPECT_TRUE(status() & QSPI_STATUS_ERR_RXUDF);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void last_ends_the_transfer_and_sets_pt1f(void)
{
    DevEeprom_Poke(0x0123u, 0x6Bu);
    start();
    ee(EE_CMD_READ, 0);
    ee(0x01u, 0);
    ee(0x23u, 0);
    ee(0x00u, 0);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(status() & QSPI_STATUS_PT1F, 0u);
    EXPECT_TRUE(SpiWire_Selected(1u));             /* no LAST yet: CS stays low */
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x6Bu);
    ee(0x00u, 1);
    Vmcu_RunFor(100000u);
    EXPECT_TRUE(status() & QSPI_STATUS_PT1F);
    EXPECT_EQ(pop(), DevEeprom_Peek(0x0124u));
}

static void pisel_not_selecting_miso_reads_zero(void)
{
    DevEeprom_Poke(0x0000u, 0x6Bu);
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT + 1u);
    start();
    ee(EE_CMD_READ, 0);
    ee(0x00u, 0);
    ee(0x00u, 0);
    ee(0x00u, 1);
    Vmcu_RunFor(100000u);
    (void)pop();
    (void)pop();
    (void)pop();
    EXPECT_EQ(pop(), 0x00u);
}

static void oen_zero_never_selects_the_chip(void)
{
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(1u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void active_high_cs_never_selects_the_chip(void)
{
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u) | QSPI_SSOC_OEN(1u) | QSPI_SSOC_AOL(0u));
    start();
    sbc(0x8000u | (SBC_REG_MODE << 8) | SBC_MODE_NORMAL);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(DevSbc_Reg(SBC_REG_MODE), SBC_MODE_INIT);
}

static void slave_mode_sends_nothing(void)
{
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN | (1u << QSPI_GLOBALCON_MS_SHIFT));
    sbc(0u);
    Vmcu_RunFor(30000u);
    EXPECT_EQ(txlevel(), 1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void cph_set_against_the_sbc_shifts_the_reply(void)
{
    VMCU_WRITE32(QSPI0->ECON[0], ECON_SBC | QSPI_ECON_CPH);   /* mode 0: the classic CPH/CPHA mix-up */
    start();
    sbc(SBC_REG_DEV_ID << 8);
    sbc(SBC_REG_DEV_ID << 8);
    Vmcu_RunFor(30000u);
    (void)pop();
    EXPECT_EQ(pop(), 0x8050u);
}

static void too_short_idle_makes_the_sbc_drop_frames(void)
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

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, reset_values),
    TLIB_CASE(0, disabled_unit_keeps_frames_queued),
    TLIB_CASE(0, sbc_reply_through_the_fifos),
    TLIB_CASE(0, frame_lasts_lead_bits_and_trail),
    TLIB_CASE(0, baud_follows_tq_q_and_abc),
    TLIB_CASE(0, full_tx_fifo_sets_the_overflow_flag),
    TLIB_CASE(0, full_rx_fifo_sets_the_overflow_flag),
    TLIB_CASE(0, rxexit_on_empty_fifo_warns),
    TLIB_CASE(0, last_ends_the_transfer_and_sets_pt1f),
    TLIB_CASE(0, pisel_not_selecting_miso_reads_zero),
    TLIB_CASE(0, oen_zero_never_selects_the_chip),
    TLIB_CASE(0, active_high_cs_never_selects_the_chip),
    TLIB_CASE(0, slave_mode_sends_nothing),
    TLIB_CASE(0, cph_set_against_the_sbc_shifts_the_reply),
    TLIB_CASE(0, too_short_idle_makes_the_sbc_drop_frames),
};

const Tlib_Suite Suite_Qspi = { "Qspi", setup, s_cases, TLIB_COUNT(s_cases) };
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected: the compile stops with `error: use of undeclared identifier 'QSPI0'`, followed by errors for the undeclared `QSPI_*` names.

- [ ] **Step 3: Add the QSPI model**

`vmcu/aurix/regs.h` (1 edit):

```c id=t5-regs-h-1 replace=vmcu/aurix/regs.h
<<<<<<< FIND
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- SCU clock control (lab layout for bit positions) ---------------- */
typedef struct {
=======
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- QSPI0: SPI unit, master mode only ----------------
 * Positions follow the TC3xx manual except where marked lab layout. The lab drops the BACON
 * prescalers (IPRE, LPRE, TPRE): one delay unit is (TQ + 1) x (Q + 1) module clocks. */
typedef struct {
    volatile uint32_t GLOBALCON;     /* TQ, EN, MS */
    volatile uint32_t ECON[8];       /* per channel (= CS line): Q, A, B, C, CPH, CPOL, BE */
    volatile uint32_t STATUS;        /* ERRORFLAGS, TXF, RXF, PT1F, FIFO levels; read-only */
    volatile uint32_t SSOC;          /* AOL (active level) and OEN (output enable) per CS */
    volatile uint32_t PISEL;         /* MRIS: MISO input select */
    volatile uint32_t FLAGSCLEAR;    /* write 1 to clear the STATUS flag at the same position; reads 0 */
    volatile uint32_t BACONENTRY;    /* the frame format for the next DATAENTRY writes */
    volatile uint32_t DATAENTRY;     /* TX FIFO push, with the current BACON */
    volatile uint32_t RXEXIT;        /* RX FIFO pop, read-only */
} Vmcu_QspiRegs;
extern Vmcu_QspiRegs Vmcu_AurixQspi0;
#define QSPI0 (&Vmcu_AurixQspi0)

#define QSPI_GLOBALCON_TQ_SHIFT   0u      /* time quantum: module clock / (TQ + 1) */
#define QSPI_GLOBALCON_TQ_MASK    0xFFu
#define QSPI_GLOBALCON_EN         (1u << 24)
#define QSPI_GLOBALCON_MS_SHIFT   25u     /* 0 = master; slave modes are not modelled */
#define QSPI_GLOBALCON_MS_MASK    0x3u

#define QSPI_ECON_Q_SHIFT   0u            /* bit quantum: SCLK = fQSPI / ((TQ + 1)(Q + 1)(A + B + C + 1)) */
#define QSPI_ECON_Q_MASK    0x3Fu
#define QSPI_ECON_A_SHIFT   6u
#define QSPI_ECON_B_SHIFT   8u
#define QSPI_ECON_C_SHIFT   10u
#define QSPI_ECON_ABC_MASK  0x3u
#define QSPI_ECON_CPH       (1u << 12)    /* 1 = latch on the LEADING edge (SPI CPHA 0), 0 = latch on the trailing edge (CPHA 1) */
#define QSPI_ECON_CPOL      (1u << 13)    /* 1 = SCLK idles high */
#define QSPI_ECON_BE_SHIFT  15u

#define QSPI_BACON_LAST         (1u << 0)     /* last frame of the transfer: CS rises after it */
#define QSPI_BACON_IDLE_SHIFT   4u            /* CS high time after the frame = (IDLE + 1) units */
#define QSPI_BACON_LEAD_SHIFT   10u           /* CS to first edge = (LEAD + 1) units */
#define QSPI_BACON_TRAIL_SHIFT  16u           /* last edge to CS = (TRAIL + 1) units */
#define QSPI_BACON_DELAY_MASK   0x7u
#define QSPI_BACON_MSB          (1u << 21)    /* 1 = MSB first */
#define QSPI_BACON_BYTE         (1u << 22)    /* 1 = DL counts bytes, 0 = bits */
#define QSPI_BACON_DL_SHIFT     23u           /* data length - 1 */
#define QSPI_BACON_DL_MASK      0x1Fu
#define QSPI_BACON_CS_SHIFT     28u           /* channel = CS line */
#define QSPI_BACON_CS_MASK      0xFu

#define QSPI_STATUS_ERR_TXOVF   (1u << 3)     /* lab layout inside ERRORFLAGS: TX FIFO overflow */
#define QSPI_STATUS_ERR_RXOVF   (1u << 5)     /* lab layout inside ERRORFLAGS: RX FIFO overflow */
#define QSPI_STATUS_ERR_RXUDF   (1u << 6)     /* lab layout inside ERRORFLAGS: RX FIFO underflow */
#define QSPI_STATUS_ERRORFLAGS  0x1FFu
#define QSPI_STATUS_TXF         (1u << 9)     /* a frame left the TX FIFO */
#define QSPI_STATUS_RXF         (1u << 10)    /* a frame entered the RX FIFO */
#define QSPI_STATUS_PT1F        (1u << 11)    /* lab: phase transition 1 = end of a LAST frame */
#define QSPI_STATUS_RXFIFOLEVEL_SHIFT 18u
#define QSPI_STATUS_TXFIFOLEVEL_SHIFT 24u
#define QSPI_STATUS_LEVEL_MASK  0x7u
#define QSPI_STATUS_FLAGS       (QSPI_STATUS_ERRORFLAGS | QSPI_STATUS_TXF | QSPI_STATUS_RXF | QSPI_STATUS_PT1F)

#define QSPI_SSOC_AOL(cs)       (1u << (cs))         /* active level: 0 = low */
#define QSPI_SSOC_OEN(cs)       (1u << (16u + (cs))) /* the QSPI drives SLSOcs */
#define QSPI_PISEL_MRIS_MASK    0x7u
#define QSPI_FIFO_MAX           8u

/* ---------------- SCU clock control (lab layout for bit positions) ---------------- */
typedef struct {
>>>>>>> REPLACE
```

`vmcu/aurix/qspi.h`:

```c id=t5-qspi-h create=vmcu/aurix/qspi.h
/* aurix/qspi.h - flavour-internal: the QSPI0 model, called from aurix.c */
#ifndef VMCU_AURIX_QSPI_H
#define VMCU_AURIX_QSPI_H

#include "../vmcu.h"

void     Qspi_Reset(void);
int      Qspi_OnRead(const volatile void *addr, uint32_t *value);   /* 1 if addr is a QSPI register */
int      Qspi_OnWrite(volatile void *addr, uint32_t v);             /* 1 if addr is a QSPI register */
uint64_t Qspi_NextEvent(void);
void     Qspi_ProcessEvent(uint64_t t);

#endif /* VMCU_AURIX_QSPI_H */
```

`vmcu/aurix/qspi.c`:

```c id=t5-qspi-c create=vmcu/aurix/qspi.c
/* aurix/qspi.c - QSPI0 in master mode.
 * A DATAENTRY write queues {current BACONENTRY, data} in the TX FIFO. While GLOBALCON.EN = 1 and MS = 0
 * the unit takes one entry at a time, clocks it on the wire as one frame (one step in virtual time) and,
 * at the frame's end, pushes what MISO carried into the RX FIFO. Service requests come with milestone 3. */
#include "qspi.h"
#include "../spi_wire.h"
#include <string.h>

#define NEVER UINT64_MAX

Vmcu_QspiRegs Vmcu_AurixQspi0;

typedef struct { uint32_t bacon, data; } TxEntry;

static TxEntry  s_tx[QSPI_FIFO_MAX];
static uint32_t s_rx[QSPI_FIFO_MAX];
static uint8_t  s_txHead, s_txCount, s_rxHead, s_rxCount, s_depth;
static uint8_t  s_busy;
static SpiWire_Frame s_frame;
static uint32_t s_frameBacon;
static uint64_t s_endAt, s_idleUntil;
static uint32_t s_lastPop;
static uint8_t  s_warned;

#define W_MS    1u
#define W_CLK   2u
#define W_DL    4u
#define W_POP   8u
#define W_FULL  16u

static void warn_once(uint8_t kind, const char *text)
{
    if (s_warned & kind) return;
    s_warned |= kind;
    Vmcu_Warn("%s", text);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

static void update_status(void)
{
    uint32_t st = QSPI0->STATUS & QSPI_STATUS_FLAGS;
    st |= (uint32_t)s_rxCount << QSPI_STATUS_RXFIFOLEVEL_SHIFT;
    st |= (uint32_t)s_txCount << QSPI_STATUS_TXFIFOLEVEL_SHIFT;
    QSPI0->STATUS = st;
}

void Qspi_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    memset(&Vmcu_AurixQspi0, 0, sizeof Vmcu_AurixQspi0);
    s_depth = (b != NULL && b->mcu.fifoDepth > 0u) ? b->mcu.fifoDepth : 4u;
    if (s_depth > QSPI_STATUS_LEVEL_MASK) s_depth = QSPI_STATUS_LEVEL_MASK;
    s_txHead = s_txCount = s_rxHead = s_rxCount = 0u;
    s_busy = 0u;
    s_endAt = NEVER;
    s_idleUntil = 0u;
    s_lastPop = 0u;
    s_warned = 0u;
    update_status();
}

/* the module clock: fSOURCE / clockDiv of the MCU variant */
static uint32_t module_hz(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint32_t div = (b != NULL && b->mcu.clockDiv > 0u) ? b->mcu.clockDiv : 1u;
    return VmcuF_SysClockHz() / div;
}

static uint32_t ns_of(uint64_t cycles, uint32_t hz) { return (uint32_t)((cycles * 1000000000ull + hz / 2u) / hz); }

static void kick(void)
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
    bacon = s_tx[s_txHead].bacon;
    memset(&s_frame, 0, sizeof s_frame);
    s_frame.mosi = s_tx[s_txHead].data;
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
    unit = (field(g, QSPI_GLOBALCON_TQ_SHIFT, QSPI_GLOBALCON_TQ_MASK) + 1u) * (field(econ, QSPI_ECON_Q_SHIFT, QSPI_ECON_Q_MASK) + 1u);
    abc = field(econ, QSPI_ECON_A_SHIFT, QSPI_ECON_ABC_MASK) + field(econ, QSPI_ECON_B_SHIFT, QSPI_ECON_ABC_MASK) +
          field(econ, QSPI_ECON_C_SHIFT, QSPI_ECON_ABC_MASK) + 1u;

    s_frame.cs = cs < VMCU_SPI_CS_LINES ? cs : 0xFFu;
    s_frame.cpol = (econ & QSPI_ECON_CPOL) ? 1u : 0u;
    s_frame.cpha = (econ & QSPI_ECON_CPH) ? 0u : 1u;          /* CPH = 1 latches on the leading edge */
    s_frame.lsbFirst = (bacon & QSPI_BACON_MSB) ? 0u : 1u;
    s_frame.bits = (uint8_t)bits;
    s_frame.cont = (bacon & QSPI_BACON_LAST) ? 0u : 1u;
    s_frame.csDriven = (cs < VMCU_SPI_CS_LINES && (QSPI0->SSOC & QSPI_SSOC_OEN(cs))) ? 1u : 0u;
    s_frame.csIdleHigh = (cs < VMCU_SPI_CS_LINES && (QSPI0->SSOC & QSPI_SSOC_AOL(cs))) ? 0u : 1u;
    s_frame.misoRouted = (b != NULL && (QSPI0->PISEL & QSPI_PISEL_MRIS_MASK) == b->mcu.misoSelect) ? 1u : 0u;
    s_frame.halfPeriodNs = ns_of((uint64_t)unit * abc, hz * 2u);
    s_frame.leadNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_LEAD_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_frame.trailNs = ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_TRAIL_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_frame.startNs = Vmcu_Now();
    if (s_frame.cs == 0xFFu || !SpiWire_Selected(s_frame.cs)) {
        if (s_frame.startNs < s_idleUntil) s_frame.startNs = s_idleUntil;
    }
    if (bits < 32u) s_frame.mosi &= (1u << bits) - 1u;
    s_frameBacon = bacon;
    s_endAt = s_frame.startNs + SpiWire_Duration(&s_frame);
    if (!s_frame.cont)
        s_idleUntil = s_endAt + ns_of((uint64_t)unit * (field(bacon, QSPI_BACON_IDLE_SHIFT, QSPI_BACON_DELAY_MASK) + 1u), hz);
    s_busy = 1u;
    update_status();
}

static void finish_frame(void)
{
    uint32_t w = SpiWire_Transfer(&s_frame);
    s_busy = 0u;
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

uint64_t Qspi_NextEvent(void) { return s_busy ? s_endAt : NEVER; }

void Qspi_ProcessEvent(uint64_t t)
{
    if (!s_busy || s_endAt > t) return;
    finish_frame();
    kick();
}

int Qspi_OnRead(const volatile void *addr, uint32_t *value)
{
    if (addr == &QSPI0->RXEXIT) {
        if (s_rxCount == 0u) {
            QSPI0->STATUS |= QSPI_STATUS_ERR_RXUDF;
            warn_once(W_POP, "QSPI0 RXEXIT read with the RX FIFO empty (STATUS.RXFIFOLEVEL = 0): the value is stale");
            *value = s_lastPop;
            return 1;
        }
        s_lastPop = s_rx[s_rxHead];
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
        update_status();
        kick();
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
```

`vmcu/aurix/aurix.c` (6 edits):

```c id=t5-aurix-c-1 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
/* aurix/aurix.c - behaviour of the AURIX TC3xx-style peripherals */
#include "../vmcu.h"
#include <string.h>
#include <stdio.h>
=======
/* aurix/aurix.c - behaviour of the AURIX TC3xx-style peripherals */
#include "../vmcu.h"
#include "qspi.h"
#include <string.h>
#include <stdio.h>
>>>>>>> REPLACE
```

```c id=t5-aurix-c-2 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
    s_stm[0].match[0] = s_stm[0].match[1] = s_stm[1].match[0] = s_stm[1].match[1] = UINT64_MAX;
    update_clocks();
}

=======
    s_stm[0].match[0] = s_stm[0].match[1] = s_stm[1].match[0] = s_stm[1].match[1] = UINT64_MAX;
    update_clocks();
    Qspi_Reset();
}

>>>>>>> REPLACE
```

```c id=t5-aurix-c-3 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
{
    int pi, x;
    size_t off;
    (void)size;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, IN)) {
=======
{
    int pi, x;
    size_t off;
    uint32_t v;
    (void)size;
    if (Qspi_OnRead(addr, &v)) return v;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, IN)) {
>>>>>>> REPLACE
```

```c id=t5-aurix-c-4 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
    size_t off;
    (void)size;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
=======
    size_t off;
    (void)size;
    if (Qspi_OnWrite(addr, v)) return;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
>>>>>>> REPLACE
```

```c id=t5-aurix-c-5 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
        for (c = 0; c < 2; c++)
            if (s_stm[x].match[c] < e) e = s_stm[x].match[c];
    return e;
}
=======
        for (c = 0; c < 2; c++)
            if (s_stm[x].match[c] < e) e = s_stm[x].match[c];
    if (Qspi_NextEvent() < e) e = Qspi_NextEvent();
    return e;
}
>>>>>>> REPLACE
```

```c id=t5-aurix-c-6 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
        update_clocks();
    }
    for (x = 0; x < 2; x++) {
        for (c = 0; c < 2; c++) {
=======
        update_clocks();
    }
    Qspi_ProcessEvent(t);
    for (x = 0; x < 2; x++) {
        for (c = 0; c < 2; c++) {
>>>>>>> REPLACE
```

`vmcu/aurix/meta.c` (2 edits):

```c id=t5-meta-c-1 replace=vmcu/aurix/meta.c
<<<<<<< FIND
        strcpy(periph, "SRC");
        sprintf(name, "STM%uSR%u", (unsigned)(r / 2u), (unsigned)(r % 2u));
        return 1;
    }
=======
        strcpy(periph, "SRC");
        sprintf(name, "STM%uSR%u", (unsigned)(r / 2u), (unsigned)(r % 2u));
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
>>>>>>> REPLACE
```

```c id=t5-meta-c-2 replace=vmcu/aurix/meta.c
<<<<<<< FIND
    reg("CCUCON0", SCU->CCUCON0, "[\"STMDIV\",0,4],[\"CLKSEL\",28,2]");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < 1024u; pin++) {
=======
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
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m1a-plan.md . t5-regs-h-1 t5-qspi-h t5-qspi-c t5-aurix-c-1 t5-aurix-c-2 t5-aurix-c-3 t5-aurix-c-4 t5-aurix-c-5 t5-aurix-c-6 t5-meta-c-1 t5-meta-c-2
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref`
Expected: `Step 0 · Qspi: 15/15 passed` and `RESULT (aurix, reference): 140/140 passed`.

Run: `node tests/test_dashboard.mjs --flavor aurix`
Expected: `RESULT dashboard (aurix): 17/17 passed`.

- [ ] **Step 5: Commit**

```bash
git add vmcu/aurix tests/test_qspi_aurix.c
git commit -m "feat(mcal-lab): add AURIX QSPI0 model with BACON frames, SSOC and PISEL" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 6: Final verification

**Files:** none changed.

- [ ] **Step 1: Reference builds, both flavours**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 140/140 passed` and `RESULT (spc58, reference): 140/140 passed`.

- [ ] **Step 2: Learner builds still behave as before**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: every step-0 suite passes and the totals are `RESULT (aurix): 94/140 passed` and `RESULT (spc58): 94/140 passed` (before this milestone: 40/86 and 39/85; the 54 and 55 new passes are the step-0 suites, the skeletons fail exactly as before).

- [ ] **Step 3: Dashboard, both flavours**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `17/17 passed` on both.

- [ ] **Step 4: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output.

## What comes next

Milestone 1b (separate plan): `mcal/include/Spi.h` (R4.4), the generic `Spi.c` and the DSPI/QSPI `Spi_Hw.c` in sync and async-polling modes, reference and skeleton versions; the Spi module in the ARXML, `gen_config.py` output for it and `Bench_Cfg.c` from fixed variant JSON files (`devices/`); exercise steps for the SPI path; README section.
