# Real-board track R3a-0: the walking skeleton — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Put the `aurix-1` board on a real chip, end to end: a TC36x pin table read from the Infineon data sheet, the MCU variant in a new format that names real pins, the AURIX port model and the generator limited to the pins and ALT functions the chip has, the three L9966 beside the SPI bench with their RST, SYNC and INT pins wired to MCU pins and a switch on one IO pin, a Board page that lists those nets, and a step 8 check for one RST/INT pair.

**Architecture:** `tools/pintable.py` turns the data sheet's pin definition tables (pdftotext text) into `devices/mcu/pins/tc36x.json` and checks the file against the PDF. A format-2 MCU variant (`"chip": "tc36x"`) names pins only; `variants.load` looks up the ALT numbers and the MRST select in the table and adds the format-1 keys, so every tool that reads format 1 keeps working. The generator writes `Chip_Cfg.c` (the chip's pins and ALT bits) for the port model, and puts a `Vmcu_ChipBoard` (nets and sensors) on the bench in `Bench_Cfg.c`. The new `vmcu/board.c` owns the L9966 models (they stay off the SPI wire until R3b), feeds MCU pin levels to their RST and SYNC, shows their INT on MCU pins, runs their events on the simulator clock, and maps sensors onto the chips' IO hooks.

**Tech Stack:** C99 and clang (the lab's `tools/build.py`, warnings are errors), the `tlib` C test harness, Python 3 standard library with `unittest`, pdftotext (poppler) for the pin-table check only.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-09-real-board-design.md` (commit 8472908, corrected in 0cc77b8), the R3a-0 item. Sources: Infineon TC36x AA-Step Data Sheet V1.1, 2021-03 (`D:\Embedded\datasheet\Microcontroller\infineon-sak-tc36xdp-datasheet-en.pdf`, package LFBGA-292, Tables 2-1 to 2-14); the ST L9966 data sheet DS12459 Rev 10 for the strap and pin behaviour the R2 model already follows.

**How this plan was made:** the five tasks were built and run in a scratch copy of the lab before the plan was written; the plan was then replayed from a clean copy (at 0cc77b8) with the block tool. With the blocks exactly as given, each step prints the "Expected" lines below; at the end the reference builds pass `RESULT (aurix, reference): 443/443 passed` and `RESULT (spc58, reference): 434/434 passed`, your drivers `RESULT (aurix): 374/443 passed` and `RESULT (spc58): 365/434 passed` (the same 69 failures as before: the step 8 check and the Spi cases of steps 9–12), and the dashboard `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`. If a result differs from an "Expected" line, the transcription differs from the plan: compare before changing code. Link and compile errors name object files with a hash (`test_board_aurix-1a2b3c.o`); the hash in your build may differ.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`. Start from a clean working tree at 0cc77b8 (untracked files outside the paths below do not matter; never add `.claude/` or `docs/port-debug-cheatsheet.*`, never stage the `embedded_questionnaire_bot` submodule).
- Add files by path. Never `git commit -a` (the repository's `node_modules` shows line-ending noise).
- The data sheet PDF is found at `../../datasheet/Microcontroller` from the lab folder, or in the folder named by the environment variable `MCAL_LAB_DATASHEETS`. pdftotext must be on the PATH for the `DataSheet` cases of `tests/test_pintable.py`; without it or the PDF they report skipped, and the facts in the pin table are unchecked: get both before Task 2.
- Every pin fact comes from the data sheet through `devices/mcu/pins/tc36x.json`; a message or page that cites the data sheet cites its table and page (`TC36x Table 2-9, page 61`). A wrong data-sheet fact on a page or in a message is a defect.
- `aurix-2` and the `--seed` sets keep variant format 1 and the lab's pin limits (AURIX P00 and P33 ALT1–ALT3, other ports ALT1–ALT7). The SPC58 flavour does not change.
- Until the switch-over (R3b) the LSBC stays on CS0 and the LEE25 on CS1 of the board's QSPI0 (`P20.8` SLSO0, `P20.9` SLSO1); `VMCU_SPI_CS_LINES` stays 2; the L9966s and the TCAN2451 are not on the SPI wire. The TCAN2451 has no nets in R3a.
- Pin IDs are port × 16 + pin: P20.8 = 328, P20.9 = 329, P20.11 = 331, P20.12 = 332, P20.14 = 334, P33.0 = 528, P33.3 = 531, P10.5 = 165.
- Board resistors (Board page and model): RST and SYNC nets 10 kΩ to GND, INT nets 10 kΩ to VDD; a switch closed to BAT is 12000 mV on the IO pin, closed to GND 0 Ω.
- C99, compiled by `tools/build.py` with clang, warnings are errors (`-Wmissing-field-initializers` included: every `Vmcu_SpiBench` initializer names its last field). Python: standard library only.
- Text files use LF line endings (the block tool writes LF). Several files contain UTF-8 characters (Ω, –, §, µ, ×): keep them UTF-8.
- Commit messages: English, `feat(mcal-lab): ...` or `docs(mcal-lab): ...`, ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec and decisions made while pre-building

The spec was corrected for the first four in 0cc77b8.

- **The TCAN2451 is not wired in R3a.** Its model starts the watchdog in the initial long window at power-up and resets the ECU when nothing triggers it; with the chip off the wire nothing can. Its nINT and nRST (ESR0) nets, the variant keys `tcanNint` and `tcanNrst` and its dashboard bits come with R3b. The Board page says so.
- **The L9966s are off the SPI wire in R3a.** `board.c` owns them (`DevL9966_Init`), runs their events and wires their side pins.
- **The chip board rides on the bench:** `Vmcu_SpiBench.chips` points at a `Vmcu_ChipBoard` in the generated `Bench_Cfg.c`; `Board_Cfg.c` keeps the LED and switch of `board.json`.
- **The QSPI array and `SpiLabModule` move to R3a-1**, where boards on other modules first appear. A format-2 variant may name only `QSPI0` until then (the model has one unit).
- **The whole TC36x table is generated** (every port pin of the LFBGA-292, Tables 2-1 to 2-14), not only the rows `aurix-1` uses: the tool reads all of them at no extra cost, and the port model needs the full list of pins.
- **A floating RST or SYNC pin reads 0** through the board's 10 kΩ pull-down, which wins over the pad's weak pull-up; an INT pin reads the chip's open-drain level through the 10 kΩ pull-up.
- **The fixture's `Flex` pin moves from P20.8 to P10.5 (ALT5, `GPT120_T6OUT`)**: P20.8 is the board's QSPI0_SLSO0, and the pin must allow an ALT above 3 under both the TC36x table (`aurix-1`) and the lab limits (`aurix-2`).
- **The MCU page of a real chip** lists the MRST inputs the table gives (`P20.12`, MRSTA, select 0) instead of the lab's made-up choices.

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
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `tools/pintable.py` | the pin tables: read the data-sheet text, write and check `devices/mcu/pins/<chip>.json`; lookups (`alts`, `alt_of`, `input_letter`, `cite`) | 1 |
| `devices/mcu/pins/tc36x.json` | the TC36x LFBGA-292 pins and their O1–O7 and input functions | 1 |
| `tests/test_pintable.py` | file format, lookups, the text reader, the file against the data sheet | 1 |
| `tools/build.py` | runs `test_pintable.py` with the Python suites; reports skipped cases | 1 |
| `devices/mcu/aurix-1.json` | the real board: chip, QSPI0 pins, L9966 side pins, straps, sensors | 2 |
| `tools/variants.py` | format-2 validation and `expand` (Task 2); `chip_nets`, the chip board in `Bench_Cfg.c` (Task 4) | 2, 4 |
| `tools/datasheet.py` | the MCU page of a real chip; Board §4 Other chips (Task 2); nets from `chip_nets` (Task 4) | 2, 4 |
| `tests/config/aurix/Mcal.arxml` | the fixture on `aurix-1`'s pins (Task 2); one L9966 RST/INT pair (Task 5) | 2, 5 |
| `vmcu/aurix/regs.h`, `vmcu/aurix/aurix.c` | the port model on the chip's pins and ALT functions | 3 |
| `tools/gen_config.py` | the ALT and pin checks against the chip, `Chip_Cfg.c` (Task 3); the step 8 side-pin check (Task 5) | 3, 5 |
| `vmcu/vmcu.h`, `vmcu/board.h`, `vmcu/board.c`, `vmcu/vmcu.c` | the chip board: nets, sensors, events | 4 |
| `tests/spi_test.h` | the test bench names its `chips` field | 4 |
| `tools/refcfg.py` | a lab board's reference configuration drops the L9966 pins | 5 |
| `README.md` | step 8, the pin capabilities and the variants paragraph | 5 |

---
### Task 1: TC36x pin table from the data sheet

**Files:**
- Create: `tools/pintable.py`, `devices/mcu/pins/tc36x.json`
- Modify: `tools/build.py`
- Test: `tests/test_pintable.py`

**Interfaces:**
- Consumes: nothing new.
- Produces (module `pintable`, imported by Tasks 2 and 3): `load(chip) -> dict` (keys `chip`, `doc`, `package`, `ports` {"P20": [0, 1, ...]}, `pins` {"P20.11": {"table", "page", "in": [...], "out": {"O3": "QSPI0_SCLK", ...}}}); `chips() -> list`; `row(chip, pin) -> dict | None`; `alts(chip, pin) -> {n: function}`; `alt_of(chip, pin, signal) -> int | None` (`alt_of("tc36x", "P20.11", "QSPI0_SCLK") == 3`); `input_letter(chip, pin, signal) -> str | None` (`"A"` for `QSPI0_MRSTA` on P20.12, given the signal `QSPI0_MRST`); `cite(chip, pin) -> str` (`cite("tc36x", "P20.11") == "TC36x Table 2-9, page 63"`); `datasheet_text(chip) -> str | None`; `from_text(chip, text) -> dict`; `differences(chip, text) -> list`; command line `make <chip>` and `check <chip>`.

`devices/mcu/pins/tc36x.json` is what `python tools/pintable.py make tc36x` writes from the PDF. It is given whole below so that the plan does not depend on your pdftotext version; Step 4 checks it against the data sheet.

- [ ] **Step 1: Write the failing tests**

`tests/test_pintable.py`:

```python id=t1-tests-test-pintable-py create=tests/test_pintable.py
#!/usr/bin/env python3
"""test_pintable.py - step 0: the pin tables of the real MCUs (devices/mcu/pins/<chip>.json) are well
formed, the lookups the tools use return the data sheet's rows, the text reader handles the layout the
tables have in pdftotext output, and each file still matches its data sheet PDF. The last test needs
pdftotext and the PDF (../../datasheet/Microcontroller or MCAL_LAB_DATASHEETS); without them it is
skipped. Run:
    python tests/test_pintable.py
"""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import pintable  # noqa: E402


class Format(unittest.TestCase):
    def test_every_chip_has_a_source(self):
        self.assertEqual(pintable.chips(), sorted(pintable.SOURCES))

    def test_ports_and_rows_agree(self):
        for chip in pintable.chips():
            t = pintable.load(chip)
            listed = {"%s.%d" % (p, i) for p, idx in t["ports"].items() for i in idx}
            self.assertEqual(listed, set(t["pins"]), chip)

    def test_rows_are_well_formed(self):
        for chip in pintable.chips():
            t = pintable.load(chip)
            for pin, r in t["pins"].items():
                self.assertRegex(pin, r"^P\d\d\.\d{1,2}$")
                self.assertIn(r["table"], pintable.SOURCES[chip]["tables"], pin)
                self.assertIsInstance(r["page"], int, pin)
                self.assertTrue(set(r["out"]) <= {"O%d" % n for n in range(1, 8)}, pin)
                self.assertTrue(all(re.match(r"^[A-Z][A-Z0-9]*_[A-Z0-9_]+$", s) for s in r["in"] + list(r["out"].values())), pin)


class Lookups(unittest.TestCase):
    def test_alt_of_an_output_function(self):
        self.assertEqual(pintable.alt_of("tc36x", "P20.11", "QSPI0_SCLK"), 3)
        self.assertEqual(pintable.alt_of("tc36x", "P20.13", "QSPI0_SCLK"), 5)
        self.assertIsNone(pintable.alt_of("tc36x", "P20.11", "QSPI1_SCLK"))

    def test_alts_of_a_pin(self):
        self.assertEqual(pintable.alts("tc36x", "P20.14"), {1: "GTM_TOUT70", 3: "QSPI0_MTSR"})
        self.assertEqual(pintable.alts("tc36x", "P20.4"), {})   # TC36x P20 has no pin 4

    def test_input_letter(self):
        self.assertEqual(pintable.input_letter("tc36x", "P20.12", "QSPI0_MRST"), "A")
        self.assertEqual(pintable.input_letter("tc36x", "P15.7", "QSPI2_MRST"), "B")
        self.assertIsNone(pintable.input_letter("tc36x", "P20.11", "QSPI0_MRST"))

    def test_rows_and_citation(self):
        self.assertIsNone(pintable.row("tc36x", "P20.4"))
        self.assertEqual(pintable.row("tc36x", "P20.8")["table"], "2-9")
        self.assertEqual(pintable.cite("tc36x", "P20.8"), "TC36x Table 2-9, page 61")
        self.assertEqual(pintable.load("tc36x")["ports"]["P20"], [0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14])


# one pin block the way pdftotext -layout prints it: columns interleaved, On codes off by a line
BLOCK = """\
Table 2-9 Port 20 Functions (cont'd)
Ball Symbol                Ctrl. Buffer       Function
E19 P20.10                                    Transmit output
           GTM_TIM2_IN6_6             PU1 /   Monitor input 2
           P20.10                             Reference input 2
           GTM_TOUT66      O0         VEXT /  Master slave select output
           ASCLIN1_ATX                ES      Master slave select output
           IOM_MON2_13     O1                 CAN transmit output node 3
           IOM_REF2_13                        Monitor input 2
           QSPI0_SLSO6     O2                 Reference input 2
           \u2014                                  Shift clock output
           CAN03_TXD       O3                 T12 PWM channel 62
           --              O4                 Monitor input 1
           IOM_REF2_8      O5                 Reference input 1
           ASCLIN1_ASCLK
           CCU61_CC62      O6
Data Sheet                                         62      V 1.1, 2021-03
"""


class TextReader(unittest.TestCase):
    def test_a_block_is_read_by_position(self):
        b = pintable.blocks(BLOCK)
        symbols, page = b["2-9"]["P20.10"]
        self.assertEqual(page, 62)
        ins, outs = pintable.decode(symbols, "P20.10")
        self.assertEqual(ins, ["GTM_TIM2_IN6_6"])
        self.assertEqual(outs, {"O1": "GTM_TOUT66", "O2": "ASCLIN1_ATX", "O3": "QSPI0_SLSO6", "O5": "CAN03_TXD",
                                "O7": "ASCLIN1_ASCLK"})


class DataSheet(unittest.TestCase):
    def test_files_match_their_data_sheets(self):
        for chip in pintable.chips():
            text = pintable.datasheet_text(chip)
            if text is None:
                self.skipTest("datasheet text not found: needs pdftotext and %s" % pintable.SOURCES[chip]["pdf"])
            self.assertEqual(pintable.differences(chip, text), [], chip)


if __name__ == "__main__":
    unittest.main()
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t1-tests-test-pintable-py
```

- [ ] **Step 2: Run the tests to see them fail**

The module does not exist yet:

Run: `python tests/test_pintable.py`
Expected:

```text
ModuleNotFoundError: No module named 'pintable'
```

- [ ] **Step 3: Write the pin-table tool and the TC36x table**

`devices/mcu/pins/tc36x.json`:

```json id=t1-devices-mcu-pins-tc36x-json create=devices/mcu/pins/tc36x.json
{
  "chip": "tc36x",
  "doc": "TC36x AA-Step Data Sheet V1.1, 2021-03",
  "pdf": "infineon-sak-tc36xdp-datasheet-en.pdf",
  "package": "LFBGA-292",
  "ports": {
    "P00": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
    "P02": [0, 1, 2, 3, 4, 5, 6, 7, 8],
    "P10": [0, 1, 2, 3, 4, 5, 6, 7, 8],
    "P11": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
    "P12": [0, 1],
    "P13": [0, 1, 2, 3],
    "P14": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10],
    "P15": [0, 1, 2, 3, 4, 5, 6, 7, 8],
    "P20": [0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 14],
    "P21": [0, 1, 2, 3, 4, 5],
    "P22": [0, 1, 2, 3],
    "P23": [0, 1, 2, 3, 4, 5],
    "P32": [0, 1, 2, 3, 4],
    "P33": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13]
  },
  "pins": {
    "P00.0": {"table": "2-1", "page": 16, "in": ["GTM_TIM2_IN0_1", "CCU61_CTRAPA", "CCU60_T12HRE", "MSC0_INJ0", "GETH_MDIOA"], "out": {"O1": "GTM_TOUT9", "O2": "ASCLIN3_ASCLK", "O3": "ASCLIN3_ATX", "O5": "CAN10_TXD", "O7": "CCU60_COUT63"}},
    "P00.1": {"table": "2-1", "page": 17, "in": ["GTM_TIM2_IN1_1", "CCU60_CC60INB", "ASCLIN3_ARXE", "CAN10_RXDA", "PSI5_RX0A", "CCU61_CC60INA", "SENT_SENT0B", "EVADC_G9CH11"], "out": {"O1": "GTM_TOUT10", "O2": "ASCLIN3_ATX", "O6": "SENT_SPC0", "O7": "CCU61_CC60"}},
    "P00.2": {"table": "2-1", "page": 18, "in": ["GTM_TIM2_IN1_2", "SENT_SENT1B", "EVADC_G9CH10"], "out": {"O1": "GTM_TOUT11", "O2": "ASCLIN3_ASCLK", "O4": "PSI5_TX0", "O5": "CAN03_TXD", "O6": "QSPI3_SLSO4", "O7": "CCU61_COUT60"}},
    "P00.3": {"table": "2-1", "page": 19, "in": ["GTM_TIM2_IN2_1", "CCU60_CC61INB", "EDSADC_DSCIN3A", "PSI5_RX1A", "CAN03_RXDA", "PSI5S_RXA", "SENT_SENT2B", "CCU61_CC61INA", "EVADC_G9CH9"], "out": {"O1": "GTM_TOUT12", "O2": "ASCLIN3_ASLSO", "O4": "EDSADC_DSCOUT3", "O6": "SENT_SPC2", "O7": "CCU61_CC61"}},
    "P00.4": {"table": "2-1", "page": 20, "in": ["GTM_TIM2_IN3_1", "SCU_E_REQ2_2", "SENT_SENT3B", "EDSADC_DSDIN3A", "EDSADC_SGNA", "ASCLIN10_ARXA", "EVADC_G9CH8"], "out": {"O1": "GTM_TOUT13", "O2": "PSI5S_TX", "O3": "CAN11_TXD", "O4": "PSI5_TX1", "O6": "SENT_SPC3", "O7": "CCU61_COUT61"}},
    "P00.5": {"table": "2-1", "page": 21, "in": ["GTM_TIM2_IN4_1", "CCU60_CC62INB", "EDSADC_DSCIN2A", "CCU61_CC62INA", "SENT_SENT4B", "CAN11_RXDB", "GTM_DTMT1_1", "EVADC_G9CH7"], "out": {"O1": "GTM_TOUT14", "O2": "EDSADC_CGPWMN", "O3": "QSPI3_SLSO3", "O4": "EDSADC_DSCOUT2", "O5": "EVADC_FC0BFLOUT", "O6": "SENT_SPC4", "O7": "CCU61_CC62"}},
    "P00.6": {"table": "2-1", "page": 21, "in": ["GTM_TIM2_IN5_1", "EDSADC_DSDIN2A", "SENT_SENT5B", "ASCLIN5_ARXA", "EVADC_G9CH6"], "out": {"O1": "GTM_TOUT15", "O2": "EDSADC_CGPWMP", "O5": "EVADC_EMUX10", "O6": "SENT_SPC5", "O7": "CCU61_COUT62"}},
    "P00.7": {"table": "2-1", "page": 22, "in": ["GTM_TIM2_IN6_1", "CCU61_CC60INC", "SENT_SENT6B", "GPT120_T2INA", "CCU61_CCPOS0A", "CCU60_T12HRB", "GTM_DTMT0_2", "EVADC_G9CH5"], "out": {"O1": "GTM_TOUT16", "O2": "ASCLIN5_ATX", "O5": "EVADC_EMUX11", "O6": "SENT_SPC6", "O7": "CCU61_CC60"}},
    "P00.8": {"table": "2-1", "page": 22, "in": ["GTM_TIM2_IN7_1", "CCU61_CC61INC", "SENT_SENT7B", "GPT120_T2EUDA", "CCU61_CCPOS1A", "CCU60_T13HRB", "ASCLIN10_ARXB", "EVADC_G9CH4"], "out": {"O1": "GTM_TOUT17", "O2": "QSPI3_SLSO6", "O3": "ASCLIN10_ATX", "O5": "EVADC_EMUX12", "O6": "SENT_SPC7", "O7": "CCU61_CC61"}},
    "P00.9": {"table": "2-1", "page": 23, "in": ["GTM_TIM1_IN0_1", "GTM_TIM0_IN0_1", "CCU61_CC62INC", "SENT_SENT8B", "CCU61_CCPOS2A", "EDSADC_DSCIN1A", "EDSADC_ITR3F", "GPT120_T4EUDA", "CCU60_T13HRC", "CCU60_T12HRC", "EVADC_G9CH3"], "out": {"O1": "GTM_TOUT18", "O2": "QSPI3_SLSO7", "O3": "ASCLIN3_ARTS", "O4": "EDSADC_DSCOUT1", "O5": "ASCLIN4_ATX", "O6": "SENT_SPC8", "O7": "CCU61_CC62"}},
    "P00.10": {"table": "2-1", "page": 23, "in": ["GTM_TIM1_IN1_1", "GTM_TIM0_IN1_1", "SENT_SENT9B", "EDSADC_DSDIN1A", "EVADC_G9CH2"], "out": {"O1": "GTM_TOUT19", "O2": "ASCLIN4_ASCLK", "O6": "SENT_SPC9", "O7": "CCU61_COUT63"}},
    "P00.11": {"table": "2-1", "page": 24, "in": ["GTM_TIM1_IN2_1", "GTM_TIM0_IN2_1", "CCU60_CTRAPA", "EDSADC_DSCIN0A", "CCU61_T12HRE", "EVADC_G9CH1"], "out": {"O1": "GTM_TOUT20", "O2": "ASCLIN4_ASLSO", "O4": "EDSADC_DSCOUT0"}},
    "P00.12": {"table": "2-1", "page": 24, "in": ["GTM_TIM1_IN3_1", "GTM_TIM0_IN3_1", "ASCLIN3_ACTSA", "EDSADC_DSDIN0A", "ASCLIN4_ARXA", "EVADC_G9CH0"], "out": {"O1": "GTM_TOUT21", "O7": "CCU61_COUT63"}},
    "P02.0": {"table": "2-2", "page": 25, "in": ["GTM_TIM1_IN0_2", "GTM_TIM0_IN0_2", "CCU61_CC60INB", "ASCLIN2_ARXG", "CCU60_CC60INA", "SCU_E_REQ3_2", "GTM_DTMA0_0"], "out": {"O1": "GTM_TOUT0", "O2": "ASCLIN2_ATX", "O3": "QSPI3_SLSO1", "O4": "EDSADC_CGPWMN", "O5": "CAN00_TXD", "O6": "ERAY0_TXDA", "O7": "CCU60_CC60"}},
    "P02.1": {"table": "2-2", "page": 26, "in": ["GTM_TIM1_IN1_2", "GTM_TIM0_IN1_2", "ERAY0_RXDA2", "ASCLIN2_ARXB", "CAN00_RXDA", "SCU_E_REQ2_1"], "out": {"O1": "GTM_TOUT1", "O3": "QSPI3_SLSO2", "O4": "EDSADC_CGPWMP", "O7": "CCU60_COUT60"}},
    "P02.2": {"table": "2-2", "page": 27, "in": ["GTM_TIM1_IN2_2", "GTM_TIM0_IN2_2", "CCU61_CC61INB", "CCU60_CC61INA"], "out": {"O1": "GTM_TOUT2", "O2": "ASCLIN1_ATX", "O3": "QSPI3_SLSO3", "O4": "PSI5_TX0", "O5": "CAN02_TXD", "O6": "ERAY0_TXDB", "O7": "CCU60_CC61"}},
    "P02.3": {"table": "2-2", "page": 28, "in": ["GTM_TIM1_IN3_2", "GTM_TIM0_IN3_2", "ERAY0_RXDB2", "CAN02_RXDB", "ASCLIN1_ARXG", "PSI5_RX0B"], "out": {"O1": "GTM_TOUT3", "O2": "ASCLIN2_ASLSO", "O3": "QSPI3_SLSO4", "O7": "CCU60_COUT61"}},
    "P02.4": {"table": "2-2", "page": 29, "in": ["GTM_TIM1_IN4_1", "GTM_TIM0_IN4_1", "CCU61_CC62INB", "QSPI3_SLSIA", "CCU60_CC62INA", "I2C0_SDAA", "CAN11_RXDA", "CAN0_ECTT1"], "out": {"O1": "GTM_TOUT4", "O2": "ASCLIN2_ASCLK", "O3": "QSPI3_SLSO0", "O4": "PSI5S_CLK", "O5": "I2C0_SDA", "O6": "ERAY0_TXENA", "O7": "CCU60_CC62"}},
    "P02.5": {"table": "2-2", "page": 30, "in": ["GTM_TIM1_IN5_1", "GTM_TIM0_IN5_1", "I2C0_SCLA", "PSI5_RX1B", "PSI5S_RXB", "QSPI3_MRSTA", "SENT_SENT3C", "CAN0_ECTT2"], "out": {"O1": "GTM_TOUT5", "O2": "CAN11_TXD", "O3": "QSPI3_MRST", "O5": "I2C0_SCL", "O6": "ERAY0_TXENB", "O7": "CCU60_COUT62"}},
    "P02.6": {"table": "2-2", "page": 31, "in": ["GTM_TIM1_IN6_1", "GTM_TIM0_IN6_1", "CCU60_CC60INC", "SENT_SENT2C", "GPT120_T3INA", "CCU60_CCPOS0A", "CCU61_T12HRB", "QSPI3_MTSRA"], "out": {"O1": "GTM_TOUT6", "O2": "PSI5S_TX", "O3": "QSPI3_MTSR", "O4": "PSI5_TX1", "O5": "EVADC_EMUX00", "O7": "CCU60_CC60"}},
    "P02.7": {"table": "2-2", "page": 32, "in": ["GTM_TIM1_IN7_1", "GTM_TIM0_IN7_1", "CCU60_CC61INC", "SENT_SENT1C", "EDSADC_DSCIN3B", "GPT120_T3EUDA", "CCU60_CCPOS1A", "QSPI3_SCLKA", "CCU61_T13HRB"], "out": {"O1": "GTM_TOUT7", "O3": "QSPI3_SCLK", "O4": "EDSADC_DSCOUT3", "O5": "EVADC_EMUX01", "O6": "SENT_SPC1", "O7": "CCU60_CC61"}},
    "P02.8": {"table": "2-2", "page": 33, "in": ["GTM_TIM2_IN0_2", "CCU60_CC62INC", "SENT_SENT0C", "CCU60_CCPOS2A", "EDSADC_DSDIN3B", "CDTM0_DTM4", "EDSADC_ITR3E", "GPT120_T4INA", "CCU61_T12HRC", "CCU61_T13HRC", "GTM_DTMA0_1"], "out": {"O1": "GTM_TOUT8", "O2": "QSPI3_SLSO5", "O3": "ASCLIN8_ASCLK", "O5": "EVADC_EMUX02", "O6": "GETH_MDC", "O7": "CCU60_CC62"}},
    "P10.0": {"table": "2-3", "page": 34, "in": ["GTM_TIM1_IN4_2", "GTM_TIM0_IN4_2", "GPT120_T6EUDB", "ASCLIN11_ARXA", "GETH_RXERC"], "out": {"O1": "GTM_TOUT102", "O2": "ASCLIN11_ATX", "O3": "QSPI1_SLSO10", "O4": "CDTM0_DTM0"}},
    "P10.1": {"table": "2-3", "page": 34, "in": ["GTM_TIM1_IN1_3", "GTM_TIM0_IN1_3", "GPT120_T5EUDB", "QSPI1_MRSTA", "GTM_DTMT0_1"], "out": {"O1": "GTM_TOUT103", "O2": "QSPI1_MTSR", "O3": "QSPI1_MRST", "O4": "MSC0_EN1", "O5": "EVADC_FC1BFLOUT"}},
    "P10.2": {"table": "2-3", "page": 35, "in": ["GTM_TIM1_IN2_3", "GTM_TIM0_IN2_3", "CAN02_RXDE", "MSC0_SDI1", "QSPI1_SCLKA", "GPT120_T6INB", "SCU_E_REQ2_0"], "out": {"O1": "GTM_TOUT104", "O3": "QSPI1_SCLK", "O4": "MSC0_EN0"}},
    "P10.3": {"table": "2-3", "page": 35, "in": ["GTM_TIM1_IN3_3", "GTM_TIM0_IN3_3", "QSPI1_MTSRA", "SCU_E_REQ3_0", "GPT120_T5INB"], "out": {"O1": "GTM_TOUT105", "O3": "QSPI1_MTSR", "O4": "MSC0_EN0", "O6": "CAN02_TXD"}},
    "P10.4": {"table": "2-3", "page": 36, "in": ["GTM_TIM1_IN6_2", "GTM_TIM0_IN6_2", "QSPI1_MTSRC", "CCU60_CCPOS0C", "GPT120_T3INB", "ASCLIN11_ARXB"], "out": {"O1": "GTM_TOUT106", "O3": "QSPI1_SLSO8", "O4": "QSPI1_MTSR", "O5": "MSC0_EN0"}},
    "P10.5": {"table": "2-3", "page": 36, "in": ["GTM_TIM1_IN2_4", "GTM_TIM0_IN2_4", "PMS_HWCFG4IN", "MSC0_INJ1"], "out": {"O1": "GTM_TOUT107", "O2": "ASCLIN2_ATX", "O3": "QSPI3_SLSO8", "O4": "QSPI1_SLSO9", "O5": "GPT120_T6OUT", "O6": "ASCLIN2_ASLSO"}},
    "P10.6": {"table": "2-3", "page": 37, "in": ["GTM_TIM1_IN3_4", "GTM_TIM0_IN3_4", "ASCLIN2_ARXD", "QSPI3_MTSRB", "PMS_HWCFG5IN"], "out": {"O1": "GTM_TOUT108", "O2": "ASCLIN2_ASCLK", "O3": "QSPI3_MTSR", "O4": "GPT120_T3OUT", "O6": "QSPI1_MRST"}},
    "P10.7": {"table": "2-3", "page": 37, "in": ["GTM_TIM1_IN0_3", "GTM_TIM0_IN0_3", "GPT120_T3EUDB", "ASCLIN2_ACTSA", "QSPI3_MRSTB", "SCU_E_REQ0_2", "CCU60_CCPOS1C"], "out": {"O1": "GTM_TOUT109", "O3": "QSPI3_MRST", "O6": "CAN12_TXD"}},
    "P10.8": {"table": "2-3", "page": 38, "in": ["GTM_TIM1_IN5_2", "GTM_TIM0_IN5_2", "CAN12_RXDB", "GPT120_T4INB", "QSPI3_SCLKB", "SCU_E_REQ1_2", "CCU60_CCPOS2C"], "out": {"O1": "GTM_TOUT110", "O2": "ASCLIN2_ARTS", "O3": "QSPI3_SCLK"}},
    "P11.0": {"table": "2-4", "page": 38, "in": ["GTM_TIM2_IN0_7", "ASCLIN3_ARXB", "GTM_DTMA2_1"], "out": {"O1": "GTM_TOUT119", "O2": "ASCLIN3_ATX", "O5": "CAN11_TXD", "O6": "GETH_TXD3"}},
    "P11.1": {"table": "2-4", "page": 39, "in": ["GTM_TIM2_IN1_6"], "out": {"O1": "GTM_TOUT120", "O2": "ASCLIN3_ASCLK", "O3": "ASCLIN3_ATX", "O5": "CAN12_TXD", "O6": "GETH_TXD2"}},
    "P11.2": {"table": "2-4", "page": 39, "in": ["GTM_TIM2_IN1_3"], "out": {"O1": "GTM_TOUT95", "O3": "QSPI0_SLSO5", "O4": "QSPI1_SLSO5", "O5": "MSC0_EN1", "O6": "GETH_TXD1", "O7": "CCU60_COUT63"}},
    "P11.3": {"table": "2-4", "page": 40, "in": ["GTM_TIM2_IN2_2", "MSC0_SDI3", "QSPI1_MRSTB"], "out": {"O1": "GTM_TOUT96", "O3": "QSPI1_MRST", "O4": "ERAY0_TXDA", "O6": "GETH_TXD0", "O7": "CCU60_COUT62"}},
    "P11.4": {"table": "2-4", "page": 40, "in": ["GTM_TIM2_IN2_6", "GETH_RXCLKB"], "out": {"O1": "GTM_TOUT121", "O2": "ASCLIN3_ASCLK", "O5": "CAN13_TXD", "O6": "GETH_TXER", "O7": "GETH_TXCLK"}},
    "P11.5": {"table": "2-4", "page": 41, "in": ["GTM_TIM2_IN3_8", "GETH_TXCLKA", "GETH_GREFCLK"], "out": {"O1": "GTM_TOUT122"}},
    "P11.6": {"table": "2-4", "page": 41, "in": ["GTM_TIM2_IN3_2", "QSPI1_SCLKB"], "out": {"O1": "GTM_TOUT97", "O2": "ERAY0_TXENB", "O3": "QSPI1_SCLK", "O4": "ERAY0_TXENA", "O5": "MSC0_FCLP", "O6": "GETH_TXEN", "O7": "GETH_TCTL"}},
    "P11.7": {"table": "2-4", "page": 42, "in": ["GTM_TIM2_IN4_7", "GETH_RXD3A", "CAN11_RXDD"], "out": {"O1": "GTM_TOUT123"}},
    "P11.8": {"table": "2-4", "page": 42, "in": ["GTM_TIM2_IN5_8", "GETH_RXD2A", "CAN12_RXDD"], "out": {"O1": "GTM_TOUT124"}},
    "P11.9": {"table": "2-4", "page": 43, "in": ["GTM_TIM2_IN4_2", "QSPI1_MTSRB", "ERAY0_RXDA1", "GETH_RXD1A"], "out": {"O1": "GTM_TOUT98", "O3": "QSPI1_MTSR", "O5": "MSC0_SOP", "O7": "CCU60_COUT60"}},
    "P11.10": {"table": "2-4", "page": 43, "in": ["GTM_TIM2_IN5_2", "GTM_TIM2_IN0_9", "CAN03_RXDD", "ERAY0_RXDB1", "ASCLIN1_ARXE", "SCU_E_REQ6_3", "MSC0_SDI0", "GETH_RXD0A", "QSPI1_SLSIA"], "out": {"O1": "GTM_TOUT99", "O3": "QSPI0_SLSO3", "O4": "QSPI1_SLSO3", "O7": "CCU60_CC62"}},
    "P11.11": {"table": "2-4", "page": 44, "in": ["GTM_TIM2_IN6_2", "GETH_CRSDVA", "GETH_RXDVA", "GETH_CRSB", "GETH_RCTLA"], "out": {"O1": "GTM_TOUT100", "O3": "QSPI0_SLSO4", "O4": "QSPI1_SLSO4", "O5": "MSC0_EN0", "O6": "ERAY0_TXENB", "O7": "CCU60_CC61"}},
    "P11.12": {"table": "2-4", "page": 44, "in": ["GTM_TIM2_IN7_2", "GETH_REFCLKA", "GETH_TXCLKB", "GETH_RXCLKA"], "out": {"O1": "GTM_TOUT101", "O2": "ASCLIN1_ATX", "O3": "GTM_CLK2", "O4": "ERAY0_TXDB", "O5": "CAN03_TXD", "O6": "CCU_EXTCLK1", "O7": "CCU60_CC60"}},
    "P11.13": {"table": "2-4", "page": 45, "in": ["GTM_TIM2_IN6_7", "GETH_RXERA", "CAN13_RXDD"], "out": {"O1": "GTM_TOUT125"}},
    "P11.14": {"table": "2-4", "page": 45, "in": ["GTM_TIM2_IN7_8", "GETH_CRSDVB", "GETH_RXDVB", "GETH_CRSA"], "out": {"O1": "GTM_TOUT126"}},
    "P11.15": {"table": "2-4", "page": 45, "in": ["GTM_TIM0_IN7_8", "GETH_COLA"], "out": {"O1": "GTM_TOUT127"}},
    "P12.0": {"table": "2-5", "page": 46, "in": ["CAN00_RXDC", "GETH_RXCLKC"], "out": {"O1": "GTM_TOUT128", "O6": "GETH_MDC"}},
    "P12.1": {"table": "2-5", "page": 46, "in": ["GETH_MDIOC"], "out": {"O1": "GTM_TOUT129", "O2": "ASCLIN3_ASLSO", "O5": "CAN00_TXD"}},
    "P13.0": {"table": "2-6", "page": 47, "in": ["GTM_TIM2_IN5_3", "ASCLIN10_ARXC"], "out": {"O1": "GTM_TOUT91", "O2": "ASCLIN10_ATX", "O3": "QSPI2_SCLKN", "O4": "MSC0_EN1", "O5": "MSC0_FCLN", "O7": "CAN10_TXD"}},
    "P13.1": {"table": "2-6", "page": 47, "in": ["GTM_TIM2_IN6_3", "I2C0_SCLB", "CAN10_RXDD", "ASCLIN10_ARXD"], "out": {"O1": "GTM_TOUT92", "O3": "QSPI2_SCLKP", "O5": "MSC0_FCLP", "O6": "I2C0_SCL"}},
    "P13.2": {"table": "2-6", "page": 47, "in": ["GTM_TIM2_IN7_3", "GPT120_CAPINA", "I2C0_SDAB"], "out": {"O1": "GTM_TOUT93", "O2": "ASCLIN10_ASCLK", "O3": "QSPI2_MTSRN", "O4": "MSC0_FCLP", "O5": "MSC0_SON", "O6": "I2C0_SDA"}},
    "P13.3": {"table": "2-6", "page": 48, "in": ["GTM_TIM2_IN0_3"], "out": {"O1": "GTM_TOUT94", "O2": "ASCLIN10_ASLSO", "O3": "QSPI2_MTSRP", "O5": "MSC0_SOP"}},
    "P14.0": {"table": "2-7", "page": 48, "in": ["GTM_TIM1_IN3_5", "GTM_TIM0_IN3_5"], "out": {"O1": "GTM_TOUT80", "O2": "ASCLIN0_ATX", "O3": "ERAY0_TXDA", "O4": "ERAY0_TXDB", "O5": "CAN01_TXD", "O6": "ASCLIN0_ASCLK", "O7": "CCU60_COUT62"}},
    "P14.1": {"table": "2-7", "page": 49, "in": ["GTM_TIM1_IN4_3", "GTM_TIM0_IN4_3", "ERAY0_RXDA3", "ASCLIN0_ARXA", "ERAY0_RXDB3", "CAN01_RXDB", "SCU_E_REQ3_1", "PMS_PINAWKP"], "out": {"O1": "GTM_TOUT81", "O2": "ASCLIN0_ATX", "O7": "CCU60_COUT63"}},
    "P14.2": {"table": "2-7", "page": 49, "in": ["GTM_TIM1_IN5_3", "GTM_TIM0_IN5_3", "PMS_HWCFG2IN"], "out": {"O1": "GTM_TOUT82", "O2": "ASCLIN2_ATX", "O3": "QSPI2_SLSO1", "O6": "ASCLIN2_ASCLK"}},
    "P14.3": {"table": "2-7", "page": 50, "in": ["GTM_TIM1_IN6_3", "GTM_TIM0_IN6_3", "PMS_HWCFG3IN", "ASCLIN2_ARXA", "MSC0_SDI2", "SCU_E_REQ1_0"], "out": {"O1": "GTM_TOUT83", "O2": "ASCLIN2_ATX", "O3": "QSPI2_SLSO3", "O4": "ASCLIN1_ASLSO", "O5": "ASCLIN3_ASLSO"}},
    "P14.4": {"table": "2-7", "page": 50, "in": ["GTM_TIM1_IN7_2", "GTM_TIM0_IN7_2", "PMS_HWCFG6IN", "GTM_DTMT0_0"], "out": {"O1": "GTM_TOUT84", "O6": "GETH_PPS"}},
    "P14.5": {"table": "2-7", "page": 51, "in": ["GTM_TIM1_IN0_4", "GTM_TIM0_IN0_4", "PMS_HWCFG1IN", "GTM_DTMA2_0"], "out": {"O1": "GTM_TOUT85", "O6": "ERAY0_TXDB"}},
    "P14.6": {"table": "2-7", "page": 51, "in": ["GTM_TIM1_IN1_4", "GTM_TIM0_IN1_4"], "out": {"O1": "GTM_TOUT86", "O3": "QSPI2_SLSO2", "O4": "CAN13_TXD", "O6": "ERAY0_TXENB"}},
    "P14.7": {"table": "2-7", "page": 52, "in": ["GTM_TIM1_IN0_5", "GTM_TIM0_IN0_5", "ERAY0_RXDB0", "CAN10_RXDB", "CAN13_RXDA", "ASCLIN9_ARXC"], "out": {"O1": "GTM_TOUT87", "O2": "ASCLIN0_ARTS", "O3": "QSPI2_SLSO4", "O4": "ASCLIN9_ATX"}},
    "P14.8": {"table": "2-7", "page": 52, "in": ["GTM_TIM2_IN2_3", "ERAY0_RXDA0", "CAN02_RXDD", "ASCLIN1_ARXD"], "out": {"O1": "GTM_TOUT88", "O2": "ASCLIN5_ASLSO", "O3": "ASCLIN7_ASLSO"}},
    "P14.9": {"table": "2-7", "page": 53, "in": ["GTM_TIM2_IN3_3", "ASCLIN0_ACTSA", "QSPI2_MRSTFN", "ASCLIN9_ARXD"], "out": {"O1": "GTM_TOUT89", "O3": "MSC0_EN1", "O4": "CAN10_TXD", "O5": "ERAY0_TXENB", "O6": "ERAY0_TXENA"}},
    "P14.10": {"table": "2-7", "page": 53, "in": ["GTM_TIM2_IN4_3", "QSPI2_MRSTFP"], "out": {"O1": "GTM_TOUT90", "O3": "MSC0_EN0", "O4": "ASCLIN1_ATX", "O5": "CAN02_TXD", "O6": "ERAY0_TXDA"}},
    "P15.0": {"table": "2-8", "page": 54, "in": ["GTM_TIM2_IN3_4"], "out": {"O1": "GTM_TOUT71", "O2": "ASCLIN1_ATX", "O3": "QSPI0_SLSO13", "O5": "CAN02_TXD", "O6": "ASCLIN1_ASCLK"}},
    "P15.1": {"table": "2-8", "page": 54, "in": ["GTM_TIM2_IN4_4", "CAN02_RXDA", "ASCLIN1_ARXA", "QSPI2_SLSIB", "SCU_E_REQ7_2"], "out": {"O1": "GTM_TOUT72", "O2": "ASCLIN1_ATX", "O3": "QSPI2_SLSO5"}},
    "P15.2": {"table": "2-8", "page": 55, "in": ["GTM_TIM2_IN5_4", "QSPI2_SLSIA", "QSPI2_MRSTE"], "out": {"O1": "GTM_TOUT73", "O2": "ASCLIN0_ATX", "O3": "QSPI2_SLSO0", "O5": "CAN01_TXD", "O6": "ASCLIN0_ASCLK"}},
    "P15.3": {"table": "2-8", "page": 55, "in": ["GTM_TIM2_IN6_4", "CAN01_RXDA", "ASCLIN0_ARXB", "QSPI2_SCLKA"], "out": {"O1": "GTM_TOUT74", "O2": "ASCLIN0_ATX", "O3": "QSPI2_SCLK", "O5": "MSC0_EN1"}},
    "P15.4": {"table": "2-8", "page": 56, "in": ["GTM_TIM2_IN7_4", "I2C0_SCLC", "QSPI2_MRSTA", "SCU_E_REQ0_0"], "out": {"O1": "GTM_TOUT75", "O2": "ASCLIN1_ATX", "O3": "QSPI2_MRST", "O6": "I2C0_SCL", "O7": "CCU60_CC62"}},
    "P15.5": {"table": "2-8", "page": 57, "in": ["GTM_TIM2_IN0_4", "ASCLIN1_ARXB", "I2C0_SDAC", "QSPI2_MTSRA", "SCU_E_REQ4_3"], "out": {"O1": "GTM_TOUT76", "O2": "ASCLIN1_ATX", "O3": "QSPI2_MTSR", "O5": "MSC0_EN0", "O6": "I2C0_SDA", "O7": "CCU60_CC61"}},
    "P15.6": {"table": "2-8", "page": 57, "in": ["GTM_TIM2_IN2_14", "GTM_TIM1_IN0_6", "GTM_TIM0_IN0_6", "QSPI2_MTSRB"], "out": {"O1": "GTM_TOUT77", "O2": "ASCLIN3_ATX", "O3": "QSPI2_MTSR", "O5": "QSPI2_SCLK", "O6": "ASCLIN3_ASCLK", "O7": "CCU60_CC60"}},
    "P15.7": {"table": "2-8", "page": 58, "in": ["GTM_TIM1_IN1_5", "GTM_TIM0_IN1_5", "ASCLIN3_ARXA", "QSPI2_MRSTB"], "out": {"O1": "GTM_TOUT78", "O2": "ASCLIN3_ATX", "O3": "QSPI2_MRST", "O7": "CCU60_COUT60"}},
    "P15.8": {"table": "2-8", "page": 58, "in": ["GTM_TIM1_IN2_5", "GTM_TIM0_IN2_5", "QSPI2_SCLKB", "SCU_E_REQ5_0"], "out": {"O1": "GTM_TOUT79", "O3": "QSPI2_SCLK", "O6": "ASCLIN3_ASCLK", "O7": "CCU60_COUT61"}},
    "P20.0": {"table": "2-9", "page": 59, "in": ["GTM_TIM1_IN6_7", "GTM_TIM1_IN4_9", "GTM_TIM0_IN6_7", "CAN03_RXDC", "CCU_PAD_SYSCLK", "CBS_TGI0", "SCU_E_REQ6_0", "GPT120_T6EUDA"], "out": {"O1": "GTM_TOUT59", "O2": "ASCLIN3_ATX", "O3": "ASCLIN3_ASCLK", "O5": "HSCT0_SYSCLK_OUT"}},
    "P20.1": {"table": "2-9", "page": 59, "in": ["GTM_TIM2_IN3_5", "CBS_TGI1", "GTM_DTMA1_1"], "out": {"O1": "GTM_TOUT60"}},
    "P20.2": {"table": "2-9", "page": 59, "in": [], "out": {}},
    "P20.3": {"table": "2-9", "page": 60, "in": ["GTM_TIM2_IN4_5", "ASCLIN3_ARXC", "GPT120_T6INA"], "out": {"O1": "GTM_TOUT61", "O2": "ASCLIN3_ATX", "O3": "QSPI0_SLSO9", "O4": "QSPI2_SLSO9", "O5": "CAN03_TXD"}},
    "P20.6": {"table": "2-9", "page": 60, "in": ["GTM_TIM2_IN6_5", "CAN12_RXDA", "ASCLIN9_ARXE"], "out": {"O1": "GTM_TOUT62", "O2": "ASCLIN1_ARTS", "O3": "QSPI0_SLSO8", "O4": "QSPI2_SLSO8"}},
    "P20.7": {"table": "2-9", "page": 61, "in": ["GTM_TIM2_IN7_5", "GTM_TIM1_IN5_8", "CAN00_RXDB", "ASCLIN1_ACTSA", "ASCLIN9_ARXF"], "out": {"O1": "GTM_TOUT63", "O2": "ASCLIN9_ATX", "O5": "CAN12_TXD", "O7": "CCU61_COUT63"}},
    "P20.8": {"table": "2-9", "page": 61, "in": ["GTM_TIM1_IN7_3", "GTM_TIM0_IN7_3"], "out": {"O1": "GTM_TOUT64", "O2": "ASCLIN1_ASLSO", "O3": "QSPI0_SLSO0", "O4": "QSPI1_SLSO0", "O5": "CAN00_TXD", "O7": "CCU61_CC60"}},
    "P20.9": {"table": "2-9", "page": 62, "in": ["GTM_TIM2_IN5_5", "CAN03_RXDE", "ASCLIN1_ARXC", "QSPI0_SLSIB", "SCU_E_REQ7_0"], "out": {"O1": "GTM_TOUT65", "O3": "QSPI0_SLSO1", "O4": "QSPI1_SLSO1", "O7": "CCU61_CC61"}},
    "P20.10": {"table": "2-9", "page": 62, "in": ["GTM_TIM2_IN6_6"], "out": {"O1": "GTM_TOUT66", "O2": "ASCLIN1_ATX", "O3": "QSPI0_SLSO6", "O4": "QSPI2_SLSO7", "O5": "CAN03_TXD", "O6": "ASCLIN1_ASCLK", "O7": "CCU61_CC62"}},
    "P20.11": {"table": "2-9", "page": 63, "in": ["GTM_TIM2_IN7_6", "QSPI0_SCLKA"], "out": {"O1": "GTM_TOUT67", "O3": "QSPI0_SCLK", "O7": "CCU61_COUT60"}},
    "P20.12": {"table": "2-9", "page": 63, "in": ["GTM_TIM2_IN0_5", "QSPI0_MRSTA"], "out": {"O1": "GTM_TOUT68", "O3": "QSPI0_MRST", "O4": "QSPI0_MTSR", "O7": "CCU61_COUT61"}},
    "P20.13": {"table": "2-9", "page": 64, "in": ["GTM_TIM2_IN1_4", "QSPI0_SLSIA"], "out": {"O1": "GTM_TOUT69", "O3": "QSPI0_SLSO2", "O4": "QSPI1_SLSO2", "O5": "QSPI0_SCLK", "O7": "CCU61_COUT62"}},
    "P20.14": {"table": "2-9", "page": 64, "in": ["GTM_TIM2_IN2_4", "QSPI0_MTSRA", "DMU_FDEST"], "out": {"O1": "GTM_TOUT70", "O3": "QSPI0_MTSR"}},
    "P21.0": {"table": "2-10", "page": 65, "in": ["GTM_TIM2_IN4_6", "ASCLIN11_ARXC"], "out": {"O1": "GTM_TOUT51", "O2": "ASCLIN11_ATX"}},
    "P21.1": {"table": "2-10", "page": 65, "in": ["GTM_TIM2_IN5_6", "ASCLIN11_ARXD"], "out": {"O1": "GTM_TOUT52"}},
    "P21.2": {"table": "2-10", "page": 66, "in": ["GTM_TIM1_IN0_7", "GTM_TIM0_IN0_7", "QSPI2_MRSTCN", "SCU_EMGSTOP_POR", "T_B", "ASCLIN3_ARXGN", "HSCT0_RXDN", "ASCLIN11_ARXE", "GTM_DTMA1_0"], "out": {"O1": "GTM_TOUT53", "O2": "ASCLIN3_ASLSO", "O5": "GETH_MDC"}},
    "P21.3": {"table": "2-10", "page": 66, "in": ["GTM_TIM1_IN1_6", "GTM_TIM0_IN1_6", "QSPI2_MRSTCP", "ASCLIN3_ARXGP", "GETH_MDIOD", "HSCT0_RXDP"], "out": {"O1": "GTM_TOUT54", "O2": "ASCLIN11_ASCLK"}},
    "P21.4": {"table": "2-10", "page": 67, "in": ["GTM_TIM1_IN2_6", "GTM_TIM0_IN2_6"], "out": {"O1": "GTM_TOUT55", "O2": "ASCLIN11_ASLSO"}},
    "P21.5": {"table": "2-10", "page": 67, "in": ["GTM_TIM1_IN3_6", "GTM_TIM0_IN3_6", "ASCLIN11_ARXF"], "out": {"O1": "GTM_TOUT56", "O2": "ASCLIN3_ASCLK", "O3": "ASCLIN11_ATX"}},
    "P22.0": {"table": "2-11", "page": 70, "in": ["GTM_TIM1_IN1_7", "GTM_TIM0_IN1_7", "ASCLIN6_ARXE", "QSPI3_MTSRD"], "out": {"O1": "GTM_TOUT47", "O2": "ASCLIN3_ATX", "O3": "QSPI3_MTSR", "O7": "ASCLIN6_ATX"}},
    "P22.1": {"table": "2-11", "page": 70, "in": ["GTM_TIM1_IN0_8", "GTM_TIM0_IN0_8", "ASCLIN7_ARXE", "QSPI3_MRSTD"], "out": {"O1": "GTM_TOUT48", "O2": "ASCLIN3_ATX", "O3": "QSPI3_MRST", "O7": "ASCLIN7_ATX"}},
    "P22.2": {"table": "2-11", "page": 71, "in": ["GTM_TIM1_IN3_7", "GTM_TIM0_IN3_7"], "out": {"O1": "GTM_TOUT49", "O2": "ASCLIN5_ATX", "O3": "QSPI3_SLSO12"}},
    "P22.3": {"table": "2-11", "page": 71, "in": ["GTM_TIM1_IN4_4", "GTM_TIM0_IN4_4", "ASCLIN5_ARXC", "QSPI3_SCLKD"], "out": {"O1": "GTM_TOUT50", "O3": "QSPI3_SCLK"}},
    "P23.0": {"table": "2-12", "page": 72, "in": ["GTM_TIM1_IN5_4", "GTM_TIM0_IN5_4", "CAN10_RXDC"], "out": {"O1": "GTM_TOUT41"}},
    "P23.1": {"table": "2-12", "page": 72, "in": ["GTM_TIM1_IN6_4", "GTM_TIM0_IN6_4", "ASCLIN6_ARXF"], "out": {"O1": "GTM_TOUT42", "O2": "ASCLIN1_ARTS", "O4": "GTM_CLK0", "O5": "CAN10_TXD", "O6": "CCU_EXTCLK0", "O7": "ASCLIN6_ASCLK"}},
    "P23.2": {"table": "2-12", "page": 72, "in": ["GTM_TIM1_IN6_5", "GTM_TIM0_IN6_5", "ASCLIN7_ARXC"], "out": {"O1": "GTM_TOUT43", "O5": "CAN12_TXD"}},
    "P23.3": {"table": "2-12", "page": 73, "in": ["GTM_TIM1_IN7_4", "GTM_TIM0_IN7_4", "ASCLIN6_ARXA", "CAN12_RXDC"], "out": {"O1": "GTM_TOUT44", "O2": "ASCLIN7_ATX"}},
    "P23.4": {"table": "2-12", "page": 73, "in": ["GTM_TIM1_IN7_5", "GTM_TIM0_IN7_5"], "out": {"O1": "GTM_TOUT45", "O2": "ASCLIN6_ASLSO"}},
    "P23.5": {"table": "2-12", "page": 73, "in": ["GTM_TIM1_IN2_7", "GTM_TIM0_IN2_7"], "out": {"O1": "GTM_TOUT46", "O2": "ASCLIN6_ATX"}},
    "P32.0": {"table": "2-13", "page": 74, "in": ["GTM_TIM2_IN2_5"], "out": {"O1": "GTM_TOUT36"}},
    "P32.1": {"table": "2-13", "page": 74, "in": [], "out": {"O1": "GTM_TOUT37"}},
    "P32.2": {"table": "2-13", "page": 74, "in": ["GTM_TIM1_IN3_8", "GTM_TIM0_IN3_8", "CAN03_RXDB", "ASCLIN3_ARXD"], "out": {"O1": "GTM_TOUT38", "O2": "ASCLIN3_ATX", "O6": "PMS_DCDCSYNCO"}},
    "P32.3": {"table": "2-13", "page": 75, "in": ["GTM_TIM1_IN4_5", "GTM_TIM0_IN4_5"], "out": {"O1": "GTM_TOUT39", "O2": "ASCLIN3_ATX", "O4": "ASCLIN3_ASCLK", "O5": "CAN03_TXD"}},
    "P32.4": {"table": "2-13", "page": 75, "in": ["GTM_TIM1_IN5_5", "GTM_TIM0_IN5_5", "ASCLIN1_ACTSB"], "out": {"O1": "GTM_TOUT40", "O4": "GTM_CLK1", "O6": "CCU_EXTCLK1", "O7": "CCU60_COUT63"}},
    "P33.0": {"table": "2-14", "page": 76, "in": ["GTM_TIM1_IN4_6", "GTM_TIM0_IN4_6", "EDSADC_ITR0E", "GTM_DTMT1_2"], "out": {"O1": "GTM_TOUT22", "O2": "ASCLIN5_ATX"}},
    "P33.1": {"table": "2-14", "page": 76, "in": ["GTM_TIM1_IN5_6", "GTM_TIM0_IN5_6", "EDSADC_ITR1E", "PSI5_RX0C", "EDSADC_DSCIN2B", "SENT_SENT9C", "ASCLIN8_ARXC"], "out": {"O1": "GTM_TOUT23", "O2": "ASCLIN3_ASLSO", "O3": "QSPI2_SCLK", "O4": "EDSADC_DSCOUT2", "O5": "EVADC_EMUX02"}},
    "P33.2": {"table": "2-14", "page": 77, "in": ["GTM_TIM1_IN6_6", "GTM_TIM0_IN6_6", "EDSADC_ITR2E", "SENT_SENT8C", "EDSADC_DSDIN2B"], "out": {"O1": "GTM_TOUT24", "O2": "ASCLIN3_ASCLK", "O3": "QSPI2_SLSO10", "O4": "PSI5_TX0", "O5": "EVADC_EMUX01"}},
    "P33.3": {"table": "2-14", "page": 77, "in": ["GTM_TIM1_IN7_6", "GTM_TIM0_IN7_6", "PSI5_RX1C", "SENT_SENT7C", "EDSADC_DSCIN1B"], "out": {"O1": "GTM_TOUT25", "O2": "ASCLIN5_ASCLK", "O4": "EDSADC_DSCOUT1", "O5": "EVADC_EMUX00"}},
    "P33.4": {"table": "2-14", "page": 78, "in": ["GTM_TIM1_IN0_10", "GTM_TIM0_IN0_10", "EDSADC_ITR0F", "SENT_SENT6C", "EDSADC_DSDIN1B", "CCU61_CTRAPC", "ASCLIN5_ARXB"], "out": {"O1": "GTM_TOUT26", "O2": "ASCLIN2_ARTS", "O3": "QSPI2_SLSO12", "O4": "PSI5_TX1", "O5": "EVADC_EMUX12", "O6": "EVADC_FC0BFLOUT", "O7": "CAN13_TXD"}},
    "P33.5": {"table": "2-14", "page": 79, "in": ["GTM_TIM1_IN1_8", "GTM_TIM0_IN1_8", "EDSADC_DSCIN0B", "EDSADC_ITR1F", "GPT120_T4EUDB", "PSI5S_RXC", "ASCLIN2_ACTSB", "CCU61_CCPOS2C", "SENT_SENT5C", "CAN13_RXDB"], "out": {"O1": "GTM_TOUT27", "O2": "QSPI0_SLSO7", "O3": "QSPI1_SLSO7", "O4": "EDSADC_DSCOUT0", "O5": "EVADC_EMUX11", "O7": "ASCLIN5_ASLSO"}},
    "P33.6": {"table": "2-14", "page": 80, "in": ["GTM_TIM1_IN2_9", "GTM_TIM0_IN2_9", "EDSADC_ITR2F", "GPT120_T2EUDB", "SENT_SENT4C", "CCU61_CCPOS1C", "EDSADC_DSDIN0B", "ASCLIN8_ARXD"], "out": {"O1": "GTM_TOUT28", "O2": "ASCLIN2_ASLSO", "O3": "QSPI2_SLSO11", "O5": "EVADC_EMUX10", "O6": "EVADC_FC1BFLOUT", "O7": "PSI5S_TX"}},
    "P33.7": {"table": "2-14", "page": 81, "in": ["GTM_TIM1_IN3_9", "GTM_TIM0_IN3_9", "CAN00_RXDE", "GPT120_T2INB", "CCU61_CCPOS0C", "SCU_E_REQ4_0"], "out": {"O1": "GTM_TOUT29", "O2": "ASCLIN2_ASCLK", "O4": "ASCLIN8_ATX"}},
    "P33.8": {"table": "2-14", "page": 82, "in": ["GTM_TIM1_IN4_7", "GTM_TIM0_IN4_7", "ASCLIN2_ARXE", "SCU_EMGSTOP_POR", "T_A"], "out": {"O1": "GTM_TOUT30", "O2": "ASCLIN2_ATX", "O5": "CAN00_TXD", "O7": "CCU61_COUT62"}},
    "P33.9": {"table": "2-14", "page": 83, "in": ["GTM_TIM1_IN1_9", "GTM_TIM0_IN1_9"], "out": {"O1": "GTM_TOUT31", "O2": "ASCLIN2_ATX", "O4": "ASCLIN2_ASCLK", "O5": "CAN01_TXD", "O6": "ASCLIN0_ATX", "O7": "CCU61_CC62"}},
    "P33.10": {"table": "2-14", "page": 84, "in": ["GTM_TIM1_IN0_9", "GTM_TIM0_IN0_9", "CAN01_RXDD", "ASCLIN0_ARXD"], "out": {"O1": "GTM_TOUT32", "O2": "QSPI1_SLSO6", "O4": "ASCLIN1_ASLSO", "O5": "PSI5S_CLK", "O7": "CCU61_COUT61"}},
    "P33.11": {"table": "2-14", "page": 84, "in": ["GTM_TIM1_IN2_8", "GTM_TIM0_IN2_8"], "out": {"O1": "GTM_TOUT33", "O2": "ASCLIN1_ASCLK", "O6": "EDSADC_CGPWMN", "O7": "CCU61_CC61"}},
    "P33.12": {"table": "2-14", "page": 85, "in": ["GTM_TIM2_IN0_6", "CAN00_RXDD", "PMS_PINBWKP"], "out": {"O1": "GTM_TOUT34", "O2": "ASCLIN1_ATX", "O4": "ASCLIN1_ASCLK", "O6": "EDSADC_CGPWMP", "O7": "CCU61_COUT60"}},
    "P33.13": {"table": "2-14", "page": 85, "in": ["GTM_TIM2_IN1_5", "ASCLIN1_ARXF", "EDSADC_SGNB"], "out": {"O1": "GTM_TOUT35", "O2": "ASCLIN1_ATX", "O4": "QSPI2_SLSO6", "O5": "CAN00_TXD", "O7": "CCU61_CC60"}}
  }
}
```

`tools/build.py` (2 edits):

```python id=t1-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND

# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (0, "Datasheet", "test_datasheet.py"), (7, "Gen", "test_gen.py")]


=======

# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (0, "Pintable", "test_pintable.py"), (0, "Datasheet", "test_datasheet.py"),
            (7, "Gen", "test_gen.py")]


>>>>>>> REPLACE
```

```python id=t1-tools-build-py-2 replace=tools/build.py
<<<<<<< FIND
    if g.returncode != 0 and failed == 0:
        failed = max(1, n)
    print("Step %d · %s: %d/%d passed" % (step, name, n - failed, n))
    if g.returncode != 0:
        print(g.stderr)
=======
    if g.returncode != 0 and failed == 0:
        failed = max(1, n)
    m = re.search(r"skipped=(\d+)", g.stderr)
    skipped = " (%s skipped: see python tests/%s)" % (m.group(1), script) if m else ""
    print("Step %d · %s: %d/%d passed%s" % (step, name, n - failed, n, skipped))
    if g.returncode != 0:
        print(g.stderr)
>>>>>>> REPLACE
```

`tools/pintable.py`:

```python id=t1-tools-pintable-py create=tools/pintable.py
#!/usr/bin/env python3
"""pintable.py - the pin tables of the real MCUs (devices/mcu/pins/<chip>.json) and their check.

    python tools/pintable.py make tc36x      rebuild devices/mcu/pins/tc36x.json from the data sheet PDF
    python tools/pintable.py check tc36x     compare the file with the data sheet PDF

A pin table holds what the data sheet's pin definition tables say about each port pin of one package:
the input functions and the output function behind each ALT number (On = ALTn). The PDF lives outside
the lab (../../datasheet/Microcontroller from the lab folder, or the folder in the environment variable
MCAL_LAB_DATASHEETS; see "pdf" in the file); reading it needs pdftotext (poppler or xpdf). The lab only reads the JSON file; the PDF is needed to make or check it.

The text pdftotext -layout makes of these tables has its columns interleaved, and the On column is not
always on the same line as its function. A pin's block is read by position instead: the symbols after
the pin's second mention (its O0 row), IOM_* lines skipped, are its O1..O7 functions in order ("--" for
none; a dash in UTF-8 text). Standard library only.
"""
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PINS_DIR = os.path.join(ROOT, "devices", "mcu", "pins")
PDF_DIR = os.environ.get("MCAL_LAB_DATASHEETS") or os.path.normpath(os.path.join(ROOT, "..", "..", "datasheet", "Microcontroller"))

# what each chip's file is made from: the PDF, its title, the package and its port tables
SOURCES = {
    "tc36x": {"pdf": "infineon-sak-tc36xdp-datasheet-en.pdf", "doc": "TC36x AA-Step Data Sheet V1.1, 2021-03",
              "package": "LFBGA-292", "tables": ["2-%d" % n for n in range(1, 15)]},
}

_SYM = re.compile(r"^(--|\u2014|\u2013|P\d\d\.\d{1,2}|[A-Z][A-Z0-9]*_[A-Z0-9_]+)$")
_NONE = ("--", "\u2014", "\u2013")   # an On row with no function: "--" or a dash, by the text encoding
_PIN = re.compile(r"^P\d\d\.\d{1,2}$")
_BALL = re.compile(r"^[A-Z]{1,2}\d{1,2}$")
_TABLE = re.compile(r"^\s*Table (\d+-\d+) Port (\d+) Functions")
_PAGE = re.compile(r"^Data Sheet\s+(\d+)\s")

_cache = {}


class PinTableError(Exception):
    """A pin table file is missing or unreadable."""


# ----------------------------------------------------------------------------- the lab's view
def load(chip):
    """The pin table of chip ('tc36x') as a dict; raises PinTableError."""
    if chip not in _cache:
        path = os.path.join(PINS_DIR, chip + ".json")
        try:
            with open(path, encoding="utf-8") as f:
                _cache[chip] = json.load(f)
        except (OSError, ValueError) as e:
            raise PinTableError("devices/mcu/pins/%s.json: %s" % (chip, e))
    return _cache[chip]


def chips():
    return sorted(f[:-5] for f in os.listdir(PINS_DIR) if f.endswith(".json"))


def row(chip, pin):
    """The table row of pin 'P20.8' (a dict with table, page, in, out), None if the package has no such pin."""
    return load(chip)["pins"].get(pin)


def alts(chip, pin):
    """{n: output function} of the pin's ALT numbers 1..7 that have one."""
    r = row(chip, pin)
    return {int(k[1:]): v for k, v in r["out"].items()} if r else {}


def alt_of(chip, pin, signal):
    """The ALT number that connects the pin to output function signal ('QSPI0_SCLK'), None if none does."""
    for n, s in alts(chip, pin).items():
        if s == signal:
            return n
    return None


def input_letter(chip, pin, signal):
    """The letter of input signal ('QSPI0_MRST') on pin: 'A' for QSPI0_MRSTA; None if the pin has no such input."""
    r = row(chip, pin)
    for s in (r["in"] if r else []):
        if s.startswith(signal) and re.fullmatch(r"[A-Z]", s[len(signal):]):
            return s[len(signal):]
    return None


def cite(chip, pin):
    """'TC36x Table 2-9, page 61' for the pin's row."""
    t, r = load(chip), row(chip, pin)
    return "%s Table %s, page %d" % (t["doc"].split()[0], r["table"], r["page"])


# ----------------------------------------------------------------------------- the data sheet text
def blocks(text):
    """{table: {pin: ([(symbol, line), ...], page)}} from pdftotext -layout output, in text order."""
    out, table, cur, pending = {}, None, None, []
    for line in text.splitlines():
        m = _PAGE.match(line)
        if m:
            for entry in pending:          # the footer closes the page the block started on
                entry[1] = int(m.group(1))
            pending = []
            continue
        m = _TABLE.match(line)
        if m:
            if m.group(1) != table:
                table, cur = m.group(1), None
                out.setdefault(table, {})
            continue
        if table is None:
            continue
        toks = line.split()
        if not toks:
            continue
        i = 1 if _BALL.match(toks[0]) and len(toks) > 1 else 0
        if not _SYM.match(toks[i]):
            continue
        if i == 1 and _PIN.match(toks[i]):
            cur = [[], None]
            out[table][toks[i]] = cur
            pending.append(cur)
            continue
        if cur is not None:
            cur[0].append(toks[i])
    return out


def decode(symbols, pin):
    """(inputs, {'On': function}) of one block: inputs before the pin's O0 row, then O1..O7 by position."""
    ins, outs, k = [], {}, None
    for s in symbols:
        if s.startswith("IOM_"):
            continue
        if k is None:
            if s == pin:
                k = 0
            else:
                ins.append(s)
            continue
        k += 1
        if k > 7:
            break
        if s not in _NONE:
            outs["O%d" % k] = s
    return ins, outs


def from_text(chip, text):
    """The pin table dict of chip from the data sheet text."""
    src = SOURCES[chip]
    b = blocks(text)
    pins, ports = {}, {}
    for t in src["tables"]:
        for pin, (symbols, page) in b.get(t, {}).items():
            ins, outs = decode(symbols, pin)
            pins[pin] = {"table": t, "page": page, "in": ins, "out": outs}
            port, idx = pin[:3], int(pin.split(".")[1])
            ports.setdefault(port, []).append(idx)
    order = lambda p: (int(p[1:3]), int(p.split(".")[1]))
    return {"chip": chip, "doc": src["doc"], "pdf": src["pdf"], "package": src["package"],
            "ports": {p: sorted(v) for p, v in sorted(ports.items())},
            "pins": {p: pins[p] for p in sorted(pins, key=order)}}


def datasheet_text(chip):
    """pdftotext -layout of the chip's PDF; None when the PDF or pdftotext is not there."""
    pdf = os.path.join(PDF_DIR, SOURCES[chip]["pdf"])
    exe = shutil.which("pdftotext")
    if exe is None or not os.path.isfile(pdf):
        return None
    r = subprocess.run([exe, "-layout", "-enc", "UTF-8", pdf, "-"], capture_output=True)
    return r.stdout.decode("utf-8", "replace") if r.returncode == 0 else None


def differences(chip, text):
    """Where devices/mcu/pins/<chip>.json and the data sheet text disagree: a list of lines, empty if none."""
    want, have = from_text(chip, text), load(chip)
    out = []
    for key in ("doc", "pdf", "package", "ports"):
        if want[key] != have.get(key):
            out.append("%s: the file has %r, the data sheet %r" % (key, have.get(key), want[key]))
    for pin in sorted(set(want["pins"]) | set(have["pins"])):
        w, h = want["pins"].get(pin), have["pins"].get(pin)
        if w != h:
            out.append("%s: the file has %s, the data sheet %s" % (pin, json.dumps(h), json.dumps(w)))
    return out


def dump(table):
    """The JSON text of a pin table: one pin per line."""
    head = {k: table[k] for k in ("chip", "doc", "pdf", "package")}
    lines = ["{"] + ["  %s: %s," % (json.dumps(k), json.dumps(v)) for k, v in head.items()]
    lines.append('  "ports": {')
    lines += ["    %s: %s%s" % (json.dumps(p), json.dumps(v), "," if i < len(table["ports"]) - 1 else "")
              for i, (p, v) in enumerate(table["ports"].items())]
    lines.append("  },")
    lines.append('  "pins": {')
    lines += ["    %s: %s%s" % (json.dumps(p), json.dumps(v), "," if i < len(table["pins"]) - 1 else "")
              for i, (p, v) in enumerate(table["pins"].items())]
    lines.append("  }")
    return "\n".join(lines + ["}"]) + "\n"


def main(argv):
    if len(argv) != 2 or argv[0] not in ("make", "check") or argv[1] not in SOURCES:
        print(__doc__.strip())
        return 2
    cmd, chip = argv
    text = datasheet_text(chip)
    if text is None:
        print("ERROR needs pdftotext and %s" % os.path.join(PDF_DIR, SOURCES[chip]["pdf"]))
        return 1
    if cmd == "make":
        path = os.path.join(PINS_DIR, chip + ".json")
        os.makedirs(PINS_DIR, exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(dump(from_text(chip, text)))
        print("wrote devices/mcu/pins/%s.json" % chip)
        return 0
    diff = differences(chip, text)
    for d in diff:
        print("DIFF " + d)
    print("%s: %s" % (chip, "differs from the data sheet" if diff else "matches the data sheet"))
    return 1 if diff else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t1-devices-mcu-pins-tc36x-json t1-tools-build-py-1 t1-tools-build-py-2 t1-tools-pintable-py
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_pintable.py`
Expected:

```text
Ran 9 tests in …s
OK
```

Run: `python tools/pintable.py check tc36x`
Expected:

```text
tc36x: matches the data sheet
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 406/406 passed` and `RESULT (spc58, reference): 407/407 passed`.

- [ ] **Step 5: Commit**

```bash
git add devices/mcu/pins/tc36x.json tests/test_pintable.py tools/build.py tools/pintable.py
git commit -m "feat(mcal-lab): TC36x pin table from the data sheet" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: aurix-1 on real TC36x QSPI0 pins (variant format 2)

**Files:**
- Modify: `devices/mcu/aurix-1.json` (rewritten), `tools/variants.py`, `tools/datasheet.py`, `tests/config/aurix/Mcal.arxml`
- Test: `tests/test_variants.py`, `tests/test_datasheet.py`

**Interfaces:**
- Consumes: Task 1's `pintable` (`load`, `alt_of`, `input_letter`, `cite`, `alts`).
- Produces: in `variants`: `QSPI_MODULES = ["QSPI0"]`, `CTRL_CFG = ["LOW", "HIGH", "OPEN"]`, `SENSOR_KINDS = ["switch"]`, `L9966_IO_MAX = 12`; `check_mcu` hands a variant with `chip` to `check_board_mcu`; `slso_of(chip, pin, module) -> int | None`; `expand(d)` adds `spiUnit`, `pins` (`sclk`, `mosi`, `cs0`, `cs1` with `alt`; `miso` with `select`) and `board.sbcCs` / `board.eepromCs`; `load("mcu", "aurix-1")` returns the expanded variant. A format-2 board: `board.qspi`, `sclk`, `mtsr`, `mrst`, `cs` {`tcan`, `l9966Pair`, `l9966C`}, `pins` {`l9966Rst` [3], `l9966Sync`, `l9966Int` [3]}, `l9966` [3 × {`ctrlCfg`}], `sensors` [{`chip`, `io`, `kind`, `to`, `name`, `closed`}], `misoPull`. In `datasheet`: `L9966_NAMES = "ABC"`, `side_nets(vs)`, `chip_board(vs)` (Board §4 Other chips), `chip_mcu(vs)` (the MCU page of a real chip).

`aurix-1` keeps its name, its flavour, its 100 MHz module clock and its FIFO depth; its pins move to the TC36x's QSPI0 (SCLK P20.11, MTSR P20.14, MRST P20.12 input A, SLSO0 P20.8 for the LSBC/TCAN line, SLSO1 P20.9 for the LEE25/L9966-pair line, SLSO2 P20.13 for L9966 C). The fixture configuration follows, so the reference build stays green.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py` (6 edits):

```python id=t2-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P15.3, P15.5, P15.7, CS0 P15.2, CS1 P15.1, ALT3, MRIS 1, pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 243u, 245u, 247u, { 242u, 241u }, 3u, 3u, { 3u, 3u }, 1u, VMCU_PULL_UP, 100000000u, 4u },", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
=======
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P20.11, P20.14, P20.12, CS0 P20.8, CS1 P20.9, ALT3 (TC36x pin table), MRIS 0 (MRSTA), pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 331u, 334u, 332u, { 328u, 329u }, 3u, 3u, { 3u, 3u }, 0u, VMCU_PULL_UP, 100000000u, 4u },", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND

    def test_pin_that_does_not_exist(self):
        self.expect("mcu", "aurix-1", lambda d: d["pins"]["sclk"].update(pin="P16.3"), "pins.sclk.pin: 'P16.3' is not a pin of this aurix")

    def test_alternate_function_the_pin_does_not_have(self):
=======

    def test_pin_that_does_not_exist(self):
        self.expect("mcu", "aurix-2", lambda d: d["pins"]["sclk"].update(pin="P16.3"), "pins.sclk.pin: 'P16.3' is not a pin of this aurix")

    def test_alternate_function_the_pin_does_not_have(self):
>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-3 replace=tests/test_variants.py
<<<<<<< FIND

    def test_pin_used_twice(self):
        self.expect("mcu", "aurix-1", lambda d: d["pins"]["cs1"].update(pin="P15.2"), "pins.cs1.pin: P15.2 is already used by cs0")

    def test_both_chips_on_one_chip_select(self):
=======

    def test_pin_used_twice(self):
        self.expect("mcu", "aurix-2", lambda d: d["pins"]["cs1"].update(pin="P22.2"), "pins.cs1.pin: P22.2 is already used by cs0")

    def test_both_chips_on_one_chip_select(self):
>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-4 replace=tests/test_variants.py
<<<<<<< FIND


class SpiWiring(unittest.TestCase):
    def test_fixture_fits_the_default_set(self):
=======


class BoardVariants(unittest.TestCase):
    """Format 2: an MCU variant with a chip, whose pins come from the chip's pin table."""

    def expect(self, change, message):
        with Broken("mcu", "aurix-1", lambda d: change(d["board"])):
            with self.assertRaises(variants.VariantError) as e:
                variants.load("mcu", "aurix-1")
        self.assertIn("devices/mcu/aurix-1.json: " + message, str(e.exception))

    def test_load_adds_the_format_1_keys(self):
        m = variants.load("mcu", "aurix-1")
        self.assertEqual(m["spiUnit"], "QSPI0")
        self.assertEqual(m["pins"], {"sclk": {"pin": "P20.11", "alt": 3}, "mosi": {"pin": "P20.14", "alt": 3},
                                     "miso": {"pin": "P20.12", "select": 0}, "cs0": {"pin": "P20.8", "alt": 3},
                                     "cs1": {"pin": "P20.9", "alt": 3}})
        self.assertEqual((m["board"]["sbcCs"], m["board"]["eepromCs"]), (0, 1))

    def test_pin_without_the_function(self):
        self.expect(lambda b: b.update(sclk="P20.14"), "board.sclk: P20.14 has no QSPI0_SCLK output (TC36x Table 2-9, page 64)")

    def test_pin_the_package_does_not_have(self):
        self.expect(lambda b: b.update(mrst="P20.4"), "board.mrst: 'P20.4' is not a pin of the TC36x LFBGA-292")

    def test_port_the_lab_does_not_model(self):
        self.expect(lambda b: b["pins"].update(l9966Sync="P32.0"), "board.pins.l9966Sync: P32.0: port P32 is not modelled by the lab yet")

    def test_the_bench_needs_slso0_and_slso1(self):
        self.expect(lambda b: b["cs"].update(l9966Pair="P20.13", l9966C="P20.9"),
                    "board.cs: the LSBC/LEE25 bench stays on CS0 and CS1 until the switch-over: cs.tcan and cs.l9966Pair must be "
                    "QSPI0_SLSO0 and QSPI0_SLSO1")

    def test_the_pair_needs_two_addresses(self):
        self.expect(lambda b: b["l9966"][1].update(ctrlCfg="LOW"), "board.l9966: L9966 0 and 1 share a chip select")

    def test_reset_lines_may_be_shared_interrupt_lines_not(self):
        self.expect(lambda b: b["pins"]["l9966Int"].__setitem__(1, "P33.3"),
                    "board.pins.l9966Int[1]: P33.3 is already used by board.pins.l9966Int[0]")

    def test_one_qspi_module_in_this_version(self):
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.qspi: 'QSPI2' is not one of QSPI0")

    def test_sensor_kinds_of_this_version(self):
        self.expect(lambda b: b["sensors"][0].update(kind="ntc"), "board.sensors[0].kind: 'ntc' is not one of switch")


class SpiWiring(unittest.TestCase):
    def test_fixture_fits_the_default_set(self):
>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-5 replace=tests/test_variants.py
<<<<<<< FIND
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("SCLK pin P22.3 (PortPinId 355): no PortPin configures it", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabMisoSelect: 1, aurix-2 needs 2", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModuleClockHz: 100000000, aurix-2 needs 80000000", p)

=======
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("SCLK pin P22.3 (PortPinId 355): no PortPin configures it", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabMisoSelect: 0, aurix-2 needs 2", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModuleClockHz: 100000000, aurix-2 needs 80000000", p)

>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-6 replace=tests/test_variants.py
<<<<<<< FIND
    def test_hex_port_pin_id_is_a_number(self):
        m = fixture("aurix")
        port_pin(m, "SpiSclk").params["PortPinId"] = ["0xF3"]
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set(variants.default_set("aurix"))), [])

=======
    def test_hex_port_pin_id_is_a_number(self):
        m = fixture("aurix")
        port_pin(m, "SpiSclk").params["PortPinId"] = ["0x14B"]
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set(variants.default_set("aurix"))), [])

>>>>>>> REPLACE
```

`tests/test_datasheet.py` (4 edits):

```python id=t2-tests-test-datasheet-py-1 replace=tests/test_datasheet.py
<<<<<<< FIND
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
    "mcu": ["s1", "s1-1", "s2", "s2-1", "s2-2", "s2-3", "s2-4", "s2-5", "s3", "s3-1", "s3-2", "s4", "s5"],
    "board": ["s1", "s2", "s3"],
    "requirements": ["s1", "s2"],
    "index": ["s1"],
=======
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
    "mcu": ["s1", "s1-1", "s2", "s2-1", "s2-2", "s2-3", "s2-4", "s2-5", "s3", "s3-1", "s3-2", "s4", "s5"],
    "board": ["s1", "s2", "s3", "s4"],
    "requirements": ["s1", "s2"],
    "index": ["s1"],
>>>>>>> REPLACE
```

```python id=t2-tests-test-datasheet-py-2 replace=tests/test_datasheet.py
<<<<<<< FIND
class Mcu(unittest.TestCase):
    def test_aurix(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("AURIX-style lab MCU", "f QSPI , the module clock of QSPI0, is 100 MHz", "hold 4 frames",
                     "ECON.CPH = 1 latches data on the leading edge, which is SPI CPHA 0", "SCLK P15.3 ALT3: QSPI0 SCLK clock out",
                     "CS1 P15.1 ALT3: QSPI0 CS1", "QSPI0 PISEL.MRIS (bits 2:0)", "1 P15.7", "(TQ + 1) × (Q + 1) × (A + B + C + 1)"):
            self.assertIn(want, t)

    def test_aurix_status_and_frame_length_follow_the_model(self):
=======
class Mcu(unittest.TestCase):
    def test_aurix(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-2")))
        for want in ("AURIX-style lab MCU", "f QSPI , the module clock of QSPI0, is 80 MHz", "hold 6 frames",
                     "ECON.CPH = 1 latches data on the leading edge, which is SPI CPHA 0", "SCLK P22.3 ALT3: QSPI0 SCLK clock out",
                     "QSPI0 PISEL.MRIS (bits 2:0)", "2 P22.1", "(TQ + 1) × (Q + 1) × (A + B + C + 1)"):
            self.assertIn(want, t)

    def test_real_mcu_cites_its_data_sheet(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("TC36x (lab model)", "The TC36x has several QSPI modules; this board wires QSPI0",
                     "SCLK P20.11 ALT3: QSPI0 SCLK clock out TC36x Table 2-9, page 63", "CS1 P20.9 ALT3: QSPI0 CS1 chip select 1 out",
                     "input MRSTA is value 0", "0 P20.12 TC36x Table 2-9, page 63", "On is ALTn",
                     "Pin rows from the TC36x AA-Step Data Sheet V1.1, 2021-03, package LFBGA-292"):
            self.assertIn(want, t)
        self.assertNotIn("A made-up lab part", t)
        self.assertEqual(datasheet.miso_choices(variants.load_set("SBC-A,EE-A,aurix-1")), [(0, "P20.12")])

    def test_aurix_status_and_frame_length_follow_the_model(self):
>>>>>>> REPLACE
```

```python id=t2-tests-test-datasheet-py-3 replace=tests/test_datasheet.py
<<<<<<< FIND

    def test_miso_table_names_the_board_pin_once_and_no_other_spi_pin(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-A,EE-A,aurix-2", "SBC-A,EE-A,spc58-1", "SBC-A,EE-A,spc58-2", "seed:5:spc58"):
            vs = variants.load_set(spec)
            rows = datasheet.miso_choices(vs)
=======

    def test_miso_table_names_the_board_pin_once_and_no_other_spi_pin(self):
        for spec in ("SBC-A,EE-A,aurix-2", "SBC-A,EE-A,spc58-1", "SBC-A,EE-A,spc58-2", "seed:5:spc58"):
            vs = variants.load_set(spec)
            rows = datasheet.miso_choices(vs)
>>>>>>> REPLACE
```

```python id=t2-tests-test-datasheet-py-4 replace=tests/test_datasheet.py
<<<<<<< FIND
            self.assertIn(want, t)

    def test_pull_resistor_is_drawn_only_when_fitted(self):
        self.assertIn("10 kΩ to VDD", datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
=======
            self.assertIn(want, t)

    def test_other_chips_of_a_real_board(self):
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("L9966_RST_AB P33.0 out L9966 A RST, L9966 B RST 10 kΩ to GND", "L9966_SYNC P33.2 out",
                     "L9966_INT_C P33.6 in L9966 C INT 10 kΩ to VDD", "the TCAN2451's nINT and nRST are wired at the switch-over",
                     "L9966 A LOW 10 P20.9, shared with L9966 B",
                     "L9966 C OPEN 11 P20.13", "BrakeSw L9966 A IO3 switch to battery (12 V) open",
                     "the MCU, TCAN2451 and L9966 are real parts"):
            self.assertIn(want, t)
        self.assertIn("This board has no other chips.", text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-2"))))

    def test_pull_resistor_is_drawn_only_when_fitted(self):
        self.assertIn("10 kΩ to VDD", datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t2-tests-test-variants-py-1 t2-tests-test-variants-py-2 t2-tests-test-variants-py-3 t2-tests-test-variants-py-4 t2-tests-test-variants-py-5 t2-tests-test-variants-py-6 t2-tests-test-datasheet-py-1 t2-tests-test-datasheet-py-2
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t2-tests-test-datasheet-py-3 t2-tests-test-datasheet-py-4
```

- [ ] **Step 2: Run the tests to see them fail**

The new cases fail against the old variant file and tools:

Run: `python tests/test_variants.py`
Expected:

```text
ERROR: test_port_the_lab_does_not_model (__main__.BoardVariants.test_port_the_lab_does_not_model)
ERROR: test_reset_lines_may_be_shared_interrupt_lines_not (__main__.BoardVariants.test_reset_lines_may_be_shared_interrupt_lines_not)
ERROR: test_sensor_kinds_of_this_version (__main__.BoardVariants.test_sensor_kinds_of_this_version)
ERROR: test_the_bench_needs_slso0_and_slso1 (__main__.BoardVariants.test_the_bench_needs_slso0_and_slso1)
ERROR: test_the_pair_needs_two_addresses (__main__.BoardVariants.test_the_pair_needs_two_addresses)
FAIL: test_aurix_default_set (__main__.BenchFile.test_aurix_default_set)
FAIL: test_load_adds_the_format_1_keys (__main__.BoardVariants.test_load_adds_the_format_1_keys)
FAIL: test_one_qspi_module_in_this_version (__main__.BoardVariants.test_one_qspi_module_in_this_version)
FAIL: test_pin_the_package_does_not_have (__main__.BoardVariants.test_pin_the_package_does_not_have)
FAIL: test_pin_without_the_function (__main__.BoardVariants.test_pin_without_the_function)
FAIL: test_hex_port_pin_id_is_a_number (__main__.SpiWiring.test_hex_port_pin_id_is_a_number)
FAIL: test_other_board_needs_other_pins_select_and_clock (__main__.SpiWiring.test_other_board_needs_other_pins_select_and_clock)
Ran 47 tests in …s
FAILED (failures=7, errors=5)
```

Run: `python tests/test_datasheet.py`
Expected (then):

```text
FAIL: test_other_chips_of_a_real_board (__main__.Board.test_other_chips_of_a_real_board)
FAIL: test_real_mcu_cites_its_data_sheet (__main__.Mcu.test_real_mcu_cites_its_data_sheet)
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-A', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-A', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-A', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-A', 'spc58-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-B', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-B', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-B', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-A', 'EE-B', 'spc58-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-A', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-A', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-A', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-A', 'spc58-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-B', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-B', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-B', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-B', 'EE-B', 'spc58-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-A', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-A', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-A', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-A', 'spc58-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-B', 'aurix-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-B', 'aurix-2'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-B', 'spc58-1'), page='board')
FAIL: test_every_shipped_variant_has_the_fixed_sections (__main__.Sections.test_every_shipped_variant_has_the_fixed_sections) (set=('SBC-C', 'EE-B', 'spc58-2'), page='board')
FAIL: test_random_set_has_the_same_sections (__main__.Sections.test_random_set_has_the_same_sections)
Ran 33 tests in …s
FAILED (failures=27)
```

- [ ] **Step 3: Rewrite aurix-1, add format 2 to the loader and the pages, move the fixture**

`devices/mcu/aurix-1.json` (rewritten whole: replace the file with this):

```json id=t2-devices-mcu-aurix-1-json create=devices/mcu/aurix-1.json
{
  "name": "aurix-1",
  "flavor": "aurix",
  "chip": "tc36x",
  "spiClockHz": 100000000,
  "fifoDepth": 4,
  "board": {
    "qspi": "QSPI0",
    "sclk": "P20.11",
    "mtsr": "P20.14",
    "mrst": "P20.12",
    "cs": {
      "tcan": "P20.8",
      "l9966Pair": "P20.9",
      "l9966C": "P20.13"
    },
    "pins": {
      "l9966Rst": ["P33.0", "P33.0", "P33.1"],
      "l9966Sync": "P33.2",
      "l9966Int": ["P33.3", "P33.5", "P33.6"]
    },
    "l9966": [
      { "ctrlCfg": "LOW" },
      { "ctrlCfg": "HIGH" },
      { "ctrlCfg": "OPEN" }
    ],
    "sensors": [
      { "chip": 0, "io": 3, "kind": "switch", "to": "BAT", "name": "BrakeSw", "closed": false }
    ],
    "misoPull": "UP"
  }
}
```

`tests/config/aurix/Mcal.arxml` (9 edits):

```xml id=t2-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>328</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>165</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-2 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>243</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>331</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-3 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>245</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>334</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-4 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>247</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>332</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-5 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>242</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>328</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-6 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>241</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
=======
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>329</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-7 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>20</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
=======
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>10</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-8 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
=======
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
>>>>>>> REPLACE
```

```xml id=t2-tests-config-aurix-mcal-arxml-9 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>1</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
=======
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Spi/SpiDriver/SpiLabMisoSelect</DEFINITION-REF>
                  <VALUE>0</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
>>>>>>> REPLACE
```

`tools/datasheet.py` (8 edits):

```python id=t2-tools-datasheet-py-1 replace=tools/datasheet.py
<<<<<<< FIND

Pages: lsbc (system basis chip), lee25 (EEPROM), mcu (clocks, SPI unit, pin mux), board (schematic and
nets), requirements (traffic and budgets), plus index.html. The chips are made-up lab parts. Section numbers
are the same for every variant, so checker messages and hints can cite them ("LSBC §4.2").
Every value comes from the variant files (devices/*/<name>.json) through variants.load_set.
Standard library only.
=======

Pages: lsbc (system basis chip), lee25 (EEPROM), mcu (clocks, SPI unit, pin mux), board (schematic and
nets), requirements (traffic and budgets), plus index.html. The SBC and EEPROM are made-up lab parts; an MCU
variant with a "chip" (format 2) is a real MCU whose pin rows come from its data sheet (tools/pintable.py),
on a board with the real chips' side nets (§4 of the board page). Section numbers are the same for every
variant, so checker messages and hints can cite them ("LSBC §4.2").
Every value comes from the variant files (devices/*/<name>.json) through variants.load_set.
Standard library only.
>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-2 replace=tools/datasheet.py
<<<<<<< FIND

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, load_set, number, pin_by_name, pin_text  # noqa: E402

=======

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pintable  # noqa: E402
from variants import VariantError, load_set, number, pin_by_name, pin_text  # noqa: E402

>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-3 replace=tools/datasheet.py
<<<<<<< FIND


def page(vs, key, kind, title, variant_name, source, sections):
    nav = "".join('<a href="%s.html">%s</a>' % (k, label) for k, label in [("index", "All pages")] + PAGES)
    return ("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s · %s</title>\n<style>%s</style>\n</head>\n"
            "<body>\n<header>\n<p class=\"kind\">%s</p>\n<h1>%s</h1>\n<p class=\"variant\">Variant <b>%s</b> · variant set <code>%s</code></p>\n"
            "<nav>%s</nav>\n</header>\n<main>\n%s</main>\n<footer>Generated by tools/datasheet.py from %s. A made-up lab part: "
            "it copies no real chip. Section numbers are the same for every variant.</footer>\n</body>\n</html>\n") % (
        e(title), e(variant_name), CSS, e(kind), e(title), e(variant_name), e(vs["name"]), nav, "".join(sections), e(source))


=======


LAB_PART = "A made-up lab part: it copies no real chip."


def page(vs, key, kind, title, variant_name, source, sections, note=LAB_PART):
    nav = "".join('<a href="%s.html">%s</a>' % (k, label) for k, label in [("index", "All pages")] + PAGES)
    return ("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s · %s</title>\n<style>%s</style>\n</head>\n"
            "<body>\n<header>\n<p class=\"kind\">%s</p>\n<h1>%s</h1>\n<p class=\"variant\">Variant <b>%s</b> · variant set <code>%s</code></p>\n"
            "<nav>%s</nav>\n</header>\n<main>\n%s</main>\n<footer>Generated by tools/datasheet.py from %s. %s "
            "Section numbers are the same for every variant.</footer>\n</body>\n</html>\n") % (
        e(title), e(variant_name), CSS, e(kind), e(title), e(variant_name), e(vs["name"]), nav, "".join(sections), e(source), e(note))


>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-4 replace=tools/datasheet.py
<<<<<<< FIND
def miso_choices(vs):
    """(value, pin name) rows of the MISO input select: the board's pin at its value, free pins of its port
    (no other SPI signal) at the others. Values 0..7 are listed; higher values select no pin."""
    fl, m = vs["flavor"], vs["mcu"]
    pin, sel = pin_by_name(fl, m["pins"]["miso"]["pin"]), m["pins"]["miso"]["select"]
    used = {pin_by_name(fl, p["pin"]) for p in m["pins"].values()}
=======
def miso_choices(vs):
    """(value, pin name) rows of the MISO input select: the board's pin at its value, free pins of its port
    (no other SPI signal) at the others. Values 0..7 are listed; higher values select no pin. A real MCU
    (format 2) lists the module's MRSTx inputs from its pin table instead: x = A is value 0, B is 1, and on."""
    fl, m = vs["flavor"], vs["mcu"]
    if "chip" in m:
        sig, rows = m["spiUnit"] + "_MRST", []
        for pin in pintable.load(m["chip"])["pins"]:
            letter = pintable.input_letter(m["chip"], pin, sig)
            if letter is not None:
                rows.append((ord(letter) - ord("A"), pin))
        return sorted(rows)
    pin, sel = pin_by_name(fl, m["pins"]["miso"]["pin"]), m["pins"]["miso"]["select"]
    used = {pin_by_name(fl, p["pin"]) for p in m["pins"].values()}
>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-5 replace=tools/datasheet.py
<<<<<<< FIND
def mcu(vs):
    m, fl = vs["mcu"], vs["flavor"]
    u = UNIT[fl]
    clock = "<p>%s, the module clock of %s, is <b>%s</b> on this board (%d Hz). It does not depend on the Mcu clock settings.</p>\n" % (
=======
def mcu(vs):
    m, fl = vs["mcu"], vs["flavor"]
    if "chip" in m:
        return chip_mcu(vs)
    u = UNIT[fl]
    clock = "<p>%s, the module clock of %s, is <b>%s</b> on this board (%d Hz). It does not depend on the Mcu clock settings.</p>\n" % (
>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-6 replace=tools/datasheet.py
<<<<<<< FIND


# ----------------------------------------------------------------------------- board
CHIP_PINS = {"sbc": {"sclk": "SCLK", "mosi": "SDI", "miso": "SDO", "cs": "CSN"},
=======


def chip_mcu(vs):
    """The MCU page of a real MCU (format 2): the lab's QSPI register model, with the pin rows of the data sheet."""
    m = vs["mcu"]
    chip, q, u = m["chip"], m["spiUnit"], dict(UNIT["aurix"], unit=m["spiUnit"])
    t = pintable.load(chip)
    name = t["doc"].split()[0]
    for k in ("regs", "baud", "delays", "frame", "outputs", "miso"):   # the register text names QSPI0
        u[k] = [[a, b.replace("QSPI0", q)] for a, b in u[k]] if k == "regs" else u[k].replace("QSPI0", q)
    clock = "<p>%s, the module clock of %s, is <b>%s</b> on this board (%d Hz). It does not depend on the Mcu clock settings.</p>\n" % (
        u["clock"], q, hz(m["spiClockHz"]), m["spiClockHz"])
    unit = ("<p>The %s has several QSPI modules; this board wires <b>%s</b>. The lab models it as master with two chip-select "
            "lines in use, CS0 and CS1, and a simplified register set (below; bit positions marked lab layout in "
            "<code>vmcu/aurix/regs.h</code>).</p>\n" % (e(name), q) + table(["Register", "Fields and use"], u["regs"]))
    fifo = "<p>The TX and RX FIFOs hold <b>%d</b> frames each.</p>\n" % m["fifoDepth"]
    outs = table(["Signal", "Pin", "Function", "Direction", "Data sheet"],
                 [[sig, m["pins"][k]["pin"], "ALT%d: %s %s" % (m["pins"][k]["alt"], q, sig), d, e(pintable.cite(chip, m["pins"][k]["pin"]))]
                  for k, sig, d in SIGNALS if k != "miso"])
    outs += "<p>%s. The %s data sheet names the functions O1..O7: On is ALTn.</p>\n" % (u["outputs"], e(name))
    miso = ("<p>The MISO input of %s (MRST in the data sheet) can come from the pins below; %s picks one: input MRSTA is value 0, "
            "MRSTB 1, and on. The pin itself is configured as a plain input (GPIO input function).</p>\n" % (q, u["miso"])
            + table(["Value", "MISO from pin", "Data sheet"],
                    [[str(v), p, e(pintable.cite(chip, p))] for v, p in miso_choices(vs)], num=(0,))
            + "<p>Values not listed select no pin.</p>\n")
    later = "<p>Reserved: this section is filled in with the interrupt and DMA exercises. The lab's Spi driver does not use it yet.</p>\n"
    note = "Pin rows from the %s, package %s (devices/mcu/pins/%s.json); registers follow the lab QSPI model." % (t["doc"], t["package"], chip)
    return page(vs, "mcu", "Lab datasheet · microcontroller", "%s (lab model)" % name, m["name"], source_of(vs, "mcu"), [
        section(1, "Clocks", sub("1.1", "SPI module clock", clock)),
        section(2, "SPI unit", sub("2.1", "Registers", unit) + sub("2.2", "FIFO depth", fifo) + sub("2.3", "Baud rate", u["baud"]) +
                sub("2.4", "Chip-select delays", u["delays"]) + sub("2.5", "Frame attributes", u["frame"])),
        section(3, "Pin mux", sub("3.1", "SPI output pins", outs) + sub("3.2", "MISO input select", miso)),
        section(4, "DMA", later),
        section(5, "Interrupt sources", later)], note)


# ----------------------------------------------------------------------------- board
CHIP_PINS = {"sbc": {"sclk": "SCLK", "mosi": "SDI", "miso": "SDO", "cs": "CSN"},
>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-7 replace=tools/datasheet.py
<<<<<<< FIND


def board(vs):
    m = vs["mcu"]
=======


L9966_NAMES = "ABC"


def side_nets(vs):
    """[(net, MCU pin, direction, chip pins, board resistor)] of the chips' side pins on a format-2 board."""
    side = vs["mcu"]["board"]["pins"]
    rst = {}
    for i, p in enumerate(side["l9966Rst"]):
        rst.setdefault(p, []).append(i)
    nets = [("L9966_RST_%s" % "".join(L9966_NAMES[i] for i in chips), p, "out",
             ", ".join("L9966 %s RST" % L9966_NAMES[i] for i in chips), "10 kΩ to GND") for p, chips in rst.items()]
    nets.append(("L9966_SYNC", side["l9966Sync"], "out", ", ".join("L9966 %s SYNC" % n for n in L9966_NAMES), "10 kΩ to GND"))
    nets += [("L9966_INT_%s" % L9966_NAMES[i], p, "in", "L9966 %s INT" % L9966_NAMES[i], "10 kΩ to VDD")
             for i, p in enumerate(side["l9966Int"])]
    return nets


def chip_board(vs):
    """§4 of the board page: the chips beside the SPI bench, their side nets, straps and sensors."""
    b = vs["mcu"].get("board", {})
    if "pins" not in b:
        return "<p>This board has no other chips.</p>\n"
    body = ("<p>Beside the SPI bench sit a TCAN2451 and three L9966 (A, B, C). Until the switch-over they are not on the "
            "SPI bus. The L9966 side pins are wired now; the TCAN2451's nINT and nRST are wired at the switch-over. "
            "Outputs of the MCU (out) drive the chip pins; the L9966 INT pins are open-drain outputs (in): the board's "
            "pull-up makes a released line read 1.</p>\n")
    body += table(["Net", "MCU pin", "Direction", "Chip pins", "Board resistor"], [list(n) for n in side_nets(vs)])
    cs = [b["cs"]["l9966Pair"], b["cs"]["l9966Pair"], b["cs"]["l9966C"]]
    straps = [["L9966 %s" % L9966_NAMES[i], x["ctrlCfg"], "10" if x["ctrlCfg"] == "LOW" else "11",
               cs[i] + (", shared with L9966 %s" % L9966_NAMES[1 - i] if i < 2 else "")]
              for i, x in enumerate(b["l9966"])]
    body += ("<p>CTRL_CFG straps (an open pin reads high), the chip addresses they give (L9966 Table 32) and the chip-select "
             "pins the chips use from the switch-over:</p>\n")
    body += table(["Chip", "CTRL_CFG", "Address", "Chip select"], straps)
    sensors = [[e(s["name"]), "L9966 %s IO%d" % (L9966_NAMES[s["chip"]], s["io"]),
                "switch to %s" % ("battery (12 V)" if s["to"] == "BAT" else "GND"), "closed" if s["closed"] else "open"]
               for s in b["sensors"]]
    body += "<p>Sensors on the L9966 inputs:</p>\n" + table(["Name", "Pin", "Kind", "At power-up"], sensors)
    return body


def board(vs):
    m = vs["mcu"]
>>>>>>> REPLACE
```

```python id=t2-tools-datasheet-py-8 replace=tools/datasheet.py
<<<<<<< FIND
        section(1, "Schematic", board_svg(vs)),
        section(2, "Nets", table(["Net", "MCU pin", "Chip pins"], rows) + cs),
        section(3, "Pull resistors", "<p>%s</p>\n" % pull)])


=======
        section(1, "Schematic", board_svg(vs)),
        section(2, "Nets", table(["Net", "MCU pin", "Chip pins"], rows) + cs),
        section(3, "Pull resistors", "<p>%s</p>\n" % pull),
        section(4, "Other chips", chip_board(vs))],
        "A lab board: the MCU, TCAN2451 and L9966 are real parts, the SBC and EEPROM made-up." if "chip" in m else LAB_PART)


>>>>>>> REPLACE
```

`tools/variants.py` (5 edits):

```python id=t2-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), the datasheets and the checker all read it. A random set `seed:N:<flavor>`
draws every parameter from the ranges of the shipped files with a generator seeded by N, then proves
the set solvable (refcfg.solve); a set that is not is drawn again. Standard library only.
=======

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), the datasheets and the checker all read it. An MCU variant with a "chip" field
(format 2) describes a board of real parts: its pins come from the chip's pin table
(devices/mcu/pins/<chip>.json), and load() adds the format-1 keys (spiUnit, pins, board.sbcCs and
board.eepromCs) the rest of the tools read, with the ALT numbers and the MISO select looked up there. A random set `seed:N:<flavor>`
draws every parameter from the ranges of the shipped files with a generator seeded by N, then proves
the set solvable (refcfg.solve); a set that is not is drawn again. Standard library only.
>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
=======
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pintable  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-3 replace=tools/variants.py
<<<<<<< FIND

def check_mcu(d, c):
    flavor = c.need(d, "flavor", str, choices=["aurix", "spc58"])
    if flavor is None:
=======

def check_mcu(d, c):
    if "chip" in d:
        check_board_mcu(d, c)
        return
    flavor = c.need(d, "flavor", str, choices=["aurix", "spc58"])
    if flavor is None:
>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-4 replace=tools/variants.py
<<<<<<< FIND


CHECK = {"sbc": check_sbc, "eeprom": check_eeprom, "mcu": check_mcu}

=======


# ----------------------------------------------------------------------------- format 2: a board of real parts
QSPI_MODULES = ["QSPI0"]                           # the model has one QSPI unit; QSPI1-3 come with the QSPI array
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10, else 11
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
L9966_IO_MAX = 12                                  # sensors on IO1..IO12


def slso_of(chip, pin, module):
    """n of the QSPIx_SLSOn output the pin has for module, None if it has none."""
    for sig in pintable.alts(chip, pin).values():
        m = re.fullmatch(r"%s_SLSO(\d+)" % module, sig)
        if m:
            return int(m.group(1))
    return None


def check_board_mcu(d, c):
    """Format 2: the board's QSPI module, its pins, the chips' side pins and the sensors, against the pin table."""
    c.need(d, "flavor", str, choices=["aurix"])
    chip = c.need(d, "chip", str, choices=pintable.chips())
    c.need(d, "spiClockHz", lo=1000000, hi=300000000)
    c.need(d, "fifoDepth", lo=1, hi=FIFO_MAX["aurix"])
    b = d.get("board")
    if chip is None or not isinstance(b, dict):
        if not isinstance(b, dict):
            c.bad("board", "missing")
        return
    q = c.need(b, "qspi", str, choices=QSPI_MODULES, prefix="board.")
    used = {}

    def pin(key, value, share=False):
        """value checked as a pin of the chip that the lab models; returns it or None."""
        if not isinstance(value, str) or pintable.row(chip, value) is None:
            c.bad(key, "%r is not a pin of the %s %s" % (value, pintable.load(chip)["doc"].split()[0], pintable.load(chip)["package"]))
            return None
        if pin_by_name("aurix", value) is None:
            c.bad(key, "%s: port %s is not modelled by the lab yet" % (value, value[:3]))
            return None
        if value in used and not (share and used[value].startswith("board.pins.l9966Rst")):
            c.bad(key, "%s is already used by %s" % (value, used[value]))
        used.setdefault(value, key)
        return value

    if q is not None:
        for key, fn in (("sclk", "SCLK"), ("mtsr", "MTSR")):
            p = pin("board." + key, b.get(key))
            if p and pintable.alt_of(chip, p, "%s_%s" % (q, fn)) is None:
                c.bad("board." + key, "%s has no %s_%s output (%s)" % (p, q, fn, pintable.cite(chip, p)))
        p = pin("board.mrst", b.get("mrst"))
        if p and pintable.input_letter(chip, p, q + "_MRST") is None:
            c.bad("board.mrst", "%s has no %s_MRST input (%s)" % (p, q, pintable.cite(chip, p)))
        cs = b.get("cs")
        if not isinstance(cs, dict):
            c.bad("board.cs", "missing")
        else:
            seen = {}
            for key in ("tcan", "l9966Pair", "l9966C"):
                p = pin("board.cs." + key, cs.get(key))
                n = slso_of(chip, p, q) if p else None
                if p and n is None:
                    c.bad("board.cs." + key, "%s has no %s_SLSOn output (%s)" % (p, q, pintable.cite(chip, p)))
                elif n is not None and n in seen:
                    c.bad("board.cs." + key, "%s is %s_SLSO%d, like cs.%s" % (p, q, n, seen[n]))
                elif n is not None:
                    seen[n] = key
            pair = sorted(n for n, k in seen.items() if k in ("tcan", "l9966Pair"))
            if len(pair) == 2 and pair != [0, 1]:
                c.bad("board.cs", "the LSBC/LEE25 bench stays on CS0 and CS1 until the switch-over: cs.tcan and "
                                  "cs.l9966Pair must be %s_SLSO0 and %s_SLSO1" % (q, q))
    side = b.get("pins")
    if not isinstance(side, dict):
        c.bad("board.pins", "missing")
    else:
        for key, share in (("l9966Rst", True), ("l9966Int", False)):
            v = side.get(key)
            if not isinstance(v, list) or len(v) != 3:
                c.bad("board.pins." + key, "must list one pin for each of the 3 L9966")
                continue
            for i, p in enumerate(v):
                pin("board.pins.%s[%d]" % (key, i), p, share)
        pin("board.pins.l9966Sync", side.get("l9966Sync"))
    chips = b.get("l9966")
    if not isinstance(chips, list) or len(chips) != 3:
        c.bad("board.l9966", "must list the 3 L9966")
    else:
        for i, x in enumerate(chips):
            c.need(x, "ctrlCfg", str, choices=CTRL_CFG, prefix="board.l9966[%d]." % i)
        if all(isinstance(x, dict) for x in chips[:2]) and (chips[0].get("ctrlCfg") == "LOW") == (chips[1].get("ctrlCfg") == "LOW"):
            c.bad("board.l9966", "L9966 0 and 1 share a chip select: one needs CTRL_CFG LOW (address 10), the other HIGH or OPEN (address 11)")
    sensors = b.get("sensors")
    if not isinstance(sensors, list):
        c.bad("board.sensors", "missing")
    else:
        names = set()
        for i, s in enumerate(sensors):
            pre = "board.sensors[%d]." % i
            if not isinstance(s, dict):
                c.bad(pre[:-1], "must be an object")
                continue
            c.need(s, "chip", lo=0, hi=2, prefix=pre)
            c.need(s, "io", lo=1, hi=L9966_IO_MAX, prefix=pre)
            c.need(s, "kind", str, choices=SENSOR_KINDS, prefix=pre)
            c.need(s, "to", str, choices=["BAT", "GND"], prefix=pre)
            c.need(s, "closed", bool, prefix=pre)
            name = c.need(s, "name", str, prefix=pre)
            if name in names:
                c.bad(pre + "name", "%r is used twice" % name)
            names.add(name)
        where = [(s.get("chip"), s.get("io")) for s in sensors if isinstance(s, dict)]
        if len(set(where)) != len(where):
            c.bad("board.sensors", "two sensors on the same L9966 IO pin")
    c.need(b, "misoPull", str, choices=["NONE", "UP", "DOWN"], prefix="board.")


def expand(d):
    """Adds the format-1 keys to a valid format-2 MCU variant: spiUnit, pins (with ALT numbers and the MISO
    select from the pin table) and board.sbcCs/eepromCs (the SLSO numbers of the TCAN and L9966-pair lines)."""
    chip, b = d["chip"], d["board"]
    q = b["qspi"]
    cs = {slso_of(chip, b["cs"][k], q): k for k in ("tcan", "l9966Pair")}
    d["spiUnit"] = q
    d["pins"] = {
        "sclk": {"pin": b["sclk"], "alt": pintable.alt_of(chip, b["sclk"], q + "_SCLK")},
        "mosi": {"pin": b["mtsr"], "alt": pintable.alt_of(chip, b["mtsr"], q + "_MTSR")},
        "miso": {"pin": b["mrst"], "select": ord(pintable.input_letter(chip, b["mrst"], q + "_MRST")) - ord("A")},
    }
    for n in (0, 1):
        p = b["cs"][cs[n]]
        d["pins"]["cs%d" % n] = {"pin": p, "alt": pintable.alt_of(chip, p, "%s_SLSO%d" % (q, n))}
    b["sbcCs"] = slso_of(chip, b["cs"]["tcan"], q)
    b["eepromCs"] = slso_of(chip, b["cs"]["l9966Pair"], q)
    return d


CHECK = {"sbc": check_sbc, "eeprom": check_eeprom, "mcu": check_mcu}

>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-5 replace=tools/variants.py
<<<<<<< FIND
    if problems:
        raise VariantError("\n".join(problems))
    return d


=======
    if problems:
        raise VariantError("\n".join(problems))
    return expand(d) if kind == "mcu" and "chip" in d else d


>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t2-devices-mcu-aurix-1-json t2-tests-config-aurix-mcal-arxml-1 t2-tests-config-aurix-mcal-arxml-2 t2-tests-config-aurix-mcal-arxml-3 t2-tests-config-aurix-mcal-arxml-4 t2-tests-config-aurix-mcal-arxml-5 t2-tests-config-aurix-mcal-arxml-6 t2-tests-config-aurix-mcal-arxml-7
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t2-tests-config-aurix-mcal-arxml-8 t2-tests-config-aurix-mcal-arxml-9 t2-tools-datasheet-py-1 t2-tools-datasheet-py-2 t2-tools-datasheet-py-3 t2-tools-datasheet-py-4 t2-tools-datasheet-py-5 t2-tools-datasheet-py-6
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t2-tools-datasheet-py-7 t2-tools-datasheet-py-8 t2-tools-variants-py-1 t2-tools-variants-py-2 t2-tools-variants-py-3 t2-tools-variants-py-4 t2-tools-variants-py-5
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_variants.py`
Expected:

```text
Ran 47 tests in …s
OK
```

Run: `python tests/test_datasheet.py`
Expected:

```text
Ran 33 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 417/417 passed` and `RESULT (spc58, reference): 418/418 passed`.

- [ ] **Step 5: Commit**

```bash
git add devices/mcu/aurix-1.json tests/config/aurix/Mcal.arxml tests/test_datasheet.py tests/test_variants.py tools/datasheet.py tools/variants.py
git commit -m "feat(mcal-lab): aurix-1 on real TC36x QSPI0 pins (variant format 2)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: AURIX port model on the chip's real pins

**Files:**
- Modify: `vmcu/aurix/regs.h`, `vmcu/aurix/aurix.c`, `tools/gen_config.py`
- Test: `tests/test_vmcu_aurix.c`, `tests/test_gen.py`

**Interfaces:**
- Consumes: Task 1's `pintable`, Task 2's format-2 `aurix-1`.
- Produces: `typedef struct { const char *name; uint16_t pins[VMCU_NUM_PORTS]; uint8_t alts[VMCU_NUM_PORTS][16]; } Vmcu_AurixChip;` and `extern const Vmcu_AurixChip Vmcu_AurixChipPins;` (in `regs.h`, defined by the generated `Chip_Cfg.c`: bit n of `pins[p]` = pin n exists, bit a of `alts[p][n]` = ALTa exists); `VmcuF_PinInfo` returns 0 and `VmcuF_PinByName` -1 for a pin the chip lacks; an IOCR write to such a pin is ignored with one warning per pin, an ALT the pin lacks drives nothing with one warning; in `gen_config`: `chip_c(mcu) -> str` and the `Gen` errors `P20.4 (PortPinId 324) does not exist on the TC36x LFBGA-292 (devices/mcu/pins/tc36x.json)` and `P20.11 has no ALT5 (TC36x Table 2-9, page 63: O1 GTM_TOUT67, O3 QSPI0_SCLK, O7 CCU61_COUT60)`; a variant without a chip gets a `Chip_Cfg.c` named `lab` with every pin and the lab ALT limits.

The test build uses `aurix-1`, so after this task the port model of the C tests is the TC36x's. The test helper `Arxml` in `test_gen.py` gains a `variant` argument that passes `--variant` to the generator.

- [ ] **Step 1: Write the failing tests**

`tests/test_vmcu_aurix.c` (2 edits):

```c id=t3-tests-test-vmcu-aurix-c-1 replace=tests/test_vmcu_aurix.c
<<<<<<< FIND
    set_pc(P00, 3u, 0x05u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

=======
    set_pc(P00, 3u, 0x05u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

/* the test build's chip is the TC36x of aurix-1: P20 has no pin 4, P20.14 has only ALT1 and ALT3 */
static void a_pin_the_package_lacks_reads_0_and_ignores_writes(void)
{
    Vmcu_PinCfg c;
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 4u), &c), 0);
    EXPECT_EQ(VmcuF_PinByName("P20.4"), -1);
    EXPECT_EQ(VmcuF_PinByName("P20.3"), (int)VMCU_PIN_ID(20u, 3u));
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(P20->IOCR[1], 0u);                    /* the bits stay 0 */
    VMCU_WRITE32(P20->OMR, PORT_OMR_PS(4u) | PORT_OMR_PS(3u));
    EXPECT_EQ(P20->OUT, 1u << 3);
    set_pc(P20, 4u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);                /* once per pin */
}

static void an_alt_the_pin_lacks_drives_nothing(void)
{
    Vmcu_PinCfg c;
    set_pc(P20, 14u, PORT_PC_OUTPUT | 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 0u);
    EXPECT_EQ(c.mode, 5u);
    set_pc(P20, 14u, PORT_PC_OUTPUT | 3u);
    EXPECT_EQ(VmcuF_PinInfo(VMCU_PIN_ID(20u, 14u), &c), 1);
    EXPECT_EQ(c.isOutput, 1u);
    EXPECT_EQ(c.mode, 3u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

>>>>>>> REPLACE
```

```c id=t3-tests-test-vmcu-aurix-c-2 replace=tests/test_vmcu_aurix.c
<<<<<<< FIND
    TLIB_CASE(0, contention_warns_and_output_wins),
    TLIB_CASE(0, unsupported_pc_code_warns),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, unknown_address_warns),
=======
    TLIB_CASE(0, contention_warns_and_output_wins),
    TLIB_CASE(0, unsupported_pc_code_warns),
    TLIB_CASE(0, a_pin_the_package_lacks_reads_0_and_ignores_writes),
    TLIB_CASE(0, an_alt_the_pin_lacks_drives_nothing),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, unknown_address_warns),
>>>>>>> REPLACE
```

`tests/test_gen.py` (4 edits):

```python id=t3-tests-test-gen-py-1 replace=tests/test_gen.py
<<<<<<< FIND
    """A fixture ARXML that a test can change before running the generator."""

    def __init__(self, flavor="aurix"):
        self.flavor = flavor
        self.tree = ET.parse(fixture(flavor))

=======
    """A fixture ARXML that a test can change before running the generator."""

    def __init__(self, flavor="aurix", variant=None):
        self.flavor, self.variant = flavor, variant
        self.tree = ET.parse(fixture(flavor))

>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-2 replace=tests/test_gen.py
<<<<<<< FIND
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", self.flavor, "--arxml", path, "--board", board(self.flavor),
                                      "--out", os.path.join(tmp, "gen")])
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
            if read is not None:
=======
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", self.flavor, "--arxml", path, "--board", board(self.flavor),
                                      "--out", os.path.join(tmp, "gen")] + (["--variant", self.variant] if self.variant else []))
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
            if read is not None:
>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-3 replace=tests/test_gen.py
<<<<<<< FIND


class InvalidConfigurations(unittest.TestCase):
    def expect_error(self, arxml, path_end, message):
=======


class ChipFile(unittest.TestCase):
    """Chip_Cfg.c: the pins and ALT functions of the AURIX on the board."""

    def test_real_chip_from_its_pin_table(self):
        rc, _, files, c = Arxml(variant="SBC-A,EE-A,aurix-1").generate("Chip_Cfg.c")
        self.assertEqual(rc, 0)
        self.assertIn('"tc36x",', c)
        self.assertIn("0x7FCFu", c)   # P20: pins 0..3 and 6..14
        self.assertIn("{ 0xAEu, 0xC6u, 0xF6u, 0xD6u, 0xDEu, 0xFEu, 0xE6u, 0xE6u, 0xEEu, 0xFEu, 0xC6u, 0x16u, 0x82u, 0x00u, 0x00u, 0x00u },   /* P00 */", c)

    def test_variant_without_a_chip_keeps_the_lab_limits(self):
        rc, _, files, c = Arxml(variant="SBC-A,EE-A,aurix-2").generate("Chip_Cfg.c")
        self.assertEqual(rc, 0)
        self.assertIn('"lab",', c)
        self.assertIn("{ 0x0Eu, 0x0Eu, 0x0Eu,", c)   # P00: ALT1..3 on every pin

    def test_only_aurix_has_one(self):
        rc, _, files = Arxml("spc58", variant="SBC-A,EE-A,spc58-1").generate()
        self.assertEqual(rc, 0)
        self.assertNotIn("Chip_Cfg.c", files)


class InvalidConfigurations(unittest.TestCase):
    def expect_error(self, arxml, path_end, message):
>>>>>>> REPLACE
```

```python id=t3-tests-test-gen-py-4 replace=tests/test_gen.py
<<<<<<< FIND
                          "/LockLed/PortPinMode", "does not support PORT_PIN_MODE_ALT5")

    def test_output_without_level(self):
        self.expect_error(Arxml().remove("LockLed", "PortPinLevelValue"), "/LockLed/PortPinLevelValue", "needs PortPinLevelValue")
=======
                          "/LockLed/PortPinMode", "does not support PORT_PIN_MODE_ALT5")

    def test_alternate_mode_the_real_pin_does_not_have(self):
        a = Arxml(variant="SBC-A,EE-A,aurix-1").set("SpiSclk", "PortPinMode", "PORT_PIN_MODE_ALT5")
        self.expect_error(a.set("SpiSclk", "PortPinInitialMode", "PORT_PIN_MODE_ALT5"), "/SpiSclk/PortPinMode",
                          "P20.11 has no ALT5 (TC36x Table 2-9, page 63: O1 GTM_TOUT67, O3 QSPI0_SCLK, O7 CCU61_COUT60)")

    def test_pin_the_real_package_does_not_have(self):
        self.expect_error(Arxml(variant="SBC-A,EE-A,aurix-1").set("LockLed", "PortPinId", 324), "/LockLed/PortPinId",
                          "P20.4 (PortPinId 324) does not exist on the TC36x LFBGA-292")

    def test_output_without_level(self):
        self.expect_error(Arxml().remove("LockLed", "PortPinLevelValue"), "/LockLed/PortPinLevelValue", "needs PortPinLevelValue")
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t3-tests-test-vmcu-aurix-c-1 t3-tests-test-vmcu-aurix-c-2 t3-tests-test-gen-py-1 t3-tests-test-gen-py-2 t3-tests-test-gen-py-3 t3-tests-test-gen-py-4
```

- [ ] **Step 2: Run the tests to see them fail**

The model still accepts every pin and ALT, and the generator neither checks the chip nor writes `Chip_Cfg.c`:

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
FAIL  [0] Vmcu  a_pin_the_package_lacks_reads_0_and_ignores_writes: VmcuF_PinInfo(VMCU_PIN_ID(20u, 4u), &c) == 0: got 1 (0x1), expected 0 (0x0) (test_vmcu_aurix.c:96)
FAIL  [0] Vmcu  an_alt_the_pin_lacks_drives_nothing: Vmcu_WarnCount() == 1u: got 0 (0x0), expected 1 (0x1) (test_vmcu_aurix.c:112)
RESULT (aurix, reference): 293/295 passed
```

Run: `python tests/test_gen.py`
Expected (then):

```text
ERROR: test_real_chip_from_its_pin_table (__main__.ChipFile.test_real_chip_from_its_pin_table)
ERROR: test_variant_without_a_chip_keeps_the_lab_limits (__main__.ChipFile.test_variant_without_a_chip_keeps_the_lab_limits)
FAIL: test_alternate_mode_the_real_pin_does_not_have (__main__.InvalidConfigurations.test_alternate_mode_the_real_pin_does_not_have)
FAIL: test_pin_the_real_package_does_not_have (__main__.InvalidConfigurations.test_pin_the_real_package_does_not_have)
FAIL: test_alternate_mode_the_real_pin_does_not_have (__main__.InvalidSpiConfigurations.test_alternate_mode_the_real_pin_does_not_have)
FAIL: test_pin_the_real_package_does_not_have (__main__.InvalidSpiConfigurations.test_pin_the_real_package_does_not_have)
Ran 57 tests in …s
FAILED (failures=4, errors=2)
```

- [ ] **Step 3: Generate Chip_Cfg.c and limit the port model and the generator to the chip**

`tools/gen_config.py` (7 edits):

```python id=t3-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND
        --board config/aurix/board.json --out build/aurix/gen/app [--variant SBC-A,EE-A,aurix-1]

--variant also writes Bench_Cfg.c|h: the SPI chips and board wiring of that variant set (devices/*.json).

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
=======
        --board config/aurix/board.json --out build/aurix/gen/app [--variant SBC-A,EE-A,aurix-1]

--variant also writes Bench_Cfg.c|h: the SPI chips and board wiring of that variant set (devices/*.json), and
on AURIX Chip_Cfg.c: the pins and alternate functions of the MCU on the board. With a real MCU (an MCU
variant with a chip), the Port configuration is checked against the chip's pin table.

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-2 replace=tools/gen_config.py
<<<<<<< FIND
import xml.etree.ElementTree as ET

from variants import AURIX_PORTS, VariantError, bench_c, bench_h, load_set, max_alt, pin_by_name

=======
import xml.etree.ElementTree as ET

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, load_set, max_alt, pin_by_name

>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-3 replace=tools/gen_config.py
<<<<<<< FIND
                self.error(c.path + "/PortPinId", "pin %d does not exist on this %s (lab pin ID = port * 16 + pin)" % (pid, self.flavor))
                continue
            if direction not in ("PORT_PIN_IN", "PORT_PIN_OUT"):
                self.error(c.path + "/PortPinDirection", "must be PORT_PIN_IN or PORT_PIN_OUT, got '%s'" % direction)
=======
                self.error(c.path + "/PortPinId", "pin %d does not exist on this %s (lab pin ID = port * 16 + pin)" % (pid, self.flavor))
                continue
            if self.chip and pintable.row(self.chip, pin_name(self.flavor, pid)) is None:
                t = pintable.load(self.chip)
                self.error(c.path + "/PortPinId", "%s (PortPinId %d) does not exist on the %s %s (devices/mcu/pins/%s.json)" % (
                    pin_name(self.flavor, pid), pid, t["doc"].split()[0], t["package"], self.chip))
                continue
            if direction not in ("PORT_PIN_IN", "PORT_PIN_OUT"):
                self.error(c.path + "/PortPinDirection", "must be PORT_PIN_IN or PORT_PIN_OUT, got '%s'" % direction)
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-4 replace=tools/gen_config.py
<<<<<<< FIND
                    ok = False
                    continue
                if v > max_alt(self.flavor, pid):
                    self.error(c.path + "/PortPinMode", "%s does not support %s (lab pin capabilities: up to ALT%d)" % (
                        pin_name(self.flavor, pid), m, max_alt(self.flavor, pid)))
=======
                    ok = False
                    continue
                if self.chip:
                    name = pin_name(self.flavor, pid)
                    funcs = pintable.alts(self.chip, name)
                    if v and v not in funcs:
                        self.error(c.path + "/PortPinMode", "%s has no ALT%d (%s: %s)" % (
                            name, v, pintable.cite(self.chip, name),
                            ", ".join("O%d %s" % (n, f) for n, f in sorted(funcs.items())) or "no output functions"))
                        ok = False
                elif v > max_alt(self.flavor, pid):
                    self.error(c.path + "/PortPinMode", "%s does not support %s (lab pin capabilities: up to ALT%d)" % (
                        pin_name(self.flavor, pid), m, max_alt(self.flavor, pid)))
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-5 replace=tools/gen_config.py
<<<<<<< FIND
            return
        self.mcu, self.port_pins = [], {}
        for name in ("Mcu", "Port", "Dio", "Gpt", "Spi"):
            if name not in modules:
=======
            return
        self.mcu, self.port_pins = [], {}
        self.chip, self.vs = None, None
        if self.variant is not None:
            try:
                self.vs = load_set(self.variant)
                self.chip = self.vs["mcu"].get("chip") if self.vs["flavor"] == self.flavor else None
            except VariantError:
                pass   # gen_bench reports it
        for name in ("Mcu", "Port", "Dio", "Gpt", "Spi"):
            if name not in modules:
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-6 replace=tools/gen_config.py
<<<<<<< FIND
    def gen_bench(self):
        try:
            vs = load_set(self.variant)
        except VariantError as e:
            for line in str(e).splitlines():
=======
    def gen_bench(self):
        try:
            vs = self.vs or load_set(self.variant)
        except VariantError as e:
            for line in str(e).splitlines():
>>>>>>> REPLACE
```

```python id=t3-tools-gen-config-py-7 replace=tools/gen_config.py
<<<<<<< FIND
        self.files["Bench_Cfg.h"] = bench_h(vs)
        self.files["Bench_Cfg.c"] = bench_c(vs)


=======
        self.files["Bench_Cfg.h"] = bench_h(vs)
        self.files["Bench_Cfg.c"] = bench_c(vs)
        if self.flavor == "aurix":
            self.files["Chip_Cfg.c"] = chip_c(vs["mcu"])


def chip_c(mcu):
    """Chip_Cfg.c: the Vmcu_AurixChip of an AURIX MCU variant: its chip's pins and ALT functions from the pin
    table, or (variant without a chip) every pin of the lab's ports with the lab's ALT limits."""
    chip = mcu.get("chip")
    rows = []
    for port in AURIX_PORTS:
        if chip:
            idx = pintable.load(chip)["ports"].get("P%02d" % port, [])
            alts = [sum(1 << n for n in pintable.alts(chip, "P%02d.%d" % (port, i))) if i in idx else 0 for i in range(16)]
        else:
            idx = list(range(16))
            alts = [sum(1 << n for n in range(1, max_alt("aurix", port * 16 + i) + 1)) for i in range(16)]
        rows.append((port, sum(1 << i for i in idx), alts))
    src = "devices/mcu/pins/%s.json" % chip if chip else "the lab's pin limits (MCU variant %s has no chip)" % mcu["name"]
    c = "/* Chip_Cfg.c - generated by tools/gen_config.py from %s. Do not edit. */\n" % src
    c += '#include "vmcu.h"\n\nconst Vmcu_AurixChip Vmcu_AurixChipPins = {\n    "%s",\n' % (chip or "lab")
    c += "    { %s },   /* pins of %s */\n" % (", ".join("0x%04Xu" % m for _, m, _ in rows), ", ".join("P%02d" % p for p, _, _ in rows))
    c += "    {   /* ALTn bits of each pin */\n"
    c += "".join("        { %s },   /* P%02d */\n" % (", ".join("0x%02Xu" % a for a in alts), p) for p, _, alts in rows)
    c += "    },\n};\n"
    return c


>>>>>>> REPLACE
```

`vmcu/aurix/aurix.c` (7 edits):

```c id=t3-vmcu-aurix-aurix-c-1 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
static uint32_t s_sysHz;         /* effective fSOURCE */
static uint32_t s_stmHz;         /* effective fSTM */

Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber)
=======
static uint32_t s_sysHz;         /* effective fSOURCE */
static uint32_t s_stmHz;         /* effective fSTM */
static uint16_t s_warnedPin[VMCU_NUM_PORTS];   /* a write to a missing pin was reported */
static uint16_t s_warnedAlt[VMCU_NUM_PORTS];   /* an ALT the pin lacks was reported */

static int pin_exists(int pi, unsigned idx) { return (Vmcu_AurixChipPins.pins[pi] >> idx) & 1u; }
static int pin_has_alt(int pi, unsigned idx, unsigned alt) { return alt == 0u || ((Vmcu_AurixChipPins.alts[pi][idx] >> alt) & 1u); }

Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber)
>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-2 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
    memset(&Vmcu_AurixScu, 0, sizeof Vmcu_AurixScu);
    memset(s_stm, 0, sizeof s_stm);
    SCU->OSCCON = VMCU_FOSC_HZ / 1000000u;     /* shows 20 (MHz) */
    SCU->CCUCON0 = 1u << SCU_CCUCON0_STMDIV_SHIFT;
=======
    memset(&Vmcu_AurixScu, 0, sizeof Vmcu_AurixScu);
    memset(s_stm, 0, sizeof s_stm);
    memset(s_warnedPin, 0, sizeof s_warnedPin);
    memset(s_warnedAlt, 0, sizeof s_warnedAlt);
    SCU->OSCCON = VMCU_FOSC_HZ / 1000000u;     /* shows 20 (MHz) */
    SCU->CCUCON0 = 1u << SCU_CCUCON0_STMDIV_SHIFT;
>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-3 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
    uint8_t idx = VMCU_PIN_INDEX(pin);
    uint32_t pc;
    if (p == NULL) return 0;
    pc = (p->IOCR[PORT_IOCR_INDEX(idx)] >> PORT_IOCR_PC_SHIFT(idx)) & 0x1Fu;
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = 1u;
    if (pc & PORT_PC_OUTPUT) {
        cfg->isOutput = 1u;
        cfg->openDrain = (pc & PORT_PC_OPENDRAIN) ? 1u : 0u;
        cfg->mode = (uint8_t)(pc & PORT_PC_ALT_MASK);
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)((p->OUT >> idx) & 1u) : 0u;
    } else {
=======
    uint8_t idx = VMCU_PIN_INDEX(pin);
    uint32_t pc;
    if (p == NULL || !pin_exists((int)(p - Vmcu_AurixPorts), idx)) return 0;
    pc = (p->IOCR[PORT_IOCR_INDEX(idx)] >> PORT_IOCR_PC_SHIFT(idx)) & 0x1Fu;
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = 1u;
    if (pc & PORT_PC_OUTPUT) {
        cfg->mode = (uint8_t)(pc & PORT_PC_ALT_MASK);
        cfg->isOutput = pin_has_alt((int)(p - Vmcu_AurixPorts), idx, cfg->mode) ? 1u : 0u;   /* no such ALTn: the driver stays off */
        cfg->openDrain = (pc & PORT_PC_OPENDRAIN) ? 1u : 0u;
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)((p->OUT >> idx) & 1u) : 0u;
    } else {
>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-4 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
    unsigned port, idx;
    if (sscanf(name, "P%u.%u", &port, &idx) != 2 || idx > 15u || port > 255u || Vmcu_AurixPort((uint8_t)port) == NULL) return -1;
    return (int)VMCU_PIN_ID(port, idx);
}
=======
    unsigned port, idx;
    if (sscanf(name, "P%u.%u", &port, &idx) != 2 || idx > 15u || port > 255u || Vmcu_AurixPort((uint8_t)port) == NULL) return -1;
    if (!pin_exists((int)(Vmcu_AurixPort((uint8_t)port) - Vmcu_AurixPorts), idx)) return -1;
    return (int)VMCU_PIN_ID(port, idx);
}
>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-5 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
            unsigned i;
            for (i = 0u; i < 16u; i++)
                if (Vmcu_PinLevel(VMCU_PIN_ID(Vmcu_AurixPortNumbers[pi], i))) v |= 1u << i;
            p->IN = v;
        }
=======
            unsigned i;
            for (i = 0u; i < 16u; i++)
                if (pin_exists(pi, i) && Vmcu_PinLevel(VMCU_PIN_ID(Vmcu_AurixPortNumbers[pi], i))) v |= 1u << i;
            p->IN = v;
        }
>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-6 replace=vmcu/aurix/aurix.c
<<<<<<< FIND

/* ---------------------------------------------------------------- register writes */
static void check_pc_codes(uint32_t iocr, int pi, unsigned reg)
{
    unsigned k;
    for (k = 0u; k < 4u; k++) {
        uint32_t pc = (iocr >> (3u + 8u * k)) & 0x1Fu;
        if (pc > PORT_PC_INPUT_PULLUP && pc < PORT_PC_OUTPUT)
            Vmcu_Warn("P%02u.%u: PCx code 0x%02X is not modelled (input codes 0x00-0x02, output codes 0x10-0x1F): treated as input, no pull",
                      (unsigned)Vmcu_AurixPortNumbers[pi], reg * 4u + k, (unsigned)pc);
    }
}

=======

/* ---------------------------------------------------------------- register writes */
/* the IOCR value as the port keeps it: the bits of a pin the package does not have stay 0 */
static uint32_t check_pc_codes(uint32_t iocr, int pi, unsigned reg)
{
    unsigned k;
    for (k = 0u; k < 4u; k++) {
        unsigned idx = reg * 4u + k;
        uint32_t pc = (iocr >> (3u + 8u * k)) & 0x1Fu;
        if (!pin_exists(pi, idx)) {
            if (pc != 0u && !(s_warnedPin[pi] & (1u << idx))) {
                s_warnedPin[pi] |= (uint16_t)(1u << idx);
                Vmcu_Warn("P%02u.%u does not exist on the %s: its IOCR bits are ignored", (unsigned)Vmcu_AurixPortNumbers[pi], idx,
                          Vmcu_AurixChipPins.name);
            }
            iocr &= ~(0xFFu << (8u * k));
            continue;
        }
        if (pc > PORT_PC_INPUT_PULLUP && pc < PORT_PC_OUTPUT)
            Vmcu_Warn("P%02u.%u: PCx code 0x%02X is not modelled (input codes 0x00-0x02, output codes 0x10-0x1F): treated as input, no pull",
                      (unsigned)Vmcu_AurixPortNumbers[pi], idx, (unsigned)pc);
        if ((pc & PORT_PC_OUTPUT) && !pin_has_alt(pi, idx, pc & PORT_PC_ALT_MASK) && !(s_warnedAlt[pi] & (1u << idx))) {
            s_warnedAlt[pi] |= (uint16_t)(1u << idx);
            Vmcu_Warn("P%02u.%u has no ALT%u on the %s (see its pin table): the pin drives nothing", (unsigned)Vmcu_AurixPortNumbers[pi],
                      idx, (unsigned)(pc & PORT_PC_ALT_MASK), Vmcu_AurixChipPins.name);
        }
    }
    return iocr;
}

>>>>>>> REPLACE
```

```c id=t3-vmcu-aurix-aurix-c-7 replace=vmcu/aurix/aurix.c
<<<<<<< FIND
        if (off == offsetof(Vmcu_PortRegs, OMR)) {
            uint32_t set = v & 0xFFFFu, clr = v >> 16, tog = set & clr;
            p->OUT = ((p->OUT | (set & ~tog)) & ~(clr & ~tog)) ^ tog;
            p->OMR = 0u;
        } else if (off == offsetof(Vmcu_PortRegs, IN)) {
            Vmcu_Warn("write to read-only P%02u_IN ignored", (unsigned)Vmcu_AurixPortNumbers[pi]);
        } else if (off == offsetof(Vmcu_PortRegs, OUT)) {
            p->OUT = v & 0xFFFFu;
        } else {
            *(volatile uint32_t *)addr = v;
            check_pc_codes(v, pi, (unsigned)((off - offsetof(Vmcu_PortRegs, IOCR)) / 4u));
        }
        return;
=======
        if (off == offsetof(Vmcu_PortRegs, OMR)) {
            uint32_t set = v & 0xFFFFu, clr = v >> 16, tog = set & clr;
            p->OUT = (((p->OUT | (set & ~tog)) & ~(clr & ~tog)) ^ tog) & Vmcu_AurixChipPins.pins[pi];
            p->OMR = 0u;
        } else if (off == offsetof(Vmcu_PortRegs, IN)) {
            Vmcu_Warn("write to read-only P%02u_IN ignored", (unsigned)Vmcu_AurixPortNumbers[pi]);
        } else if (off == offsetof(Vmcu_PortRegs, OUT)) {
            p->OUT = v & Vmcu_AurixChipPins.pins[pi];
        } else {
            *(volatile uint32_t *)addr = check_pc_codes(v, pi, (unsigned)((off - offsetof(Vmcu_PortRegs, IOCR)) / 4u));
        }
        return;
>>>>>>> REPLACE
```

`vmcu/aurix/regs.h` (1 edit):

```c id=t3-vmcu-aurix-regs-h-1 replace=vmcu/aurix/regs.h
<<<<<<< FIND
extern const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS];
Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber);   /* NULL if the port is not modelled */

#define P00 (&Vmcu_AurixPorts[0])
=======
extern const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS];
Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber);   /* NULL if the port is not modelled */

/* The pins and alternate functions of the chip on the board (generated Chip_Cfg.c, from the MCU variant:
 * the chip's pin table, or the lab's own limits for a variant without a chip). A pin the package does not
 * have reads 0 and ignores writes; an output function ALTn the pin does not have drives nothing. */
typedef struct {
    const char *name;                        /* "tc36x", or "lab" */
    uint16_t    pins[VMCU_NUM_PORTS];        /* bit i: pin i of the port exists */
    uint8_t     alts[VMCU_NUM_PORTS][16];    /* bit n: the pin has the output function ALTn (n = 1..7) */
} Vmcu_AurixChip;
extern const Vmcu_AurixChip Vmcu_AurixChipPins;

#define P00 (&Vmcu_AurixPorts[0])
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t3-tools-gen-config-py-1 t3-tools-gen-config-py-2 t3-tools-gen-config-py-3 t3-tools-gen-config-py-4 t3-tools-gen-config-py-5 t3-tools-gen-config-py-6 t3-tools-gen-config-py-7 t3-vmcu-aurix-aurix-c-1
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t3-vmcu-aurix-aurix-c-2 t3-vmcu-aurix-aurix-c-3 t3-vmcu-aurix-aurix-c-4 t3-vmcu-aurix-aurix-c-5 t3-vmcu-aurix-aurix-c-6 t3-vmcu-aurix-aurix-c-7 t3-vmcu-aurix-regs-h-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
RESULT (aurix, reference): 295/295 passed
```

Run: `python tests/test_gen.py`
Expected:

```text
Ran 57 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 426/426 passed` and `RESULT (spc58, reference): 425/425 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_gen.py tests/test_vmcu_aurix.c tools/gen_config.py vmcu/aurix/aurix.c vmcu/aurix/regs.h
git commit -m "feat(mcal-lab): AURIX port model on the chip's real pins" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: L9966 side-pin nets and a switch sensor on the real board

**Files:**
- Create: `vmcu/board.h`, `vmcu/board.c`
- Modify: `vmcu/vmcu.h`, `vmcu/vmcu.c`, `tests/spi_test.h`, `tools/variants.py`, `tools/datasheet.py`
- Test: `tests/test_board_aurix.c`, `tests/test_variants.py`

**Interfaces:**
- Consumes: the R2 L9966 model (`DevL9966_Init`, `DevL9966_SetRst`, `DevL9966_SetSync`, `DevL9966_Int`, `DevL9966_SetIo`, `L9966_IO_OPEN/VOLTAGE/RESISTOR`, the slave's `nextEvent` / `processEvent`); Task 2's format-2 board.
- Produces: in `vmcu.h`: `VMCU_NET_L9966_RST` (0), `VMCU_NET_L9966_SYNC` (1), `VMCU_NET_L9966_INT` (2); `Vmcu_BoardNet { uint16_t pin; uint8_t kind; uint8_t chips; const char *name; }` (bit n of `chips` = L9966 n); `VMCU_SENSOR_SWITCH` (0); `Vmcu_BoardSensor { const char *name; uint8_t chip, io, kind, arg; int32_t value; }` (switch: `arg` 1 = to BAT, `value` 1 = closed); `VMCU_L9966_MAX` (3); `Vmcu_ChipBoard { uint8_t l9966Count; uint8_t ctrlCfgHigh[3]; const Vmcu_BoardNet *nets; uint8_t netCount; const Vmcu_BoardSensor *sensors; uint8_t sensorCount; }`; `Vmcu_SpiBench.chips` (last field, NULL = none); `int Board_SetSensor(const char *name, int32_t value)`. In `board.h` (vmcu-internal): `Board_Reset`, `Board_PinsChanged`, `Board_PadLevel(pin, &level)`, `Board_NextEvent`, `Board_ProcessEvent(t)`, `Board_Chip(idx)` (tests). In `variants`: `L9966_NAMES`, `chip_nets(mcu) -> [(net, pin, "RST"|"SYNC"|"INT", [chips])]`, `chip_board_c(mcu)`; `bench_c` ends every bench with `&s_chips,` or `NULL,   /* no chips beside the bench */`.

`Vmcu_Reset` calls `Board_Reset` after the bench; `Vmcu_PinsChanged` first calls `Board_PinsChanged` (events on or off), so a chip input follows every register write; `pad_state` asks `Board_PadLevel` before the pad's own pull; the event loop takes `Board_NextEvent` into its minimum and calls `Board_ProcessEvent`, which re-evaluates the pins when an INT level changed.

- [ ] **Step 1: Write the failing tests**

`tests/test_board_aurix.c`:

```c id=t4-tests-test-board-aurix-c create=tests/test_board_aurix.c
/* test_board_aurix.c - step 0: the chips beside the SPI bench (vmcu/board.c). Three L9966 wired to P33 pins:
 * RST_AB on P33.0 (L9966 0 and 1), RST_C on P33.1, SYNC on P33.2 (all three), INT on P33.3, P33.5, P33.6;
 * a switch to BAT on L9966 0 IO3. The chips are not on the SPI wire unless a test puts one there. */
#include "spi_test.h"
#include "board.h"
#include "dev_l9966.h"
#include <string.h>

#define US 1000ull
#define RST_AB VMCU_PIN_ID(33u, 0u)
#define RST_C  VMCU_PIN_ID(33u, 1u)
#define SYNC   VMCU_PIN_ID(33u, 2u)
#define INT_A  VMCU_PIN_ID(33u, 3u)
#define INT_B  VMCU_PIN_ID(33u, 5u)

static const Vmcu_BoardNet s_nets[] = {
    { RST_AB, VMCU_NET_L9966_RST, 0x3u, "L9966_RST_AB" },
    { RST_C, VMCU_NET_L9966_RST, 0x4u, "L9966_RST_C" },
    { SYNC, VMCU_NET_L9966_SYNC, 0x7u, "L9966_SYNC" },
    { INT_A, VMCU_NET_L9966_INT, 0x1u, "L9966_INT_A" },
    { INT_B, VMCU_NET_L9966_INT, 0x2u, "L9966_INT_B" },
    { VMCU_PIN_ID(33u, 6u), VMCU_NET_L9966_INT, 0x4u, "L9966_INT_C" },
};
static const Vmcu_BoardSensor s_sensors[] = {
    { "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0 },
};
static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 1u };
static Vmcu_SpiBench s_bench;

static void setup(void)
{
    s_bench = SpiTest_Bench;
    s_bench.chips = &s_chips;
    Vmcu_SetBoard(NULL, 0u);
    Vmcu_SetSpiBench(&s_bench);
    Vmcu_Reset();
}

static void set_pc(Vmcu_PortRegs *p, unsigned pin, uint32_t code)
{
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(pin)], PORT_IOCR_PC_MASK(pin), code << PORT_IOCR_PC_SHIFT(pin));
}

static void drive(unsigned pin, int level)
{
    VMCU_WRITE32(P33->OMR, level ? PORT_OMR_PS(pin) : PORT_OMR_PCL(pin));
    set_pc(P33, pin, PORT_PC_OUTPUT);
}

static void chips_wait_in_wake_with_rst_pulled_down(void)
{
    EXPECT_EQ(Vmcu_PinState(RST_AB), 0);             /* input, no pull: the board's 10 kOhm pull-down */
    EXPECT_EQ(Vmcu_PinState(SYNC), 0);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_WAKE);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_WAKE);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_shared_rst_releases_both_chips(void)
{
    drive(0u, 1);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_INIT);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_INIT);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_WAKE);   /* RST_C is still low */
    Vmcu_RunFor(200u * US);                          /* PB time 160 us at reset (WAK_CONFIG) */
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_NORMAL);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_NORMAL);
    drive(0u, 0);
    EXPECT_EQ(DevL9966_Mode(0u), L9966_MODE_RST_ACTIVE);
    EXPECT_EQ(DevL9966_Mode(1u), L9966_MODE_RST_ACTIVE);
}

static void a_released_rst_pin_falls_back_to_the_pull_down(void)
{
    drive(1u, 1);
    Vmcu_RunFor(200u * US);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_NORMAL);
    set_pc(P33, 1u, PORT_PC_INPUT_PULLUP);           /* the board's 10 kOhm wins over the pad's weak pull-up */
    EXPECT_EQ(Vmcu_PinState(RST_C), 0);
    EXPECT_EQ(DevL9966_Mode(2u), L9966_MODE_RST_ACTIVE);
}

static void int_lines_idle_high_through_the_pull_up(void)
{
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
    EXPECT_EQ(Vmcu_PinLevel(INT_B), 1);
    EXPECT_EQ((int)((VMCU_READ32(P33->IN) >> 3) & 1u), 1);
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
    for (b = 0u; b < 16u; b++) n += (ins >> b) & 1u;
    if (!(n & 1u)) ins |= 1u;                        /* PAR_MOSI_INSTR: odd parity */
    for (n = 0u, b = 0u; b < 15u; b++) n += (d >> b) & 1u;
    if (!(n & 1u)) d |= 0x8000u;                     /* PAR_MOSI_DATA */
    memset(&f, 0, sizeof f);
    f.cs = 1u; f.cpha = 1u; f.bits = 32u; f.csDriven = 1u; f.csIdleHigh = 1u; f.misoRouted = 1u;
    f.halfPeriodNs = 100u; f.leadNs = 300u; f.trailNs = 100u;
    f.startNs = Vmcu_Now();
    f.mosi = ((uint32_t)ins << 16) | d;
    Vmcu_RunFor(SpiWire_Duration(&f));
    (void)SpiWire_Transfer(&f);
    Vmcu_RunFor(45u * US);                           /* the conversion takes 41.5 us */
    EXPECT_EQ(Vmcu_PinState(INT_A), 0);
    EXPECT_EQ((int)((VMCU_READ32(P33->IN) >> 3) & 1u), 0);
    EXPECT_EQ(Vmcu_PinState(INT_B), 1);
    Vmcu_RunFor(15u * US);
    EXPECT_EQ(Vmcu_PinState(INT_A), 1);
}

static void sync_reaches_every_chip(void)
{
    drive(0u, 1);
    drive(1u, 1);
    Vmcu_RunFor(200u * US);
    drive(2u, 1);
    Vmcu_RunFor(10u * US);                           /* past the 4.7 us glitch filter */
    EXPECT_EQ(Vmcu_PinState(SYNC), 1);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void a_switch_sensor_drives_its_io_pin(void)
{
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);         /* open at reset */
    EXPECT_EQ(Board_SetSensor("BrakeSw", 1), 1);
    EXPECT_EQ(DevL9966_IoMv(0u, 3u), 12000u);        /* closed to BAT */
    EXPECT_EQ(Board_SetSensor("BrakeSw", 0), 1);
    EXPECT_TRUE(DevL9966_IoMv(0u, 3u) != 12000u);
    EXPECT_EQ(Board_SetSensor("NoSuchSensor", 1), 0);
}

static void a_bench_without_chips_has_no_board(void)
{
    Vmcu_SetSpiBench(&SpiTest_Bench);
    Vmcu_Reset();
    EXPECT_TRUE(Board_Chip(0u) == NULL);
    EXPECT_EQ(Board_SetSensor("BrakeSw", 1), 0);
    EXPECT_EQ(Board_NextEvent(), UINT64_MAX);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, chips_wait_in_wake_with_rst_pulled_down),
    TLIB_CASE(0, a_shared_rst_releases_both_chips),
    TLIB_CASE(0, a_released_rst_pin_falls_back_to_the_pull_down),
    TLIB_CASE(0, int_lines_idle_high_through_the_pull_up),
    TLIB_CASE(0, an_int_pulse_shows_on_the_mcu_pin_while_it_lasts),
    TLIB_CASE(0, sync_reaches_every_chip),
    TLIB_CASE(0, a_switch_sensor_drives_its_io_pin),
    TLIB_CASE(0, a_bench_without_chips_has_no_board),
};

const Tlib_Suite Suite_Board = { "Board", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/test_variants.py` (1 edit):

```python id=t4-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
        self.assertIn("{ 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },", c)

    def test_crc_variant_and_swapped_chip_selects(self):
=======
        self.assertIn("{ 0u, 1u, 16u, 0u, 0x00u, 0x00u, 0xA1u, 3u, 4000000u, 250u, 250u, 1000u, 10000u, 30000u },", c)
        self.assertIn("{ 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },", c)

    def test_chips_beside_the_bench(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        # P33.0 = 33 * 16 + 0 = 528: RST of L9966 A and B; SYNC to all three; one INT each
        for want in ('{ 528u, VMCU_NET_L9966_RST, 0x3u, "L9966_RST_AB" },   /* P33.0 */',
                     '{ 529u, VMCU_NET_L9966_RST, 0x4u, "L9966_RST_C" },   /* P33.1 */',
                     '{ 530u, VMCU_NET_L9966_SYNC, 0x7u, "L9966_SYNC" },   /* P33.2 */',
                     '{ 531u, VMCU_NET_L9966_INT, 0x1u, "L9966_INT_A" },   /* P33.3 */',
                     '{ 534u, VMCU_NET_L9966_INT, 0x4u, "L9966_INT_C" },   /* P33.6 */',
                     '{ "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0 },   /* L9966 A IO3, switch to BAT, open at reset */',
                     "static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 1u };   /* CTRL_CFG LOW, HIGH, OPEN */",
                     "    &s_chips,\n};"):
            self.assertIn(want, c)

    def test_board_without_sensors(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        vs["mcu"]["board"]["sensors"] = []
        self.assertIn("s_nets, 6u, NULL, 0u };", variants.bench_c(vs))

    def test_lab_board_has_no_chips(self):
        self.assertIn("    NULL,   /* no chips beside the bench */\n};", variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-2")))

    def test_crc_variant_and_swapped_chip_selects(self):
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t4-tests-test-board-aurix-c t4-tests-test-variants-py-1
```

- [ ] **Step 2: Run the tests to see them fail**

The board header and the chip board do not exist yet:

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
D:\Embedded\AUTOSAR\06_mcal_lab\tests\test_board_aurix.c:5:10: fatal error: 'board.h' file not found
1 error generated.
```

Run: `python tests/test_variants.py`
Expected (then):

```text
FAIL: test_board_without_sensors (__main__.BenchFile.test_board_without_sensors)
FAIL: test_chips_beside_the_bench (__main__.BenchFile.test_chips_beside_the_bench)
FAIL: test_lab_board_has_no_chips (__main__.BenchFile.test_lab_board_has_no_chips)
Ran 50 tests in …s
FAILED (failures=3)
```

- [ ] **Step 3: Add the chip board to the model and to Bench_Cfg.c**

`tests/spi_test.h` (1 edit):

```c id=t4-tests-spi-test-h-1 replace=tests/spi_test.h
<<<<<<< FIND
    { 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },
    1u,
};

=======
    { 2u, 32u, 8192u, 5000000u, 5000000u, 100u, 100u, 100u },
    1u,
    NULL,
};

>>>>>>> REPLACE
```

`tools/datasheet.py` (2 edits):

```python id=t4-tools-datasheet-py-1 replace=tools/datasheet.py
<<<<<<< FIND
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pintable  # noqa: E402
from variants import VariantError, load_set, number, pin_by_name, pin_text  # noqa: E402

CSS = """
=======
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pintable  # noqa: E402
from variants import L9966_NAMES, VariantError, chip_nets, load_set, number, pin_by_name, pin_text  # noqa: E402

CSS = """
>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-2 replace=tools/datasheet.py
<<<<<<< FIND


L9966_NAMES = "ABC"


def side_nets(vs):
    """[(net, MCU pin, direction, chip pins, board resistor)] of the chips' side pins on a format-2 board."""
    side = vs["mcu"]["board"]["pins"]
    rst = {}
    for i, p in enumerate(side["l9966Rst"]):
        rst.setdefault(p, []).append(i)
    nets = [("L9966_RST_%s" % "".join(L9966_NAMES[i] for i in chips), p, "out",
             ", ".join("L9966 %s RST" % L9966_NAMES[i] for i in chips), "10 kΩ to GND") for p, chips in rst.items()]
    nets.append(("L9966_SYNC", side["l9966Sync"], "out", ", ".join("L9966 %s SYNC" % n for n in L9966_NAMES), "10 kΩ to GND"))
    nets += [("L9966_INT_%s" % L9966_NAMES[i], p, "in", "L9966 %s INT" % L9966_NAMES[i], "10 kΩ to VDD")
             for i, p in enumerate(side["l9966Int"])]
    return nets


=======


def side_nets(vs):
    """[(net, MCU pin, direction, chip pins, board resistor)] of the chips' side pins on a format-2 board."""
    return [(name, p, "in" if kind == "INT" else "out", ", ".join("L9966 %s %s" % (L9966_NAMES[i], kind) for i in chips),
             "10 kΩ to VDD" if kind == "INT" else "10 kΩ to GND") for name, p, kind, chips in chip_nets(vs["mcu"])]


>>>>>>> REPLACE
```

`tools/variants.py` (3 edits):

```python id=t4-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
L9966_IO_MAX = 12                                  # sensors on IO1..IO12


=======
SENSOR_KINDS = ["switch"]                          # this version; ntc and pot follow
L9966_IO_MAX = 12                                  # sensors on IO1..IO12
L9966_NAMES = "ABC"                                # the board's names of L9966 0, 1, 2


>>>>>>> REPLACE
```

```python id=t4-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
        '#include "Bench_Cfg.h"',
        "",
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
=======
        '#include "Bench_Cfg.h"',
        "",
    ] + (chip_board_c(mcu) if "chip" in mcu else []) + [
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
>>>>>>> REPLACE
```

```python id=t4-tools-variants-py-3 replace=tools/variants.py
<<<<<<< FIND
            ee["csTrailMinNs"], ee["csIdleMinNs"]),
        "    %du,   /* the board connects the EEPROM to CS%d */" % (board["eepromCs"], board["eepromCs"]),
        "};",
        "",
    ]
    return "\n".join(lines)


=======
            ee["csTrailMinNs"], ee["csIdleMinNs"]),
        "    %du,   /* the board connects the EEPROM to CS%d */" % (board["eepromCs"], board["eepromCs"]),
        "    &s_chips," if "chip" in mcu else "    NULL,   /* no chips beside the bench */",
        "};",
        "",
    ]
    return "\n".join(lines)


def chip_nets(mcu):
    """[(net, MCU pin, kind, [L9966 indexes])] of the L9966 side pins on a format-2 board; kind RST, SYNC or INT.
    Chips that share a RST pin share one net."""
    side = mcu["board"]["pins"]
    rst = {}
    for i, p in enumerate(side["l9966Rst"]):
        rst.setdefault(p, []).append(i)
    nets = [("L9966_RST_" + "".join(L9966_NAMES[i] for i in chips), p, "RST", chips) for p, chips in rst.items()]
    nets.append(("L9966_SYNC", side["l9966Sync"], "SYNC", [0, 1, 2]))
    nets += [("L9966_INT_" + L9966_NAMES[i], p, "INT", [i]) for i, p in enumerate(side["l9966Int"])]
    return nets


def chip_board_c(mcu):
    """The C lines of the Vmcu_ChipBoard of a format-2 board (s_chips), before Bench_Config."""
    fl, b = mcu["flavor"], mcu["board"]
    nets = chip_nets(mcu)
    lines = ["/* the chips beside the bench: L9966 side-pin nets (MCU pin, kind, chips) and the sensors on their IO pins */",
             "static const Vmcu_BoardNet s_nets[] = {"]
    lines += ['    { %du, VMCU_NET_L9966_%s, 0x%Xu, "%s" },   /* %s */' % (
        pin_by_name(fl, p), kind, sum(1 << i for i in chips), name, p) for name, p, kind, chips in nets]
    lines.append("};")
    sensors = b["sensors"]
    if sensors:
        lines.append("static const Vmcu_BoardSensor s_sensors[] = {")
        lines += ['    { "%s", %du, %du, VMCU_SENSOR_SWITCH, %du, %d },   /* L9966 %s IO%d, switch to %s, %s at reset */' % (
            s["name"], s["chip"], s["io"], 1 if s["to"] == "BAT" else 0, 1 if s["closed"] else 0,
            L9966_NAMES[s["chip"]], s["io"], s["to"], "closed" if s["closed"] else "open") for s in sensors]
        lines.append("};")
    lines.append("static const Vmcu_ChipBoard s_chips = { 3u, { %s }, s_nets, %du, %s, %du };   /* CTRL_CFG %s */" % (
        ", ".join("%du" % (0 if x["ctrlCfg"] == "LOW" else 1) for x in b["l9966"]), len(nets),
        "s_sensors" if sensors else "NULL", len(sensors), ", ".join(x["ctrlCfg"] for x in b["l9966"])))
    lines.append("")
    return lines


>>>>>>> REPLACE
```

`vmcu/board.c`:

```c id=t4-vmcu-board-c create=vmcu/board.c
/* board.c - the chips beside the SPI bench: three L9966 wired to MCU pins by the nets of the bench's
 * Vmcu_ChipBoard (generated Bench_Cfg.c), and the sensors on their IO pins.
 * CHIP IN nets (RST, SYNC): the MCU pin's level, a floating pin read through the board's pull-down, goes to the chip pins.
 * CHIP OUT nets (INT): the chip's open-drain output pulls the MCU pin low; the board's pull-up makes a released line 1. */
#include "board.h"
#include "dev_l9966.h"
#include <string.h>

static const Vmcu_ChipBoard *s_cb;
static const SpiWire_Slave  *s_chip[VMCU_L9966_MAX];
static int32_t               s_value[255];          /* sensor values now */
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */

static void apply_sensor(uint8_t i)
{
    const Vmcu_BoardSensor *s = &s_cb->sensors[i];
    if (s->kind == VMCU_SENSOR_SWITCH) {
        if (!s_value[i]) DevL9966_SetIo(s->chip, s->io, L9966_IO_OPEN, 0u);
        else if (s->arg) DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, 12000u);   /* closed to BAT */
        else DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, 0u);                  /* closed to GND */
    }
}

void Board_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint8_t i;
    s_cb = b != NULL ? b->chips : NULL;
    memset(s_chip, 0, sizeof s_chip);
    if (s_cb == NULL) return;
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++) {
        s_chip[i] = DevL9966_Init(i, s_cb->ctrlCfgHigh[i]);
        s_int[i] = 1;
    }
    for (i = 0u; i < s_cb->sensorCount; i++) {
        s_value[i] = s_cb->sensors[i].value;
        apply_sensor(i);
    }
    Board_PinsChanged();
}

void Board_PinsChanged(void)
{
    uint8_t n, i;
    if (s_cb == NULL) return;
    for (n = 0u; n < s_cb->netCount; n++) {
        const Vmcu_BoardNet *net = &s_cb->nets[n];
        int level;
        if (net->kind == VMCU_NET_L9966_INT) continue;
        level = Vmcu_PinState(net->pin);
        for (i = 0u; i < VMCU_L9966_MAX; i++) {
            if (!(net->chips & (1u << i)) || s_chip[i] == NULL) continue;
            if (net->kind == VMCU_NET_L9966_RST) DevL9966_SetRst(i, level);
            else DevL9966_SetSync(i, level);
        }
    }
}

int Board_PadLevel(uint16_t pin, int *level)
{
    uint8_t n, i;
    if (s_cb == NULL) return 0;
    for (n = 0u; n < s_cb->netCount; n++) {
        const Vmcu_BoardNet *net = &s_cb->nets[n];
        if (net->pin != pin) continue;
        if (net->kind != VMCU_NET_L9966_INT) {
            *level = 0;                              /* pull-down */
            return 1;
        }
        *level = 1;                                  /* pull-up, unless the chip pulls low */
        for (i = 0u; i < VMCU_L9966_MAX; i++)
            if ((net->chips & (1u << i)) && s_chip[i] != NULL && !DevL9966_Int(i)) *level = 0;
        return 1;
    }
    return 0;
}

uint64_t Board_NextEvent(void)
{
    uint64_t e = UINT64_MAX, x;
    uint8_t i;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        if (s_chip[i] == NULL) continue;
        x = s_chip[i]->nextEvent(s_chip[i]->ctx);
        if (x < e) e = x;
    }
    return e;
}

void Board_ProcessEvent(uint64_t t)
{
    uint8_t i;
    int changed = 0;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        if (s_chip[i] == NULL || s_chip[i]->nextEvent(s_chip[i]->ctx) > t) continue;
        s_chip[i]->processEvent(s_chip[i]->ctx, t);
        if (DevL9966_Int(i) != s_int[i]) {
            s_int[i] = (int8_t)DevL9966_Int(i);
            changed = 1;
        }
    }
    if (changed) Vmcu_PinsChanged();
}

const SpiWire_Slave *Board_Chip(uint8_t idx) { return idx < VMCU_L9966_MAX ? s_chip[idx] : NULL; }

int Board_SetSensor(const char *name, int32_t value)
{
    uint8_t i;
    if (s_cb == NULL || name == NULL) return 0;
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        s_value[i] = value;
        apply_sensor(i);
        return 1;
    }
    return 0;
}
```

`vmcu/board.h`:

```c id=t4-vmcu-board-h create=vmcu/board.h
/* board.h - vmcu-internal: the chips beside the SPI bench and the nets that wire them to MCU pins (board.c). */
#ifndef BOARD_H
#define BOARD_H
#include "spi_wire.h"

void     Board_Reset(void);                        /* chips from the bench's Vmcu_ChipBoard (none if NULL) */
void     Board_PinsChanged(void);                  /* MCU pin levels -> chip input pins */
int      Board_PadLevel(uint16_t pin, int *level); /* 1 if the board sets the level of an undriven pin */
uint64_t Board_NextEvent(void);                    /* UINT64_MAX if none */
void     Board_ProcessEvent(uint64_t t);

/* tests: the chip model of L9966 idx, to put it on the wire; NULL if the board has none */
const SpiWire_Slave *Board_Chip(uint8_t idx);

#endif /* BOARD_H */
```

`vmcu/vmcu.c` (6 edits):

```c id=t4-vmcu-vmcu-c-1 replace=vmcu/vmcu.c
<<<<<<< FIND
#include "vmcu.h"
#include "spi_wire.h"
#include <stdio.h>
#include <stdarg.h>
=======
#include "vmcu.h"
#include "spi_wire.h"
#include "board.h"
#include <stdio.h>
#include <stdarg.h>
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-c-2 replace=vmcu/vmcu.c
<<<<<<< FIND
}

/* peripheral events (flavour models) and chip events (SPI bench) share one timeline */
static uint64_t next_event(void)
{
    uint64_t a = VmcuF_NextEvent(), b = SpiWire_NextEvent();
    return a < b ? a : b;
}

=======
}

/* peripheral events (flavour models), chip events (SPI bench) and the chips beside it share one timeline */
static uint64_t next_event(void)
{
    uint64_t a = VmcuF_NextEvent(), b = SpiWire_NextEvent(), c = Board_NextEvent();
    if (b < a) a = b;
    return c < a ? c : a;
}

>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-c-3 replace=vmcu/vmcu.c
<<<<<<< FIND
        VmcuF_ProcessEvent(s_now);
        SpiWire_ProcessEvent(s_now);
        emit_clock();
    }
=======
        VmcuF_ProcessEvent(s_now);
        SpiWire_ProcessEvent(s_now);
        Board_ProcessEvent(s_now);
        emit_clock();
    }
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-c-4 replace=vmcu/vmcu.c
<<<<<<< FIND
    }
    if (board_switch_level(pin, &sw)) return sw;
    if (c.pull == VMCU_PULL_UP) return 1;
    if (c.pull == VMCU_PULL_DOWN) return 0;
=======
    }
    if (board_switch_level(pin, &sw)) return sw;
    if (Board_PadLevel(pin, &sw)) return sw;   /* a chip net: the chip or the board's resistor sets it */
    if (c.pull == VMCU_PULL_UP) return 1;
    if (c.pull == VMCU_PULL_DOWN) return 0;
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-c-5 replace=vmcu/vmcu.c
<<<<<<< FIND
    uint16_t pin;
    Vmcu_PinCfg c;
    if (!s_events) return;
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
=======
    uint16_t pin;
    Vmcu_PinCfg c;
    Board_PinsChanged();   /* the chips' input pins follow the MCU pins, events or not */
    if (!s_events) return;
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-c-6 replace=vmcu/vmcu.c
<<<<<<< FIND
    VmcuF_Reset();
    SpiBench_Reset();
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
=======
    VmcuF_Reset();
    SpiBench_Reset();
    Board_Reset();
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
>>>>>>> REPLACE
```

`vmcu/vmcu.h` (2 edits):

```c id=t4-vmcu-vmcu-h-1 replace=vmcu/vmcu.h
<<<<<<< FIND
} Vmcu_EepromParams;

typedef struct {
    const char        *name;             /* variant set, e.g. "SBC-A,EE-A,aurix-1" */
=======
} Vmcu_EepromParams;

/* the chips beside the bench (real board, vmcu/board.c): nets between MCU pins and the L9966 side pins, and the
 * sensors on the L9966 IO pins. Until the switch-over the L9966s are not on the SPI wire. */
#define VMCU_NET_L9966_RST  0u   /* MCU pin -> RST of the chips in the mask; 10 kOhm pull-down on the board */
#define VMCU_NET_L9966_SYNC 1u   /* MCU pin -> SYNC of the chips in the mask; 10 kOhm pull-down on the board */
#define VMCU_NET_L9966_INT  2u   /* open-drain INT of the one chip in the mask -> MCU pin; 10 kOhm pull-up on the board */
typedef struct {
    uint16_t    pin;                     /* MCU pin ID */
    uint8_t     kind;                    /* VMCU_NET_* */
    uint8_t     chips;                   /* bit n: L9966 n */
    const char *name;                    /* e.g. "L9966_RST_AB" */
} Vmcu_BoardNet;

#define VMCU_SENSOR_SWITCH 0u   /* arg: 1 = closes to BAT, 0 = closes to GND; value: 1 = closed */
typedef struct {
    const char *name;
    uint8_t     chip, io;                /* L9966 0..2, IO 1..15 */
    uint8_t     kind;                    /* VMCU_SENSOR_* */
    uint8_t     arg;
    int32_t     value;                   /* at reset */
} Vmcu_BoardSensor;

#define VMCU_L9966_MAX 3u
typedef struct {
    uint8_t                 l9966Count;
    uint8_t                 ctrlCfgHigh[VMCU_L9966_MAX];   /* CTRL_CFG strap of each L9966 (open reads high) */
    const Vmcu_BoardNet    *nets;
    uint8_t                 netCount;
    const Vmcu_BoardSensor *sensors;
    uint8_t                 sensorCount;
} Vmcu_ChipBoard;

int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 if there is no such sensor */

typedef struct {
    const char        *name;             /* variant set, e.g. "SBC-A,EE-A,aurix-1" */
>>>>>>> REPLACE
```

```c id=t4-vmcu-vmcu-h-2 replace=vmcu/vmcu.h
<<<<<<< FIND
    Vmcu_EepromParams  eeprom;
    uint8_t            eepromCs;
} Vmcu_SpiBench;

=======
    Vmcu_EepromParams  eeprom;
    uint8_t            eepromCs;
    const Vmcu_ChipBoard *chips;         /* NULL: no chips beside the bench */
} Vmcu_SpiBench;

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t4-tests-spi-test-h-1 t4-tools-datasheet-py-1 t4-tools-datasheet-py-2 t4-tools-variants-py-1 t4-tools-variants-py-2 t4-tools-variants-py-3 t4-vmcu-board-c t4-vmcu-board-h
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t4-vmcu-vmcu-c-1 t4-vmcu-vmcu-c-2 t4-vmcu-vmcu-c-3 t4-vmcu-vmcu-c-4 t4-vmcu-vmcu-c-5 t4-vmcu-vmcu-c-6 t4-vmcu-vmcu-h-1 t4-vmcu-vmcu-h-2
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tools/build.py test --flavor aurix --ref --step 0`
Expected:

```text
RESULT (aurix, reference): 306/306 passed
```

Run: `python tests/test_variants.py`
Expected:

```text
Ran 50 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 437/437 passed` and `RESULT (spc58, reference): 428/428 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/spi_test.h tests/test_board_aurix.c tests/test_variants.py tools/datasheet.py tools/variants.py vmcu/board.c vmcu/board.h vmcu/vmcu.c vmcu/vmcu.h
git commit -m "feat(mcal-lab): L9966 side-pin nets and a switch sensor on the real board" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 5: Step 8 checks one L9966 RST/INT pair on the real board

**Files:**
- Modify: `tools/gen_config.py`, `tools/refcfg.py`, `tests/config/aurix/Mcal.arxml`, `README.md`
- Test: `tests/test_variants.py`

**Interfaces:**
- Consumes: Task 4's `chip_nets`; `spi_wiring_problems(modules, vs)`.
- Produces: `side_pin_problems(modules, port_pins, mcu) -> list` in `gen_config`, called by `spi_wiring_problems` for a variant with a chip: the first RST net (`L9966_RST_AB`, P33.0) needs a `PortPin` with `PORT_PIN_OUT`, `PORT_PIN_MODE_DIO`, `PORT_PIN_LEVEL_LOW` and a `DioChannel`; the first INT net (`L9966_INT_A`, P33.3) a `PortPin` with `PORT_PIN_IN`, `PORT_PIN_MODE_DIO`, `PortPinPull` NONE and a `DioChannel`. Fixture containers `PortContainer_L9966` (`L9966RstAB`, `L9966IntA`) and Dio port `L9966Port` (DioPortId 33, channels 0 and 3).

The full check of every side pin comes in R3a-1. A lab board (`aurix-2`, the seeds) has no L9966: its reference configuration drops the fixture's L9966 containers.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py` (1 edit):

```python id=t5-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND


def reference(spec):
    """The reference configuration of a set, read back as gen_config containers."""
=======


def dio_channel(modules, name):
    return [c for c in gen_config.walk(modules["Dio"], "DioChannel") if c.name == name][0]


class SidePinWiring(unittest.TestCase):
    """Step 8 on the real board of aurix-1: L9966_RST_AB (P33.0) and L9966_INT_A (P33.3)."""

    def check(self, change):
        m = fixture("aurix")
        change(m)
        return gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1"))

    def test_rst_must_start_low(self):
        p = self.check(lambda m: port_pin(m, "L9966RstAB").params.update(PortPinLevelValue=["PORT_PIN_LEVEL_HIGH"]))
        self.assertEqual(p, ["/EcucConfig/Port/PortConfigSet/PortContainer_L9966/L9966RstAB: PortPinLevelValue is "
                             "PORT_PIN_LEVEL_HIGH, L9966_RST_AB pin P33.0 (PortPinId 528) needs PORT_PIN_LEVEL_LOW "
                             "(the chips stay in reset until a driver releases them)"])

    def test_int_must_have_no_pull(self):
        p = self.check(lambda m: port_pin(m, "L9966IntA").params.update(PortPinPull=["UP"]))
        self.assertEqual(len(p), 1)
        self.assertIn("PortPinPull is UP, L9966_INT_A pin P33.3 (PortPinId 531) needs NONE (the board has a 10 kOhm pull-up)", p[0])

    def test_int_must_be_an_input(self):
        p = self.check(lambda m: port_pin(m, "L9966IntA").params.update(PortPinDirection=["PORT_PIN_OUT"]))
        self.assertIn("PortPinDirection is PORT_PIN_OUT, L9966_INT_A pin P33.3 (PortPinId 531) needs PORT_PIN_IN", " ".join(p))

    def test_missing_port_pin_points_to_the_board_page(self):
        p = self.check(lambda m: port_pin(m, "L9966RstAB").params.update(PortPinId=["527"]))
        self.assertIn("L9966_RST_AB pin P33.0 (PortPinId 528): no PortPin configures it (Board §4, Other chips)", p)

    def test_missing_dio_channel(self):
        p = self.check(lambda m: dio_channel(m, "L9966IntA").params.update(DioChannelId=["4"]))
        self.assertEqual(p, ["L9966_INT_A pin P33.3 (PortPinId 531): no DioChannel reads it (DioPortId 33, DioChannelId 3)"])

    def test_lab_board_needs_no_side_pins(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertFalse([x for x in p if "L9966" in x])


def reference(spec):
    """The reference configuration of a set, read back as gen_config containers."""
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t5-tests-test-variants-py-1
```

- [ ] **Step 2: Run the tests to see them fail**

The check does not look at the side pins yet:

Run: `python tests/test_variants.py`
Expected:

```text
ERROR: test_int_must_be_an_input (__main__.SidePinWiring.test_int_must_be_an_input)
ERROR: test_int_must_have_no_pull (__main__.SidePinWiring.test_int_must_have_no_pull)
ERROR: test_missing_dio_channel (__main__.SidePinWiring.test_missing_dio_channel)
ERROR: test_missing_port_pin_points_to_the_board_page (__main__.SidePinWiring.test_missing_port_pin_points_to_the_board_page)
ERROR: test_rst_must_start_low (__main__.SidePinWiring.test_rst_must_start_low)
Ran 56 tests in …s
FAILED (errors=5)
```

- [ ] **Step 3: Check the side pins, add them to the fixture, document step 8**

`README.md` (3 edits):

```markdown id=t5-readme-md-1 replace=README.md
<<<<<<< FIND
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI, CS0 and CS1 (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect` and `SpiLabModuleClockHz`. The values are on the MCU and Board datasheets (`python tools/build.py sheets`) | `config/<flavour>/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the SBC's `DEV_ID` | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
=======
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI, CS0 and CS1 (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect` and `SpiLabModuleClockHz`. On a real board (`aurix-1`) also wire the first L9966 RST net (a Dio output `PortPin`, initial level low, and its `DioChannel`) and the first INT net (a Dio input, no pull: the board has the pull-up). The values are on the MCU and Board datasheets (`python tools/build.py sheets`; the side pins are in Board §4) | `config/<flavour>/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the SBC's `DEV_ID` | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
>>>>>>> REPLACE
```

```markdown id=t5-readme-md-2 replace=README.md
<<<<<<< FIND
| Spi | `SpiGeneral`: `SpiLevelDelivered` (2), `SpiChannelBuffersAllowed` (2 = IB and EB), `SpiInterruptibleSeqAllowed`, `SpiHwStatusApi`, `SpiCancelApi`. `SpiDriver`: lab `SpiLabModuleClockHz`, lab `SpiLabMisoSelect`, then `SpiExternalDevice` (`SpiHwUnit`, `SpiCsIdentifier` CS0/CS1, `SpiBaudrate`, `SpiCsPolarity`, `SpiDataShiftEdge`, `SpiShiftClockIdleLevel`, `SpiEnableCs`, `SpiTimeClk2Cs`, lab `SpiLabTimeCs2ClkNs`, lab `SpiLabTimeCsIdleNs`), `SpiChannel` (`SpiChannelId`, `SpiChannelType` IB/EB, `SpiDataWidth`, `SpiDefaultData`, `SpiTransferStart`, `SpiIbNBuffers` or `SpiEbMaxLength`), `SpiJob` (`SpiJobId`, `SpiJobPriority` 0..3, `SpiDeviceAssignment`, `SpiChannelAssignment` repeated in order, `SpiJobEndNotification`), `SpiSequence` (`SpiSequenceId`, `SpiInterruptibleSequence`, `SpiJobAssignment` repeated in order, `SpiSeqEndNotification`) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: AURIX P00 and P33 pins have ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.
=======
| Spi | `SpiGeneral`: `SpiLevelDelivered` (2), `SpiChannelBuffersAllowed` (2 = IB and EB), `SpiInterruptibleSeqAllowed`, `SpiHwStatusApi`, `SpiCancelApi`. `SpiDriver`: lab `SpiLabModuleClockHz`, lab `SpiLabMisoSelect`, then `SpiExternalDevice` (`SpiHwUnit`, `SpiCsIdentifier` CS0/CS1, `SpiBaudrate`, `SpiCsPolarity`, `SpiDataShiftEdge`, `SpiShiftClockIdleLevel`, `SpiEnableCs`, `SpiTimeClk2Cs`, lab `SpiLabTimeCs2ClkNs`, lab `SpiLabTimeCsIdleNs`), `SpiChannel` (`SpiChannelId`, `SpiChannelType` IB/EB, `SpiDataWidth`, `SpiDefaultData`, `SpiTransferStart`, `SpiIbNBuffers` or `SpiEbMaxLength`), `SpiJob` (`SpiJobId`, `SpiJobPriority` 0..3, `SpiDeviceAssignment`, `SpiChannelAssignment` repeated in order, `SpiJobEndNotification`), `SpiSequence` (`SpiSequenceId`, `SpiInterruptibleSequence`, `SpiJobAssignment` repeated in order, `SpiSeqEndNotification`) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: on a real-chip MCU variant (`aurix-1`, TC36x) only the pins of the chip's package exist and each has the ALT functions of its data-sheet row (`devices/mcu/pins/tc36x.json`); other AURIX variants have P00 and P33 pins with ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.
>>>>>>> REPLACE
```

```markdown id=t5-readme-md-3 replace=README.md
<<<<<<< FIND
For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; and a module clock or MISO select out of range.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

**Random sets.** `--seed N` (with `--flavor`) draws a whole set, `seed:N:<flavour>`, from the ranges of the shipped files: SPI mode, frame size and CRC, maximum SCLK and CS times of both chips, the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).
=======
For Spi the generator turns `SpiBaudrate` and the CS times into the unit's prescalers (DSPI `CTAR` fields; QSPI `ECON` and `BACON` delays), choosing the fastest SCLK not above the request and the shortest delays not below it, and writes `Spi_Cfg.h` (`SpiConf_SpiChannel_<Name>`, `SpiConf_SpiJob_<Name>`, `SpiConf_SpiSequence_<Name>`) and `Spi_PBcfg.c`. It stops for: a level other than 2; channel, job or sequence IDs that are not 0..n−1; a `SpiHwUnit` other than the chip's unit; a data width the unit cannot send (DSPI 4..16 or 20..32, QSPI 2..32); default data wider than the frame; IB channels that need more than 64 buffer elements together; a job priority outside 0..3; a missing reference or one to the wrong kind of container; a job twice in one sequence; an interruptible sequence when `SpiInterruptibleSeqAllowed` is false; a notification without a function name; a baud rate that cannot be reached within 50 %; a CS time longer than the DSPI can delay; and a module clock or MISO select out of range.

**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `aurix-1` is a real board: a TC36x whose pins come from its data sheet, with a TCAN2451 and three L9966 beside the bench; until the switch-over only the L9966 side pins (RST, SYNC, INT) and a switch on an L9966 IO pin are wired. `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

**Random sets.** `--seed N` (with `--flavor`) draws a whole set, `seed:N:<flavour>`, from the ranges of the shipped files: SPI mode, frame size and CRC, maximum SCLK and CS times of both chips, the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).
>>>>>>> REPLACE
```

`tests/config/aurix/Mcal.arxml` (2 edits):

```xml id=t5-tests-config-aurix-mcal-arxml-1 replace=tests/config/aurix/Mcal.arxml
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
                  <SHORT-NAME>PortContainer_L9966</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>L9966RstAB</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>528</VALUE>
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
                      <SHORT-NAME>L9966IntA</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>531</VALUE>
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
                          <VALUE>NONE</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
>>>>>>> REPLACE
```

```xml id=t5-tests-config-aurix-mcal-arxml-2 replace=tests/config/aurix/Mcal.arxml
<<<<<<< FIND
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>BusPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
=======
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>L9966Port</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>33</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>L9966RstAB</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>0</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>L9966IntA</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>3</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>BusPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
>>>>>>> REPLACE
```

`tools/gen_config.py` (2 edits):

```python id=t5-tools-gen-config-py-1 replace=tools/gen_config.py
<<<<<<< FIND

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, load_set, max_alt, pin_by_name

# ----------------------------------------------------------------------------- flavour data
=======

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, chip_nets, load_set, max_alt, pin_by_name

# ----------------------------------------------------------------------------- flavour data
>>>>>>> REPLACE
```

```python id=t5-tools-gen-config-py-2 replace=tools/gen_config.py
<<<<<<< FIND
        if got != str(want):
            problems.append("%s/%s: %s, %s needs %d" % (drv.path, param, got, mcu["name"], want))
    return problems

=======
        if got != str(want):
            problems.append("%s/%s: %s, %s needs %d" % (drv.path, param, got, mcu["name"], want))
    if "chip" in mcu:
        problems += side_pin_problems(modules, port_pins, mcu)
    return problems


def side_pin_problems(modules, port_pins, mcu):
    """Step 8 on a real board: the first L9966 RST net is a Dio output that starts low (the chips stay in reset
    until a driver releases them), the first INT net a Dio input without a pull (the board has the pull-up)."""
    fl, problems = mcu["flavor"], []
    channels = set()
    if "Dio" in modules:
        for pc in walk(modules["Dio"], "DioPort"):
            for cc in pc.children("DioChannel"):
                try:
                    channels.add(int(pc.value("DioPortId"), 0) * 16 + int(cc.value("DioChannelId"), 0))
                except (ValueError, AttributeError, KeyError):
                    pass   # the generator reports these
    nets = chip_nets(mcu)
    for name, pin, kind, _ in [next(n for n in nets if n[2] == "RST"), next(n for n in nets if n[2] == "INT")]:
        pid = pin_by_name(fl, pin)
        what = "%s pin %s (PortPinId %d)" % (name, pin, pid)
        c = port_pins.get(pid)
        if c is None:
            problems.append("%s: no PortPin configures it (Board §4, Other chips)" % what)
            continue
        out = kind == "RST"
        want = [("PortPinDirection", "PORT_PIN_OUT" if out else "PORT_PIN_IN", "PORT_PIN_IN"),
                ("PortPinInitialMode", "PORT_PIN_MODE_DIO", "(not set)")]
        want.append(("PortPinLevelValue", "PORT_PIN_LEVEL_LOW", "(not set)") if out else ("PortPinPull", "NONE", "NONE"))
        for param, need, default in want:
            got = (c.values(param) or [default])[0]
            if got != need:
                problems.append("%s: %s is %s, %s needs %s%s" % (c.path, param, got, what, need, {
                    "PortPinLevelValue": " (the chips stay in reset until a driver releases them)",
                    "PortPinPull": " (the board has a 10 kOhm pull-up)"}.get(param, "")))
        if pid not in channels:
            problems.append("%s: no DioChannel %s it (DioPortId %d, DioChannelId %d)" % (
                what, "drives" if out else "reads", pid // 16, pid % 16))
    return problems

>>>>>>> REPLACE
```

`tools/refcfg.py` (1 edit):

```python id=t5-tools-refcfg-py-1 replace=tools/refcfg.py
<<<<<<< FIND
    _remove(port, "PortContainer_Bus")
    _remove(_module(root, "Dio"), "BusPort")
    for sig, cname in PIN_CONTAINERS.items():
        c = _container(port, cname)
=======
    _remove(port, "PortContainer_Bus")
    _remove(_module(root, "Dio"), "BusPort")
    if fl == "aurix" and "chip" not in mcu:
        # the fixture's L9966 pins belong to the real board of aurix-1; a lab board has no L9966
        _remove(port, "PortContainer_L9966")
        _remove(_module(root, "Dio"), "L9966Port")
    for sig, cname in PIN_CONTAINERS.items():
        c = _container(port, cname)
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-09-real-board-r3a0-plan.md . t5-readme-md-1 t5-readme-md-2 t5-readme-md-3 t5-tests-config-aurix-mcal-arxml-1 t5-tests-config-aurix-mcal-arxml-2 t5-tools-gen-config-py-1 t5-tools-gen-config-py-2 t5-tools-refcfg-py-1
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_variants.py`
Expected:

```text
Ran 56 tests in …s
OK
```

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 443/443 passed` and `RESULT (spc58, reference): 434/434 passed`.

- [ ] **Step 5: Commit**

```bash
git add README.md tests/config/aurix/Mcal.arxml tests/test_variants.py tools/gen_config.py tools/refcfg.py
git commit -m "feat(mcal-lab): step 8 checks one L9966 RST/INT pair on the real board" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 6: Final verification

**Files:** none.

- [ ] **Step 1: Learner builds**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: `RESULT (aurix): 374/443 passed` and `RESULT (spc58): 365/434 passed`: the same 69 failures as before this plan (the step 8 check and the Spi cases of steps 9–12); the `Board` suite passes.

- [ ] **Step 2: Dashboard**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`.

- [ ] **Step 3: The app on the real board**

Run: `python tools/build.py run --flavor aurix --ref --ms 200`
Expected (last lines):

```text
ran 200 ms of virtual time: 19 Gpt notifications, 117 pin changes, 0 DET reports, 0 warnings
```

- [ ] **Step 4: The pages**

Run: `python tools/build.py sheets --flavor aurix` and open `build/aurix/datasheet/index.html`.
Expected: the MCU page names the TC36x, its data sheet and package, and cites a table and page for each SPI pin; Board §4 lists `L9966_RST_AB P33.0`, `L9966_RST_C P33.1`, `L9966_SYNC P33.2`, `L9966_INT_A..C P33.3, P33.5, P33.6`, the straps (A LOW address 10, B HIGH 11, C OPEN 11) and `BrakeSw` on L9966 A IO3, and says the TCAN2451's nINT and nRST are wired at the switch-over.

- [ ] **Step 5: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output, apart from files that were untracked before Task 1.

## What comes next

R3a-1 (its own plan): the TC33x table and `aurix-2` on it, the QSPI array and `SpiLabModule`, seeded boards, the NTC and potentiometer sensors, the full step 8 check, the Requirements page, the dashboard chips panel, and format 1 retired for AURIX. Then R3b: the TCAN2451 and the L9966s on the wire, the TCAN2451 nets, steps 9–12 on the new chips, step 13, and LSBC and LEE25 retired.
