# R5: the configuration checker

Status: approved design (2026-12-10). Replaces the checker part of `2026-12-08-spi-lab-design.md` §8.3–8.5, which was
written for the retired LSBC/LEE25 board. Milestone R5 in `2026-12-10-milestones.md` (former M2b).

## 1. Goal and scope

The learner configures the SPI of the real board (TCAN2451 and three L9966 on one QSPI module) and writes the Spi
driver. The checker compares what was configured, what was built into the flash image and what the driver actually
wrote into the QSPI registers with the chips' data sheets, and names the layer that is wrong.

- AURIX only. SPC58 has no SPI steps (R3b-2), so only little-endian images are built.
- Rules: the SPI device rules (frame, timing, CS line), the step 8 pin and clock rules (reused, so one report shows
  everything), and ELF = HEX.
- Not in R5: interrupt, DMA and bus-load rules (M3); planted fault scenarios (M4); a dashboard checker view.

Two slices, one spec:

| Slice | Content |
|---|---|
| R5-1 | expected-value table, register snapshot, checker on ARXML + snapshot, step 15 |
| R5-2 | configuration image (cross-build, `config_layout.json`, `image.py`), the image as third source, ELF = HEX |

## 2. Expected values: `tools/chipspec.py`

One Python table of the SPI facts of each chip, each with its data-sheet citation. The Requirements page and the
checker both read it; a test ties every figure to the constant in the C chip model, as the existing page tests do.

| Chip | Fact | Value | Source |
|---|---|---|---|
| TCAN2451 | SPI mode | mode 0 (CPOL 0, CPHA 0) after reset | SLLSFO8C §8.3.9.3 Table 8-7 p49; §9.1.3 Table 9-5 p118 |
| TCAN2451 | f<sub>SCK</sub> max | 4 MHz; 2 MHz in two-byte mode | §6.9 p24 |
| TCAN2451 | t<sub>nCSS</sub>, t<sub>nCSH</sub>, t<sub>nCSD</sub> min | 100 ns, 100 ns, 50 ns | §6.9 p25 |
| L9966 | SPI mode | CPOL 0, CPHA 1 | DS12459 §13.3 p53 |
| L9966 | f<sub>SPICLK</sub> max | 10 MHz | §13.1 p51; §13.6 Table 39 p58 |
| L9966 | t<sub>lead</sub>, t<sub>lag</sub>, t<sub>SPICS-high</sub> min | 180 ns, 45 ns, 400 ns | §13.6 Table 39 pp57-58 |

Plus the bit order (MSB first for both) and the frame rule each chip's protocol uses (TCAN2451 §8.3.9: channel widths in
whole bytes, a window of 16 or 24 bits; L9966 §13: channel widths in 16-bit words, a window of 32 bits or a burst of a
multiple of 16 from 32 up). The frame rule is per job (the window is the sum of its channels), so the checker checks jobs.
The table holds both TCAN2451 clock limits; the checker uses the one-byte limit (below), and the CS line of each
chip from the variant set (`mcu.board.csLines`, Board §4). The implementer checks every figure and page against the PDFs
in `D:/Embedded/datasheet/SBC/` before writing it; a figure that differs from the C model is a must-fix in one of them.

The Requirements page gains the CS-timing rows (it already has the clock and mode rows), rendered from this table.

The checker assumes the chips as the board brings them up: the TCAN2451 in mode 0, one-byte mode (4 MHz limit).

## 3. Register snapshot (R5-1)

`build/aurix/snapshot.exe`, a small program linked with the same drivers as the tests (`--ref`: `mcal/reference`;
default: the learner's `mcal/src`), the generated configuration and the board of the variant set:

1. `Mcu_Init`, `Port_Init`, `Spi_Init(&Spi_Config)`;
2. every sequence twice with `Spi_SyncTransmit` (two windows per CS line, so the idle time can be measured), with the
   channels' default data (the run is thrown away; what the chips receive
   does not matter);
3. writes `snapshot.json` and exits.

`snapshot.json` holds:

- `module`, the QSPI module in use; its `GLOBALCON`, `PISEL`, `SSOC` and all eight `ECON` registers, raw and decoded
  (the field tables of `vmcu/aurix/meta.c`, extended to ECON0..7);
- per CS line used, the last `BACONENTRY` written for it (decoded), and the last frame the SPI wire measured on it:
  SCLK in Hz, lead, trail in ns, idle in ns (the shortest CS-high gap between two windows on that line; null after one window), CPOL, CPHA, bit order, frame width;
- the variant set name and the build (ref or learner).

BACON is written per transfer, so the registers after init alone would miss the timing; the transfers are why the
snapshot runs sequences.

`build.py snapshot [--ref] [--test-mcu M] [--out FILE]` builds and runs it (default `build/aurix/snapshot.json`).
A driver that never transmits on a device gives an entry without a frame; the checker reports it.

## 4. The checker: `tools/check_config.py` (R5-1)

```
check_config.py [--variant SET] [--test-mcu M] [--arxml F] [--snapshot F] [--image ELF] [--hex HEX] [--reveal]
```

With no source given it reads the default build outputs (`config/aurix/Mcal.arxml`, `build/aurix/snapshot.json`, and
from R5-2 `build/aurix/image/config.elf` / `config.hex`). An absent source is skipped with a note and RESULT says
partial; a source that is present but unreadable (corrupt ARXML, ELF or HEX) is an error.

**Decoders.** Each source becomes the same record per device: CPOL, CPHA, bit order, frame width, real SCLK, real
lead/trail/idle in ns, CS line; plus module, module clock and MISO select.

- ARXML: through `gen_config.py` (its prescaler arithmetic `spi_timing` gives the real values);
- snapshot: the registers (ECON, BACON, GLOBALCON) decoded with the MCU page formula
  f<sub>SCLK</sub> = f<sub>QSPI</sub> / ((TQ + 1)(Q + 1)(A + B + C + 1)), and the measured frame alongside;
- image (R5-2): `Spi_Config` read from the ELF.

**Rules** compare one field of one device; each names its data-sheet section.

| Area | Rule | Source of the expected value |
|---|---|---|
| Frame | CPOL, CPHA, bit order, frame width per device | chip table (§2) |
| Timing | real SCLK ≤ chip maximum | chip table, MCU §2.3 |
| Timing | real CS lead, trail, idle ≥ chip minimums | chip table, MCU §2 |
| Wiring | each device on the CS line the board gives it | Board §4 |
| Pins, clock | the step 8 rules (`spi_wiring_problems`), reported under their own areas | MCU §1, §3; Board §4 |
| Sources | snapshot registers agree with the measured frame; ARXML, image and snapshot agree | — |
| Image (R5-2) | the image's devices, job windows and board rows, as for the other sources (image device i is ARXML device i, as the generator numbers them) | chip table, Board §4 |
| Image (R5-2) | ELF and HEX contents identical (a missing, extra or changed byte names the first address) | — |

**Output.** Each finding is an error or a warning and lists every source side by side:

```
ERROR L9966 C  Frame  SPI mode (L9966 §13.3, p53)
  ARXML        SpiDataShiftEdge = LEADING, SpiShiftClockIdleLevel = LOW    ok
  snapshot     ECON2 = 0x00001041: CPH = 1, CPOL = 0                       MISMATCH: the driver wrote ECON.CPH
  wire         CS1: CPHA 0                                                 MISMATCH
```

- The expected value is hidden unless `--reveal`.
- The message names the layer: ARXML wrong ("configuration"), ARXML right but snapshot wrong ("the driver wrote …"),
  ELF ≠ ARXML ("image built from another configuration"), HEX ≠ ELF ("stale HEX").
- A broken limit, a disagreement, or a value that could not be measured (null in the snapshot: a GPIO-driven CS, a device
  the driver never addressed) is an error. A value at a data-sheet limit meets it (the limit already holds the chip
  maker's margin), so the reference build is clean with no warnings. Warnings are for notes that do not fail a rule.
- The last line: `RESULT checker (<set>): N errors, M warnings`. Exit code 1 if any error.

## 5. Step 15 and tests (R5-1)

- **Step 15** (`build.py test`): generate the configuration, build and run the snapshot, run the checker; one PASS line
  `[15] Src config_passes_the_checker` when it reports no errors, else FAIL with the first findings. From R5-2 the step
  also builds the image.
- `--ref` passes on aurix-1, aurix-2, aurix-fx-q1 and every seed; `build.py seeds` therefore proves every random board
  solvable with the checker clean.
- Learner builds fail step 15 until their configuration and Spi driver are right (the reference ARXML with the
  learner's driver exercises the driver rules).
- `tests/test_checker.py`: a passing and a failing fixture per rule and per source (hand-made snapshot JSON and ARXML
  fragments), the layer naming, `--reveal`, the exit code.
- A C test that the snapshot JSON of the reference build has every field the checker reads.
- README: exercise table row 15, "Reading a checker report", the new commands.
- `build.py run`, the dashboards and steps 0–14 unchanged.

## 6. The configuration image (R5-2)

- `gen_config.py` also writes `config_layout.json`: offset, size and type of every field of the Spi configuration
  structs the checker reads, for a 32-bit little-endian target.
- `build.py image` compiles the generated `Spi_PBcfg.c` (the checker reads only the Spi structs; the other `*_PBcfg.c`
  need the learner's exercise headers or host-side vmcu headers) with `clang --target=arm-none-eabi -nostdlib -ffreestanding`
  (ARM little-endian stands in for TriCore), links them with `ld.lld` and a linker script at a fixed flash address
  (`0x80000000`, `-Map config.map`), and writes `config.hex` with `llvm-objcopy -O ihex`. Outputs, with `config_layout.json`, in `build/aurix/image/`.
- The target build includes a generated `config_layout_check.c` with `_Static_assert(offsetof(...) == N)` per field, so
  the layout file cannot drift from the real structs.
- `tools/image.py`: a pure-Python ELF32 reader (section headers, symbol table, data by address) and Intel HEX reader. It
  resolves `Spi_Config`, follows its pointers and decodes the devices by the layout file (`HwTiming`, `HwDelays` into
  real SCLK and delays).
- The checker adds the image source (rows read `config.elf 0xADDR: Spi_Devices[i].Field`) and the ELF = HEX rule; `tests/test_image.py` covers both readers on a built image
  and on hand-made bytes.
- If clang or ld.lld is missing, `build.py image` stops with a clear message and step 15 reports the image source as
  skipped (not failed).

## 7. Done when

- R5-1: the checker, snapshot and step 15 as above; ref aurix passes on aurix-1, aurix-2, aurix-fx-q1 and seed 6;
  `build.py seeds` 20/20; spc58 unchanged; dashboards and `build.py run` unchanged; Python tests pass.
- R5-2: the same with the image source; ELF = HEX holds on every build; a deliberately stale HEX fails the rule in a test.
- Every chip figure on the pages and in the checker matches the PDFs and the C models.
