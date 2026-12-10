# R3a-1 slice 3: seeded real boards, full step 8, Requirements page, pin-option extract

Status: approved by the user on 2026-12-10. Parent spec: `2026-12-09-real-board-design.md` (§Variants, §Step 8, §Pages, §Testing). Slice 2 left AURIX with two real boards (`aurix-1` on TC36x QSPI0, `aurix-2` on TC33x QSPI3) and a lab-chip path that only the AURIX seeds still use. This slice removes that path.

## 1. Seeded real boards; format 1 retired for AURIX

`seed:N:aurix` draws a format 2 MCU variant from the pin tables (`devices/mcu/pins/<chip>.json`). `random.Random("%d/aurix/%d" % (seed, draw))` keeps the current seeding scheme, so a seed is reproducible.

- **Chip:** `tc36x` or `tc33x`.
- **Module:** one of `QSPI0..QSPI3` whose table gives at least one SCLK, one MTSR, one MRST input and three SLSO outputs on distinct pins. A chip/module pair without these is never drawn.
- **SPI pins:** one random option for each of SCLK, MTSR and MRST, and three distinct SLSO pins of that module for `cs.tcan`, `cs.l9966Pair` and `cs.l9966C`.
- **Side pins:** `RST` (three entries; the RST lines are drawn by sharing pattern), `SYNC` and three `INT` pins. Pattern: all different, or the pair sharing one line, chosen at random.
  - Each side pin is a pin of the table with an O0 (GPIO) row. RST and SYNC must not be input-only. INT pins may be any pin of the table.
  - No pin is used twice, except RST lines shared on purpose.
  - Seeds never use a pin of `SEED_RESERVED` in `tools/variants.py`: the step 7 pins of `config/aurix/board.json` (P00.5 LED, P00.7 switch), the test fixture's Dio bus P13.0–P13.3 and its P00.6, P00.8, P00.9 and P10.5, the JTAG pins P21.6 and P21.7, and TESTMODE P20.2.
- **Straps and sensors:**
  - `l9966`: the pair is one `LOW` and one of `HIGH`/`OPEN`, in random order; chip 2 takes any of the three.
  - `sensors`: 3–5 on distinct (chip, IO1–12) slots. Kinds are random, as are the values inside `SENSOR_RANGE` and the switch's `to` (BAT/GND). Names come from a fixed list of plausible signal names, with no duplicates.
- **Other fields:** `misoPull` (NONE/UP/DOWN); `spiClockHz` from the current AURIX clock choices; `fifoDepth` 4–6.
- **Unchanged:** the SBC and EEPROM draws stay until R3b, the SPC58 seeds do not change, and a draw must still pass `validate` and `refcfg.solve`.

**Retiring format 1 for AURIX:**
- `variants.load` / `validate` refuse an AURIX MCU variant without `chip`: `<name>: an AURIX MCU variant needs "chip" (format 1 is retired for AURIX; see devices/mcu/aurix-1.json)`.
- The AURIX-only code of the lab chip goes: `RANDOM_PORTS["aurix"]`, `LAB_PORTS` and the generator's lab branch for AURIX in `chip_c`.
- The lab branch of the MCU page stays for SPC58.
- Tests that build a format 1 AURIX MCU inline are retargeted to a real board or to SPC58.

**`python tools/build.py seeds [--count N] [--start S]`** (default 20 from 0):
- For each seed: generate the reference configuration and run the reference suite on `seed:S..S+N-1:aurix`.
- Print one line per seed (`seed 3 (tc33x QSPI1): 491/491`) and a final `RESULT seeds: k/N passed`.
- Exit non-zero on any failure.
- It is not part of `build.py test`; each plan's final check runs it.

**Tests:** 200 consecutive seeds (0..199) all draw valid, solvable boards. Both chips appear. Every drawn side pin is free and drivable where it must be. The seed is reproducible: the same spec gives the same variant twice.

## 2. Full step 8 check

`side_pin_problems` checks every side line of the board, not only the first RST/INT pair:
- each distinct RST pin (a shared pin is checked once): Dio output, initial mode DIO, level LOW;
- the SYNC pin: the same as RST (the line idles low);
- each INT pin: Dio input, mode DIO, pull NONE.

Each line also needs a `DioChannel` on its pin. Messages keep today's form, and name the net and the Board page section.

`refcfg` gives every side line of the board a PortPin and a Dio channel in the reference and fixture configurations (`_fit_side_pins` generalised). It reuses an existing DioPort where the port number matches.

**Tests:** for each line kind (RST, SYNC, INT) a broken configuration produces the expected message. A board with a shared RST needs one PortPin for both chips. The reference configuration of `aurix-1`, `aurix-2` and five seeds has no step 8 problem.

## 3. MCU page: pin-option extract

On a real chip, the page's pin sections stop listing the board's own pins:
- **§3.1 "QSPIn pin options":** every output option of the board's module, one row per (pin, function) for `QSPIn_SCLK`, `QSPIn_MTSR` and each `QSPIn_SLSOx`. Columns: Function, Pin, ALT, Data sheet (citation). Sorted by function, then pin.
- **§3.2:** the MRST inputs with letter, select value and citation, as today.
- **Text:** the learner finds the board's pins on the Board page (nets) and reads the ALT here.

The lab page (SPC58) is unchanged.

**Tests:**
- the board's SCLK pin appears in §3.1 with its ALT;
- a module option that is not on the board appears too;
- the page has no table of "the board's pins".

## 4. Requirements page: chip section

On a real board the Requirements page gains §3 "Board chips". Every figure is checked against the PDFs in `D:/Embedded/datasheet/` and cited by document and section or table. It covers:
- RST lines held low until Port is initialised (the chips stay in reset until a driver releases them);
- SYNC idles low;
- the SPI clock limit of each chip: TCAN2451 4 MHz, 2 MHz in two-byte mode; L9966 10 MHz (Table 39);
- the SPI mode of each chip: L9966 CPOL 0, CPHA 1 (§13.3); the TCAN2451 mode from its data sheet;
- the L9966 time after RST release before the first SPI frame, as the data sheet gives it.

If a figure cannot be found in the PDF, it is left out, not guessed. Sections §1 and §2 (SBC/EEPROM traffic, budgets) stay until R3b.

**Tests:** each line is present on a real board and absent on SPC58.

## 5. Docs

- README: the MCU variant format (format 2 only for AURIX; replace the stale format 1 text near line 173), the seeds and `build.py seeds`.
- Milestones doc: slice 3 done, with the final counts.

## Out of scope (logged minors)

- The dashboard register list shows ports the chip lacks.
- `PortPinDirectionChangeable` is not refused on an input-only pin.

## Done when

- ref and learner suites at their counts plus the new tests (the user's uncommitted `mcal/src` work may break the AURIX learner build; that is not ours);
- `build.py test --ref` on `aurix-1`, `aurix-2`, `aurix-fx-q1..q3` and seed 6;
- `build.py seeds` 20/20;
- dashboards 29/29 and 24/24;
- pin tables match;
- no wrong data-sheet fact on any page.
