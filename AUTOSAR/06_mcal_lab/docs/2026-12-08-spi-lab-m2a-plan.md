# MCAL Lab, Sub-project 2, Milestone 2a: random variant sets and datasheets — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give every variant set printable datasheets and make random sets: `tools/refcfg.py` writes the reference configuration of a set and proves the set solvable; `tools/variants.py` draws `seed:N:<flavour>` sets from the shipped ranges; `tools/datasheet.py` writes the LSBC, LEE25, MCU, Board and Requirements pages with fixed section numbers; `build.py` gets `--seed` and a `sheets` command, and the dashboard serves the pages at `/datasheet/`.

**Architecture:** The variant set (a dict from `variants.load_set`) stays the single source of truth. `refcfg.reference_arxml(vs)` patches the test fixture `tests/config/<flavour>/Mcal.arxml` with what the datasheets decide, and `refcfg.solve(vs)` runs the generator (`gen_config.Gen`) and the step 8 wiring check on it; an empty problem list means solvable. `variants.random_set(seed, flavour)` draws parts with `random.Random("<seed>/<flavour>/<draw>")`, validates them with the same schema as the shipped files and redraws until `solve` finds nothing. `datasheet.pages(vs)` turns a set into HTML strings; `build.py` and `dashboard.mjs` only write and serve them.

**Tech Stack:** Python 3 standard library (tools and tests); Node 22 without npm packages (dashboard); C99 and clang unchanged.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-08-spi-lab-design.md` §6.4 (variant files and random sets), §6.5 (datasheet pages), §13 (dashboard datasheet routes), §14 "Variants". Milestone 2 of §15 is split: this plan (M2a) covers random sets and datasheets; M2b (next plan) covers `image.py`, the register snapshot, `check_config.py` and the checker exercise step. Follows `docs/2026-12-08-spi-lab-m1b-plan.md` (done: commits up to 40a89b5).

**How this plan was made:** every block below was built and run before the plan was written, and the plan was then replayed from a clean copy of the lab (at 40a89b5) with the block tool. With the blocks exactly as given, the reference builds pass `RESULT (aurix, reference): 270/270 passed` and `RESULT (spc58, reference): 271/271 passed`, your drivers `RESULT (aurix): 201/270 passed` and `RESULT (spc58): 202/271 passed` (the same 69 failures as before: step 8 and Spi steps 9–12), and the dashboard smoke test `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`. If your result differs from an "Expected" line, the transcription differs from the plan: compare before changing code.

## Execution notes

- Task 3 review (executed 2026-12-08): the LSBC MODE row and the LEE25 abort sentence contradicted the chip models, and a few model facts were missing. With the user's decision, fix commit ae8f129 corrected the text of `tools/datasheet.py` to match `vmcu/dev_sbc.c` and `vmcu/dev_eeprom.c` and added 5 tests to `tests/test_datasheet.py`. The Task 3 blocks below show the text before that fix. From Task 4 on, every `Datasheet` test count and every reference total is 5 higher than written (for example 272/272 and 273/273 after Task 4), and your drivers pass 5 more.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder. Branch: `feat/mcal-lab`. Start from a clean working tree at 40a89b5 (untracked files outside the paths below do not matter; never add `.claude/` or `docs/port-debug-cheatsheet.*`).
- Python 3 standard library only. Node 22, no npm packages. No C code changes in this milestone.
- The chips stay made-up lab parts (`LSBC`, `LEE25`): copy no real datasheet text.
- The C tests keep using the default set of their flavour (`SBC-A,EE-A,<flavour>-1`).
- A random set is named `seed:N:<flavour>`; its parts are `SBC-sN`, `EE-sN` and `<flavour>-sN`. The same N and flavour always give the same set.
- Datasheet section numbers are fixed for every variant (checker messages and hints in M2b and M4 cite them): LSBC §1–§6 with §3.1–3.2 and §4.1–4.5; LEE25 §1–§6 with §3.1–3.2 and §4.1–4.4; MCU §1 (1.1), §2 (2.1–2.5), §3 (3.1–3.2), §4, §5; Board §1–§3; Requirements §1–§2.
- Text files use LF line endings (the block tool writes LF). `README.md` and the HTML pages contain UTF-8 characters (§, Ω, ×, −): keep the files UTF-8.
- Commit messages: English, `feat(mcal-lab): ...` (or `docs(mcal-lab): ...`), ending with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. `rtk` is not installed in this shell: use plain `git`.

## Deviations from the spec (decided while pre-building)

- **Datasheet text lives in `tools/datasheet.py`**, not in the variant files: the JSON files keep parameters only, and the pages are written from them.
- **Solvable means**: the generator accepts the reference configuration and the step 8 wiring check finds nothing. Running the configuration checker on it (spec §6.4) is added in M2b, when the checker exists.
- **The reference configuration** is the test fixture with the Dio test bus (`PortContainer_Bus`, `DioPort` `BusPort`) removed, because on SPC58 its pins PC0..PC3 are SPI pins of `spc58-2`. The EEPROM is configured in mode 0 (the LEE25 accepts modes 0 and 3).
- **Random pins** come from ports that no board item and no fixture pin uses: AURIX P14, P15, P22, P23; SPC58 PC, PD. The MISO select is drawn from 0..7 (the MCU datasheet lists values 0..7; higher values select no pin).
- **MCU §4 (DMA) and §5 (interrupt sources)** are reserved until milestone 3; the pages say so.
- `build.py` writes the pages to `build/<flavour>/datasheet/` (on `app` and `sheets`); the dashboard serves that folder at `/datasheet/` and accepts plain page names only.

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
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `tools/refcfg.py` | reference configuration of a set (`reference_arxml`), solvability (`solve`), command line | 1 |
| `tools/variants.py` | `seed:N:<flavour>` sets: `random_parts`, `random_set`, `validate`, `pin_text` | 2 |
| `tools/datasheet.py` | the six pages of a set (`pages`, `write_pages`, `requirements`, `miso_choices`), command line | 3, 4 |
| `tools/build.py` | Datasheet test suite; `--seed`; `sheets` command; `app` writes the pages | 3, 5 |
| `tools/dashboard.mjs`, `tools/dashboard.html` | `/datasheet/` route; `--variant`, `--seed`; header link | 6 |
| `tests/test_variants.py` | reference configuration and random sets | 1, 2 |
| `tests/test_datasheet.py` | pages, sections, values, build command | 3, 4, 5 |
| `tests/test_dashboard.mjs` | datasheet route checks | 6 |
| `README.md` | random sets, datasheets, commands, differences | 7 |

---
### Task 1: Reference configuration and solvability (`tools/refcfg.py`)

**Files:**
- Create: `tools/refcfg.py`
- Test: `tests/test_variants.py` (class `ReferenceConfiguration`, helpers `reference`, `spi_container`, `c_def`)

**Interfaces:**
- Consumes: `gen_config.Gen(flavor, arxml_path, board_path, variant)` with `.run()` and `.errors`; `gen_config.read_arxml`, `gen_config.spi_wiring_problems(modules, vs)`, `gen_config.strip_ns`; `variants.load_set`, `variants.pin_by_name`.
- Produces: `refcfg.reference_arxml(vs) -> str` (ARXML text), `refcfg.solve(vs) -> list[str]` (problems; empty = solvable), `refcfg.fixture_dir(flavor)`, `refcfg.device_values(chip, cs) -> dict`, `refcfg.main(argv)`. Task 2 imports `solve`.

The reference configuration writes into the fixture's containers `SpiSclk`, `SpiMosi`, `SpiMiso`, `SpiCs0`, `SpiCs1` (Port), `SpiDriver`, `Sbc`, `Eeprom` and `SbcFrame` (Spi). Each output pin gets the board's ALT function in both `PortPinMode` and `PortPinInitialMode` (the generator refuses an initial mode that is not one of the modes). Each chip gets its board CS, CS active low, the edge and idle level of its SPI mode (CPHA 1 = `LEADING`, CPOL 1 = idle `HIGH`), its maximum SCLK as `SpiBaudrate` and its minimum CS times.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py` (3 edits):

```python id=t1-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board. Run:
    python tests/test_variants.py
"""
=======
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board; every set has a reference configuration the
generator accepts. Run:
    python tests/test_variants.py
"""
>>>>>>> REPLACE
```

```python id=t1-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402
import variants  # noqa: E402

=======
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402
import refcfg  # noqa: E402
import variants  # noqa: E402

>>>>>>> REPLACE
```

```python id=t1-tests-test-variants-py-3 replace=tests/test_variants.py
<<<<<<< FIND


if __name__ == "__main__":
    unittest.main()
=======


def reference(spec):
    """The reference configuration of a set, read back as gen_config containers."""
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "Mcal.arxml")
        with open(path, "w", encoding="utf-8") as f:
            f.write(refcfg.reference_arxml(variants.load_set(spec)))
        return gen_config.read_arxml(path)


def spi_container(modules, name):
    return [c for c in gen_config.walk(modules["Spi"], c_def(name)) if c.name == name][0]


def c_def(name):
    return {"Sbc": "SpiExternalDevice", "Eeprom": "SpiExternalDevice", "SbcFrame": "SpiChannel", "SpiDriver": "SpiDriver"}[name]


class ReferenceConfiguration(unittest.TestCase):
    def test_every_shipped_set_is_solvable(self):
        for s in SHIPPED["sbc"]:
            for e in SHIPPED["eeprom"]:
                for m in SHIPPED["mcu"]:
                    spec = "%s,%s,%s" % (s, e, m)
                    with self.subTest(spec):
                        self.assertEqual(refcfg.solve(variants.load_set(spec)), [])

    def test_it_writes_what_the_datasheets_decide(self):
        m = reference("SBC-B,EE-B,spc58-2")
        sbc, ee = spi_container(m, "Sbc"), spi_container(m, "Eeprom")
        self.assertEqual((sbc.value("SpiCsIdentifier"), ee.value("SpiCsIdentifier")), ("CS1", "CS0"))
        self.assertEqual((sbc.value("SpiDataShiftEdge"), sbc.value("SpiShiftClockIdleLevel")), ("TRAILING", "LOW"))   # mode 0
        self.assertEqual(float(sbc.value("SpiBaudrate")), 2e6)
        self.assertEqual((float(sbc.value("SpiTimeClk2Cs")), sbc.value("SpiLabTimeCs2ClkNs"), sbc.value("SpiLabTimeCsIdleNs")),
                         (500e-9, "500", "2000"))
        self.assertEqual(spi_container(m, "SbcFrame").value("SpiDataWidth"), "24")
        drv = spi_container(m, "SpiDriver")
        self.assertEqual((drv.value("SpiLabMisoSelect"), drv.value("SpiLabModuleClockHz")), ("3", "40000000"))
        cs0 = port_pin(m, "SpiCs0")
        self.assertEqual((cs0.value("PortPinId"), cs0.value("PortPinMode"), cs0.value("PortPinInitialMode")),
                         ("35", "PORT_PIN_MODE_ALT2", "PORT_PIN_MODE_ALT2"))
        self.assertEqual([c for c in gen_config.walk(m["Dio"], "DioPort") if c.name == "BusPort"], [])

    def test_mode_3_sets_the_trailing_edge_and_a_high_idle_clock(self):
        sbc = spi_container(reference("SBC-C,EE-A,aurix-1"), "Sbc")
        self.assertEqual((sbc.value("SpiDataShiftEdge"), sbc.value("SpiShiftClockIdleLevel")), ("LEADING", "HIGH"))

    def test_a_set_the_generator_cannot_serve_is_not_solvable(self):
        def slow(d):
            d["sclkMaxHz"] = 100000   # below the slowest QSPI clock at 100 MHz
        with Broken("sbc", "SBC-A", slow):
            p = refcfg.solve(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn("/Sbc/SpiBaudrate: 100000 Hz with these CS times cannot be reached", p[0])


if __name__ == "__main__":
    unittest.main()
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t1-tests-test-variants-py-1 t1-tests-test-variants-py-2 t1-tests-test-variants-py-3
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_variants.py`
Expected: `ModuleNotFoundError: No module named 'refcfg'`

- [ ] **Step 3: Write `tools/refcfg.py`**

`tools/refcfg.py`:

```python id=t1-tools-refcfg-py create=tools/refcfg.py
#!/usr/bin/env python3
"""refcfg.py - the reference configuration of a variant set, and the proof that the set can be solved.

    python tools/refcfg.py SBC-B,EE-A,spc58-2 [--out FILE]     check the set; --out also writes its ARXML

The reference configuration is the test fixture tests/config/<flavor>/Mcal.arxml with what the set's
datasheets decide written into it: the SPI pins and their alternate functions, the MISO select, the
SPI module clock, the chip select of each chip, its SPI mode, the fastest SCLK it allows, its shortest
CS times, and the SBC frame width. The fixture's Dio test bus is left out, so its pins are free. A set is solvable when the generator accepts that configuration
and the step 8 wiring check finds nothing. Standard library only.
"""
import os
import sys
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import Gen, read_arxml, spi_wiring_problems, strip_ns  # noqa: E402
from variants import VariantError, load_set, pin_by_name  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NS = "http://autosar.org/schema/r4.0"
PIN_CONTAINERS = {"sclk": "SpiSclk", "mosi": "SpiMosi", "miso": "SpiMiso", "cs0": "SpiCs0", "cs1": "SpiCs1"}


def fixture_dir(flavor):
    return os.path.join(ROOT, "tests", "config", flavor)


def _short_name(el):
    for c in el:
        if strip_ns(c.tag) == "SHORT-NAME":
            return c.text.strip()
    return None


def _module(root, name):
    for el in root.iter("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS):
        if _short_name(el) == name:
            return el
    raise KeyError("module %s" % name)


def _container(module, name):
    for el in module.iter("{%s}ECUC-CONTAINER-VALUE" % NS):
        if _short_name(el) == name:
            return el
    raise KeyError("container %s" % name)


def _remove(module, name):
    """Removes the container called name (any depth) from module."""
    for parent in module.iter():
        for el in list(parent):
            if strip_ns(el.tag) == "ECUC-CONTAINER-VALUE" and _short_name(el) == name:
                parent.remove(el)
                return
    raise KeyError("container %s" % name)


def _set(container, param, value):
    """Sets the VALUE of the parameter whose DEFINITION-REF ends in /param (directly in this container)."""
    for pv in container:
        if strip_ns(pv.tag) != "PARAMETER-VALUES":
            continue
        for p in pv:
            ref = p.find("{%s}DEFINITION-REF" % NS)
            if ref is not None and ref.text.strip().endswith("/" + param):
                p.find("{%s}VALUE" % NS).text = str(value)
                return
    raise KeyError("%s/%s" % (_short_name(container), param))


def device_values(chip, cs):
    """ARXML values of one SpiExternalDevice for a chip (SBC or EEPROM variant) on chip select cs."""
    mode = chip.get("mode", 0)   # the LEE25 accepts modes 0 and 3: the reference uses mode 0
    return {
        "SpiBaudrate": chip["sclkMaxHz"],
        "SpiCsIdentifier": "CS%d" % cs,
        "SpiCsPolarity": "LOW",
        "SpiDataShiftEdge": "LEADING" if mode & 1 else "TRAILING",
        "SpiShiftClockIdleLevel": "HIGH" if mode >> 1 else "LOW",
        "SpiEnableCs": "true",
        "SpiTimeClk2Cs": "%dE-9" % chip["csTrailMinNs"],
        "SpiLabTimeCs2ClkNs": chip["csLeadMinNs"],
        "SpiLabTimeCsIdleNs": chip["csIdleMinNs"],
    }


def reference_arxml(vs):
    """ARXML text of the reference configuration of variant set vs (from variants.load_set)."""
    ET.register_namespace("", NS)
    tree = ET.parse(os.path.join(fixture_dir(vs["flavor"]), "Mcal.arxml"))
    root = tree.getroot()
    mcu, fl = vs["mcu"], vs["flavor"]
    port = _module(root, "Port")
    # the fixture's Dio test bus is not part of an application configuration: its pins are free for SPI
    _remove(port, "PortContainer_Bus")
    _remove(_module(root, "Dio"), "BusPort")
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
        for param, value in device_values(chip, cs).items():
            _set(c, param, value)
    _set(_container(spi, "SbcFrame"), "SpiDataWidth", vs["sbc"]["frameBits"])
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def solve(vs):
    """Problems of the reference configuration of vs: generator errors and step 8 wiring problems.
    An empty list means the set is solvable."""
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "Mcal.arxml")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(reference_arxml(vs))
        g = Gen(vs["flavor"], path, os.path.join(fixture_dir(vs["flavor"]), "board.json"), None)
        g.run()
        if g.errors:
            return list(g.errors)
        return spi_wiring_problems(read_arxml(path), vs)


def main(argv):
    if not argv or argv[0].startswith("-"):
        print(__doc__.strip())
        return 2
    try:
        vs = load_set(argv[0])
    except VariantError as e:
        print("ERROR " + str(e).replace("\n", "\nERROR "))
        return 1
    if "--out" in argv[1:]:
        out = argv[argv.index("--out") + 1]
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write(reference_arxml(vs))
        print("wrote %s" % out)
    problems = solve(vs)
    for p in problems:
        print("PROBLEM " + p)
    print("%s: %s" % (vs["name"], "not solvable" if problems else "solvable"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t1-tools-refcfg-py
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_variants.py`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Ran 29 tests`, then `OK`, then `RESULT (aurix, reference): 240/240 passed` and `RESULT (spc58, reference): 241/241 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_variants.py tools/refcfg.py
git commit -m "feat(mcal-lab): reference configuration of a variant set and the solvability check" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 2: Random variant sets (`seed:N:<flavour>`)

**Files:**
- Modify: `tools/variants.py`
- Test: `tests/test_variants.py` (class `RandomSets`)

**Interfaces:**
- Consumes: `refcfg.solve(vs)` (Task 1), imported inside `random_set` because `refcfg` imports `gen_config`, which imports `variants`.
- Produces: `variants.load_set('seed:N:<flavor>')`; `variants.random_set(seed, flavor)` (raises `VariantError` after `SEED_DRAWS` = 20 unsolvable draws); `variants.random_parts(rng, seed, flavor) -> (sbc, eeprom, mcu)`; `variants.validate(kind, d, where) -> list[str]`; `variants.pin_text(flavor, pin) -> str`; constants `SEED_SET`, `RANDOM_PORTS`, `RANDOM_CLOCKS`. A random set has the extra key `draw` (0 for the first draw). Tasks 3–5 use `load_set` and `pin_text`.

Each parameter is drawn from the ranges of the shipped files (for example SBC SCLK 2–5 MHz, CS lead and trail 100–500 ns, idle 600–2000 ns; EEPROM 5–10 MHz; module clocks of the flavour's shipped boards). The generator is seeded with the string `"<seed>/<flavor>/<draw>"`, which Python hashes the same way on every run. All 100 sets of the test (seeds 1–50, both flavours) solve on the first draw; the redraw path is tested with a mocked `solve`.

- [ ] **Step 1: Write the failing tests**

`tests/test_variants.py` (2 edits):

```python id=t2-tests-test-variants-py-1 replace=tests/test_variants.py
<<<<<<< FIND
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board; every set has a reference configuration the
generator accepts. Run:
    python tests/test_variants.py
"""
=======
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board; every set has a reference configuration the
generator accepts, and random sets (seed:N:<flavor>) are repeatable, valid and solvable. Run:
    python tests/test_variants.py
"""
>>>>>>> REPLACE
```

```python id=t2-tests-test-variants-py-2 replace=tests/test_variants.py
<<<<<<< FIND


if __name__ == "__main__":
    unittest.main()
=======


class RandomSets(unittest.TestCase):
    def test_same_seed_same_set(self):
        self.assertEqual(variants.load_set("seed:7:aurix"), variants.load_set("seed:7:aurix"))

    def test_seeds_and_flavors_give_different_sets(self):
        a, b, c = (variants.load_set(s) for s in ("seed:7:aurix", "seed:8:aurix", "seed:7:spc58"))
        self.assertNotEqual((a["sbc"], a["eeprom"], a["mcu"]["pins"]), (b["sbc"], b["eeprom"], b["mcu"]["pins"]))
        self.assertEqual((c["flavor"], c["mcu"]["spiUnit"]), ("spc58", "DSPI_0"))

    def test_names(self):
        vs = variants.load_set("seed:12:spc58")
        self.assertEqual((vs["name"], vs["sbc"]["name"], vs["eeprom"]["name"], vs["mcu"]["name"]),
                         ("seed:12:spc58", "SBC-s12", "EE-s12", "spc58-s12"))

    def test_fifty_seeds_per_flavor_are_valid_and_solvable(self):
        for fl in ("aurix", "spc58"):
            for seed in range(1, 51):
                with self.subTest(flavor=fl, seed=seed):
                    vs = variants.load_set("seed:%d:%s" % (seed, fl))
                    for kind in variants.KINDS:
                        self.assertEqual(variants.validate(kind, vs[kind], kind), [])
                    self.assertEqual(refcfg.solve(vs), [])
                    ports = {variants.pin_by_name(fl, p["pin"]) // 16 for p in vs["mcu"]["pins"].values()}
                    self.assertLessEqual(ports, set(variants.RANDOM_PORTS[fl]))

    def test_an_unsolvable_draw_is_drawn_again(self):
        answers = [["a problem"], []]
        with mock.patch.object(refcfg, "solve", lambda vs: answers.pop(0)):
            vs = variants.load_set("seed:3:aurix")
        self.assertEqual(vs["draw"], 1)
        self.assertNotEqual(vs["mcu"], variants.load_set("seed:3:aurix")["mcu"])   # draw 0 differs

    def test_a_seed_with_no_solvable_draw_is_an_error(self):
        with mock.patch.object(refcfg, "solve", lambda vs: ["a problem"]):
            with self.assertRaises(variants.VariantError) as e:
                variants.load_set("seed:3:aurix")
        self.assertIn("seed:3:aurix: no solvable set in 20 draws", str(e.exception))

    def test_malformed_seed_spec(self):
        with self.assertRaises(variants.VariantError) as e:
            variants.load_set("seed:x:aurix")
        self.assertIn("or seed:N:<flavor>", str(e.exception))

    def test_bench_and_generator_accept_a_seed_set(self):
        self.assertIn('"seed:7:spc58",', variants.bench_c(variants.load_set("seed:7:spc58")))
        with tempfile.TemporaryDirectory() as out:
            with contextlib.redirect_stdout(io.StringIO()):
                code = gen_config.main(["--flavor", "spc58", "--arxml", os.path.join(ROOT, "tests", "config", "spc58", "Mcal.arxml"),
                                        "--board", os.path.join(ROOT, "tests", "config", "spc58", "board.json"),
                                        "--out", out, "--variant", "seed:7:spc58"])
            self.assertEqual(code, 0)
            self.assertTrue(os.path.isfile(os.path.join(out, "Bench_Cfg.c")))


if __name__ == "__main__":
    unittest.main()
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t2-tests-test-variants-py-1 t2-tests-test-variants-py-2
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_variants.py`
Expected: `Ran 37 tests`, then `FAILED (failures=2, errors=105)` (each seed and set of the subtests errors on its own: `load_set` does not know `seed:` sets yet, and `variants.validate` does not exist)

- [ ] **Step 3: Add random sets to `tools/variants.py`**

`tools/variants.py` (4 edits):

```python id=t2-tools-variants-py-1 replace=tools/variants.py
<<<<<<< FIND

    python tools/variants.py SBC-A,EE-A,aurix-1     validate a set and print its bench as C

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), and later the datasheets and the checker, all read it. Standard library only.
"""
import json
import os
import sys

=======

    python tools/variants.py SBC-A,EE-A,aurix-1     validate a set and print its bench as C
    python tools/variants.py seed:7:aurix           the same for a random set

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), the datasheets and the checker all read it. A random set `seed:N:<flavor>`
draws every parameter from the ranges of the shipped files with a generator seeded by N, then proves
the set solvable (refcfg.solve); a set that is not is drawn again. Standard library only.
"""
import json
import os
import random
import re
import sys

>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-2 replace=tools/variants.py
<<<<<<< FIND
FIFO_MAX = {"aurix": 7, "spc58": 16}
MISO_SELECT_MAX = {"aurix": 7, "spc58": 15}


=======
FIFO_MAX = {"aurix": 7, "spc58": 16}
MISO_SELECT_MAX = {"aurix": 7, "spc58": 15}

SEED_SET = re.compile(r"^seed:(\d{1,9}):(aurix|spc58)$")
SEED_DRAWS = 20                                           # draws per seed before giving up
RANDOM_PORTS = {"aurix": [14, 15, 22, 23], "spc58": [2, 3]}   # ports no board item or fixture pin uses
RANDOM_CLOCKS = {"aurix": [80000000, 100000000], "spc58": [40000000, 80000000]}


>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-3 replace=tools/variants.py
<<<<<<< FIND


def load(kind, name):
    path = os.path.join(DEVICES, kind, name + ".json")
=======


def validate(kind, d, where):
    """Problems of one variant (dict) against the schema of its kind; where names it in the messages."""
    c = Checker(where)
    CHECK[kind](d, c)
    return c.problems


def load(kind, name):
    path = os.path.join(DEVICES, kind, name + ".json")
>>>>>>> REPLACE
```

```python id=t2-tools-variants-py-4 replace=tools/variants.py
<<<<<<< FIND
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
=======
    if d.get("name") != name:
        c.bad("name", "must be %r (the file name)" % name)
    problems = c.problems + validate(kind, d, rel)
    if problems:
        raise VariantError("\n".join(problems))
    return d


def pin_text(flavor, pin):
    """Lab pin ID -> 'P15.3' (AURIX) or 'PB2' (SPC58)."""
    return "P%02d.%d" % (pin // 16, pin % 16) if flavor == "aurix" else "P%s%d" % (chr(ord("A") + pin // 16), pin % 16)


def random_parts(rng, seed, flavor):
    """One draw of (sbc, eeprom, mcu) variants for a random set, from the ranges of the shipped files."""
    bits = rng.choice([16, 24])
    sbc = {
        "name": "SBC-s%d" % seed, "part": "LSBC", "mode": rng.randrange(4), "frameBits": bits,
        "crc": {"poly": "0x%02X" % rng.choice([0x1D, 0x2F, 0x07]), "init": "0x%02X" % rng.choice([0x00, 0xFF])} if bits == 24 else None,
        "sclkMaxHz": rng.choice([2000000, 2500000, 3000000, 4000000, 5000000]),
        "csLeadMinNs": rng.choice([100, 250, 500]), "csTrailMinNs": rng.choice([100, 250, 500]),
        "csIdleMinNs": rng.choice([600, 1000, 2000]),
    }
    sbc["wdOpenUs"] = rng.randrange(8, 16) * 1000
    sbc["wdCloseUs"] = sbc["wdOpenUs"] + rng.choice([4, 10, 15, 20]) * 1000
    sbc["wdFailLimit"] = rng.randint(1, 3)
    sbc["devId"] = "0x%02X" % rng.randrange(0x10, 0xF0)
    abytes = rng.choice([2, 3])
    eeprom = {
        "name": "EE-s%d" % seed, "part": "LEE25", "addressBytes": abytes, "pageSize": rng.choice([32, 64]),
        "sizeBytes": rng.choice([8192, 32768, 65536]) if abytes == 2 else 131072,
        "twcUs": rng.choice([3000, 3500, 4000, 4500, 5000]), "sclkMaxHz": rng.choice([5000000, 8000000, 10000000]),
        "csLeadMinNs": rng.choice([50, 100]), "csTrailMinNs": rng.choice([50, 100]), "csIdleMinNs": rng.choice([100, 200]),
    }
    port = rng.choice(RANDOM_PORTS[flavor])
    idx = rng.sample(range(16), 5)
    pins = {}
    for sig, i in zip(("sclk", "mosi", "miso", "cs0", "cs1"), idx):
        pin = port * 16 + i
        pins[sig] = {"pin": pin_text(flavor, pin)}
        if sig == "miso":
            pins[sig]["select"] = rng.randint(0, 7)   # the MCU datasheet lists select values 0..7
        else:
            pins[sig]["alt"] = rng.randint(1, max_alt(flavor, pin))
    sbc_cs = rng.randint(0, 1)
    mcu = {
        "name": "%s-s%d" % (flavor, seed), "flavor": flavor, "spiUnit": SPI_UNIT[flavor],
        "spiClockHz": rng.choice(RANDOM_CLOCKS[flavor]), "fifoDepth": rng.randint(4, 6), "pins": pins,
        "board": {"sbcCs": sbc_cs, "eepromCs": 1 - sbc_cs, "misoPull": rng.choice(["NONE", "UP", "DOWN"])},
    }
    return sbc, eeprom, mcu


def random_set(seed, flavor):
    """The random set seed:<seed>:<flavor>: the first draw that is valid and solvable."""
    from refcfg import solve   # refcfg needs gen_config, which needs this module
    for draw in range(SEED_DRAWS):
        rng = random.Random("%d/%s/%d" % (seed, flavor, draw))
        parts = dict(zip(KINDS, random_parts(rng, seed, flavor)))
        problems = [p for kind in KINDS for p in validate(kind, parts[kind], "seed %d" % seed)]
        if problems:
            raise VariantError("\n".join(problems))   # a draw outside the schema is a bug in random_parts
        vs = dict(parts, name="seed:%d:%s" % (seed, flavor), flavor=flavor, draw=draw)
        if not solve(vs):
            return vs
    raise VariantError("seed:%d:%s: no solvable set in %d draws" % (seed, flavor, SEED_DRAWS))


def load_set(spec):
    """'SBC-A,EE-A,aurix-1' or 'seed:7:aurix' -> {'name', 'sbc', 'eeprom', 'mcu', 'flavor'}; raises VariantError."""
    m = SEED_SET.match(spec.strip())
    if m:
        return random_set(int(m.group(1)), m.group(2))
    names = [n.strip() for n in spec.split(",")]
    if len(names) != 3:
        raise VariantError("a variant set is SBC,EEPROM,MCU (for example %s) or seed:N:<flavor> (for example "
                           "seed:7:aurix), got %r" % (default_set("aurix"), spec))
    problems, parts = [], {}
    for kind, name in zip(KINDS, names):
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t2-tools-variants-py-1 t2-tools-variants-py-2 t2-tools-variants-py-3 t2-tools-variants-py-4
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_variants.py`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Ran 37 tests`, then `OK`, then `RESULT (aurix, reference): 248/248 passed` and `RESULT (spc58, reference): 249/249 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_variants.py tools/variants.py
git commit -m "feat(mcal-lab): random variant sets seed:N:<flavor>, drawn from the shipped ranges and proven solvable" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 3: Datasheet pages: LSBC and LEE25

**Files:**
- Create: `tools/datasheet.py`
- Modify: `tools/build.py` (the `Datasheet` Python test suite at step 0)
- Test: `tests/test_datasheet.py`

**Interfaces:**
- Consumes: `variants.load_set`, `variants.number`.
- Produces: `datasheet.pages(vs)` (dict: page key to HTML text), `datasheet.write_pages(vs, out_dir) -> list of keys`, `datasheet.lsbc(vs)`, `datasheet.lee25(vs)`, the helpers `page`, `section`, `sub`, `table`, `hz`, `ms`, `timing_svg(cpol, cpha, msb, lead_label, trail_label, idle_label)`, `mode_text`, `source_of`, `PAGES`, `BUILDERS`, `main(argv)`. Section ids are `s<N>` (`<section>`) and `s<N>-<M>` (`<h3>`).

Every value on a page comes from the set; every name is HTML-escaped. The pages state what the models in `vmcu/dev_sbc.c`, `vmcu/dev_eeprom.c` and `vmcu/spi_wire.h` do (register addresses, status bits, CRC over the two bytes MSB first with no final XOR, one-frame-late reply).

- [ ] **Step 1: Write the failing tests**

`tests/test_datasheet.py`:

```python id=t3-tests-test-datasheet-py create=tests/test_datasheet.py
#!/usr/bin/env python3
"""test_datasheet.py - step 0: the datasheet pages of a variant set have their fixed section numbers
and show the values of the variant files. Run:
    python tests/test_datasheet.py
"""
import contextlib
import io
import os
import re
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import datasheet  # noqa: E402
import variants  # noqa: E402

SECTIONS = {
    "lsbc": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s4-5", "s5", "s6"],
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
}


def text(page):
    """Visible text of a page: tags removed, entities kept as written."""
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", page))


def ids(page):
    return re.findall(r'<(?:section|h3) id="([^"]+)"', page)


class Sections(unittest.TestCase):
    def test_every_shipped_chip_has_the_fixed_sections(self):
        for sbc in ("SBC-A", "SBC-B", "SBC-C"):
            for ee in ("EE-A", "EE-B"):
                pages = datasheet.pages(variants.load_set("%s,%s,aurix-1" % (sbc, ee)))
                for key, want in SECTIONS.items():
                    with self.subTest(set=(sbc, ee), page=key):
                        self.assertEqual(ids(pages[key]), want)

    def test_random_set_has_the_same_sections(self):
        pages = datasheet.pages(variants.load_set("seed:7:aurix"))
        for key, want in SECTIONS.items():
            self.assertEqual(ids(pages[key]), want)

    def test_pages_are_repeatable(self):
        vs = variants.load_set("seed:7:spc58")
        self.assertEqual(datasheet.pages(vs), datasheet.pages(vs))


class Lsbc(unittest.TestCase):
    def test_crc_variant(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-B,EE-A,aurix-1")))
        for want in ("Variant SBC-B", "exactly 24 bits", "Polynomial 0x1D , initial value 0xFF", "SPI mode 0 (CPOL = 0, CPHA = 0)",
                     "f SCLK SCLK frequency 2 MHz", "t LEAD CSN falling to the first SCLK edge 500 ns", "t IDLE CSN high between two frames 2000 ns",
                     "between 15 ms and 25 ms", "After 2 fails", "device identification: 0xB2", "7:0 CRC"):
            self.assertIn(want, t)

    def test_16_bit_variant_has_no_crc(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("exactly 16 bits", "This variant has no CRC", "SPI mode 1 (CPOL = 0, CPHA = 1)", "sampled on the falling edge",
                     "15 R/W", "After 3 fails"):
            self.assertIn(want, t)
        self.assertNotIn("7:0 CRC", t)

    def test_mode_3_samples_on_the_rising_edge_and_idles_high(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-C,EE-A,aurix-1")))
        self.assertIn("SPI mode 3 (CPOL = 1, CPHA = 1). SCLK is high while CS is high. SDI is sampled on the rising edge", t)
        self.assertIn("After 1 fail the SBC", t)

    def test_timing_diagram_numbers_the_first_bits(self):
        page = datasheet.lsbc(variants.load_set("SBC-B,EE-A,aurix-1"))
        self.assertEqual(re.findall(r">bit (\d+)<", page), ["23", "22", "21", "20"])


class Lee25(unittest.TestCase):
    def test_values(self):
        t = text(datasheet.lee25(variants.load_set("SBC-A,EE-B,aurix-1")))
        for want in ("131072 bytes (128 KiB), 64-byte pages", "24-bit addresses (3 address bytes)", "t WC write cycle time 3 ms",
                     "f SCK SCK frequency 10 MHz", "one CS-low period", "Modes 0 (CPOL = 0, CPHA = 0) and 3", "0x02 WRITE 3 address bytes, 1..64 data bytes"):
            self.assertIn(want, t)
        self.assertEqual(re.findall(r">bit (\d+)<", datasheet.lee25(variants.load_set("SBC-A,EE-B,aurix-1"))), ["7", "6", "5", "4"])


class Output(unittest.TestCase):
    def test_names_are_escaped(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        vs["name"] = "x<y>&"
        page = datasheet.lsbc(vs)
        self.assertNotIn("x<y>", page)
        self.assertIn("x&lt;y&gt;&amp;", page)

    def test_footer_names_the_source(self):
        self.assertIn("from devices/sbc/SBC-A.json", datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("from the random set seed:7:aurix", datasheet.lee25(variants.load_set("seed:7:aurix")))

    def test_command_line_writes_the_pages(self):
        with tempfile.TemporaryDirectory() as out:
            with contextlib.redirect_stdout(io.StringIO()) as o:
                self.assertEqual(datasheet.main(["SBC-B,EE-A,spc58-2", "--out", out]), 0)
            self.assertEqual(sorted(os.listdir(out)), ["lee25.html", "lsbc.html"])
            self.assertIn("for SBC-B,EE-A,spc58-2", o.getvalue())

    def test_command_line_reports_a_bad_set(self):
        with contextlib.redirect_stdout(io.StringIO()) as o:
            self.assertEqual(datasheet.main(["SBC-X,EE-A,aurix-1", "--out", "unused"]), 1)
        self.assertIn("ERROR devices/sbc/SBC-X.json: no such sbc variant", o.getvalue())


if __name__ == "__main__":
    unittest.main()
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t3-tests-test-datasheet-py
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_datasheet.py`
Expected: `ModuleNotFoundError: No module named 'datasheet'`

- [ ] **Step 3: Write `tools/datasheet.py` and register the suite**

`tools/build.py` (1 edit):

```python id=t3-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND

# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (7, "Gen", "test_gen.py")]


=======

# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (0, "Datasheet", "test_datasheet.py"), (7, "Gen", "test_gen.py")]


>>>>>>> REPLACE
```

`tools/datasheet.py`:

```python id=t3-tools-datasheet-py create=tools/datasheet.py
#!/usr/bin/env python3
"""datasheet.py - the datasheet pages of a variant set, as printable HTML.

    python tools/datasheet.py SBC-B,EE-A,spc58-2 --out DIR     write the pages of a set into DIR
    python tools/datasheet.py seed:7:aurix --out DIR           the same for a random set

Pages: lsbc (system basis chip), lee25 (EEPROM). Both chips are made-up lab parts. Section numbers
are the same for every variant, so checker messages and hints can cite them ("LSBC §4.2").
Every value comes from the variant files (devices/*/<name>.json) through variants.load_set.
Standard library only.
"""
import html
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, load_set, number  # noqa: E402

CSS = """
body { font: 15px/1.5 system-ui, sans-serif; color: #1d2330; max-width: 980px; margin: 0 auto; padding: 24px; }
header { border-bottom: 3px solid #1d2330; margin-bottom: 18px; }
.kind { text-transform: uppercase; letter-spacing: .08em; font-size: 12px; color: #5b6475; margin: 0; }
h1 { margin: 4px 0; font-size: 28px; }
.variant { margin: 0 0 8px; color: #3d4556; }
nav a { margin-right: 14px; }
h2 { border-bottom: 1px solid #c9ced8; padding-bottom: 3px; margin-top: 30px; }
h3 { margin-bottom: 6px; }
table { border-collapse: collapse; margin: 8px 0 14px; }
th, td { border: 1px solid #c9ced8; padding: 4px 10px; text-align: left; vertical-align: top; }
th { background: #eef1f6; }
td.num { text-align: right; font-variant-numeric: tabular-nums; }
code { font: 13px ui-monospace, Consolas, monospace; background: #f3f4f7; padding: 0 3px; }
svg { display: block; margin: 8px 0 16px; max-width: 100%; }
svg text { font: 12px system-ui, sans-serif; }
footer { margin-top: 36px; border-top: 1px solid #c9ced8; padding-top: 8px; font-size: 12px; color: #5b6475; }
@media print { nav { display: none; } body { padding: 0; } h2 { break-after: avoid; } section { break-inside: avoid-page; } }
"""

PAGES = [("lsbc", "LSBC"), ("lee25", "LEE25")]
e = html.escape


def hz(v):
    """4000000 -> '4 MHz', 2500000 -> '2.5 MHz'."""
    return ("%g MHz" % (v / 1e6)) if v >= 1000000 else ("%g kHz" % (v / 1e3))


def ms(us):
    return "%g ms" % (us / 1000)


def table(head, rows, num=()):
    """HTML table; num lists the column indexes to right-align."""
    out = "<table><tr>%s</tr>\n" % "".join("<th>%s</th>" % h for h in head)
    for r in rows:
        out += "<tr>%s</tr>\n" % "".join('<td class="num">%s</td>' % c if i in num else "<td>%s</td>" % c for i, c in enumerate(r))
    return out + "</table>\n"


def section(num, title, body):
    return '<section id="s%s">\n<h2>§%s %s</h2>\n%s</section>\n' % (num, num, title, body)


def sub(num, title, body):
    return '<h3 id="s%s">§%s %s</h3>\n%s' % (num.replace(".", "-"), num, title, body)


def page(vs, key, kind, title, variant_name, source, sections):
    nav = "".join('<a href="%s.html">%s</a>' % (k, label) for k, label in PAGES)
    return ("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s · %s</title>\n<style>%s</style>\n</head>\n"
            "<body>\n<header>\n<p class=\"kind\">%s</p>\n<h1>%s</h1>\n<p class=\"variant\">Variant <b>%s</b> · variant set <code>%s</code></p>\n"
            "<nav>%s</nav>\n</header>\n<main>\n%s</main>\n<footer>Generated by tools/datasheet.py from %s. A made-up lab part: "
            "it copies no real chip. Section numbers are the same for every variant.</footer>\n</body>\n</html>\n") % (
        e(title), e(variant_name), CSS, e(kind), e(title), e(variant_name), e(vs["name"]), nav, "".join(sections), e(source))


def source_of(vs, kind):
    name = vs[kind]["name"]
    return "devices/%s/%s.json" % (kind, name) if not vs["name"].startswith("seed:") else "the random set %s" % vs["name"]


# ----------------------------------------------------------------------------- timing diagram
def timing_svg(cpol, cpha, msb, lead_label, trail_label, idle_label):
    """CS, SCLK and data lines of one frame (its first four bits, msb first) with the three CS times marked."""
    x0, lead, half, n = 70, 60, 30, 4
    xs = x0 + lead                        # first SCLK edge
    xe = xs + 2 * half * n                # last SCLK edge
    xc = xe + 60                          # CS rises
    xi = xc + 70                          # next CS falls
    yc, ys, yd = 30, 90, 150              # CS, SCLK, data rows (high level; low = +24)

    def lvl(y, high):
        return y if high else y + 24

    cs = "M20,%d H%d V%d H%d V%d H%d V%d H%d" % (lvl(yc, 1), x0, lvl(yc, 0), xc, lvl(yc, 1), xi, lvl(yc, 0), xi + 40)
    idle = cpol == 1
    d = "M20,%d H%d" % (lvl(ys, idle), xs)
    x = xs
    for _ in range(2 * n):
        idle = not idle
        d += " V%d H%d" % (lvl(ys, idle), x + half)
        x += half
    d += " H%d" % (xi + 40)
    # each bit is valid around its sampling edge: CPHA 0 samples on leading edges, CPHA 1 on trailing edges
    first = xs - half if cpha == 0 else xs
    cells = ""
    for i in range(n):
        a = first + i * 2 * half
        cells += '<path d="M%d,%d L%d,%d H%d L%d,%d L%d,%d H%d Z" fill="#eef1f6" stroke="#1d2330"/>' % (
            a, yd + 12, a + 5, yd, a + 2 * half - 5, a + 2 * half, yd + 12, a + 2 * half - 5, yd + 24, a + 5)
        cells += '<text x="%d" y="%d" text-anchor="middle">bit %d</text>' % (a + half, yd + 16, msb - i)
    sample = [xs + (0 if cpha == 0 else half) + 2 * half * i for i in range(n)]
    marks = "".join('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#c0392b" stroke-dasharray="3,3"/>' % (s, ys - 8, s, yd + 30) for s in sample)

    def span(a, b, y, label):
        return ('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#1d2330" marker-start="url(#a)" marker-end="url(#a)"/>'
                '<text x="%d" y="%d" text-anchor="middle">%s</text>' % (a, y, b, y, (a + b) // 2, y - 5, e(label)))

    return ('<svg viewBox="0 0 %d 220" width="%d" height="220" role="img" aria-label="SPI frame timing">'
            '<defs><marker id="a" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">'
            '<path d="M0,0 L10,5 L0,10 z"/></marker></defs>'
            '<text x="0" y="%d">CS</text><path d="%s" fill="none" stroke="#1d2330" stroke-width="2"/>'
            '<text x="0" y="%d">SCLK</text><path d="%s" fill="none" stroke="#1d2330" stroke-width="2"/>'
            '<text x="0" y="%d">data</text>%s%s%s%s%s'
            '<text x="%d" y="214" fill="#c0392b">dashed: the receiver samples</text></svg>\n') % (
        xi + 60, xi + 60, yc + 16, cs, ys + 16, d, yd + 16, cells, marks,
        span(x0, xs, yc - 8 + 0, lead_label), span(xe, xc, yc - 8, trail_label), span(xc, xi, yc - 8, idle_label), xs)


def mode_text(mode, receiver, driver):
    cpol, cpha = mode >> 1, mode & 1
    idle = "high" if cpol else "low"
    lead_edge = "falling" if cpol else "rising"
    trail_edge = "rising" if cpol else "falling"
    sample = trail_edge if cpha else lead_edge
    return ("<p><b>SPI mode %d</b> (CPOL = %d, CPHA = %d). SCLK is %s while CS is high. %s is sampled on the %s edge of SCLK; "
            "%s changes on the %s edge%s.</p>\n") % (
        mode, cpol, cpha, idle, receiver, sample, driver, lead_edge if cpha else trail_edge,
        "" if cpha else ", and its first bit is valid as soon as CS falls")


# ----------------------------------------------------------------------------- LSBC
def lsbc(vs):
    s = vs["sbc"]
    bits, crc, mode = s["frameBits"], s["crc"], s["mode"]
    feats = ["SPI slave, mode %d, MSB first, %d-bit frames%s" % (mode, bits, " with CRC-8" if crc else ""),
             "Device ID <code>0x%02X</code> in register DEV_ID" % number(s["devId"]),
             "Window watchdog: trigger between %s and %s after the previous trigger; reset after %d fail%s" % (
                 ms(s["wdOpenUs"]), ms(s["wdCloseUs"]), s["wdFailLimit"], "" if s["wdFailLimit"] == 1 else "s"),
             "Status register with SPI, CRC and watchdog error flags (read clears)",
             "Each reply is one frame late: the answer to frame N comes in frame N+1"]
    pins = table(["Pin", "Direction", "Function"], [
        ["CSN", "input", "chip select, <b>active low</b>; a frame is the time CSN is low"],
        ["SCLK", "input", "SPI clock from the master"],
        ["SDI", "input", "serial data in (from the master's MOSI)"],
        ["SDO", "output", "serial data out (to the master's MISO); high impedance while CSN is high"],
        ["RSTN", "output", "reset output to the MCU, low after the watchdog fail limit"]])
    timing = table(["Symbol", "Parameter", "Min", "Max"], [
        ["f<sub>SCLK</sub>", "SCLK frequency", "", hz(s["sclkMaxHz"])],
        ["t<sub>LEAD</sub>", "CSN falling to the first SCLK edge", "%d ns" % s["csLeadMinNs"], ""],
        ["t<sub>TRAIL</sub>", "last SCLK edge to CSN rising", "%d ns" % s["csTrailMinNs"], ""],
        ["t<sub>IDLE</sub>", "CSN high between two frames", "%d ns" % s["csIdleMinNs"], ""]], num=(2, 3))
    fmt = [["15", "R/W", "1 = write the data byte to the register, 0 = read the register"],
           ["14:8", "ADDR", "register address (§5)"],
           ["7:0", "DATA", "data to write; ignored on a read"]]
    if crc:
        fmt = [["23", "R/W", fmt[0][2]], ["22:16", "ADDR", fmt[1][2]], ["15:8", "DATA", fmt[2][2]],
               ["7:0", "CRC", "CRC-8 over bits 23:8 (§4.4)"]]
    frame = ("<p>A frame is exactly <b>%d bits</b>, sent MSB first while CSN is low. A frame of any other length, a frame "
             "with a wrong CRC, and a frame that starts less than t<sub>IDLE</sub> after the previous one are ignored, and "
             "STATUS.SPIERR or STATUS.CRCERR is set.</p>\n" % bits) + table(["Bits", "Field", "Meaning"], fmt)
    reply = ("<p>SDO in frame N carries the global status byte (bits %s) and the DATA byte requested by frame N−1 (bits %s)%s. "
             "To read a register, send the read frame, then any frame (for example the next command) to receive the answer.</p>\n") % (
        "23:16" if crc else "15:8", "15:8" if crc else "7:0", ", followed by a CRC-8 over those 16 bits" if crc else "")
    if crc:
        crc_text = ("<p>Polynomial <code>0x%02X</code>, initial value <code>0x%02X</code>, computed MSB first over the two "
                    "bytes before it (R/W + ADDR, then DATA), no final XOR. The SBC checks the CRC of every frame and "
                    "sends one with every reply.</p>\n") % (number(crc["poly"]), number(crc["init"]))
    else:
        crc_text = "<p>This variant has no CRC: frames are 16 bits.</p>\n"
    regs = table(["Address", "Name", "Access", "Description"], [
        ["0x00", "DEV_ID", "R", "device identification: <code>0x%02X</code>" % number(s["devId"])],
        ["0x01", "MODE", "R/W", "0 INIT (after reset), 1 NORMAL, 2 STANDBY, 3 SLEEP; other values set SPIERR"],
        ["0x02", "WD_CFG", "R/W", "bit 0 EN: watchdog enabled (1 after reset); writable only in INIT"],
        ["0x03", "WD_TRIG", "W", "any write triggers the watchdog (§6)"],
        ["0x04", "STATUS", "R, clears on read", "bit 0 SPIERR (frame length, timing, or a bad register access), "
         "bit 1 CRCERR, bit 2 WDFAIL, bit 3 WAKE"],
        ["0x05", "RST_CNT", "R", "number of watchdog resets since power-up"]])
    wd = ("<p>The watchdog starts when MODE goes from INIT to NORMAL with WD_CFG.EN = 1. Each write to WD_TRIG must come "
          "<b>between %s and %s</b> after the previous one (the first one after the switch to NORMAL). A trigger before the "
          "window opens, or no trigger before it closes, counts as a fail and sets STATUS.WDFAIL; a missed window starts the "
          "next one where it closed. After <b>%d</b> fail%s the SBC pulls RSTN low and resets the MCU.</p>\n") % (
        ms(s["wdOpenUs"]), ms(s["wdCloseUs"]), s["wdFailLimit"], "" if s["wdFailLimit"] == 1 else "s")
    return page(vs, "lsbc", "Lab datasheet · system basis chip", "LSBC system basis chip", s["name"], source_of(vs, "sbc"), [
        section(1, "Features", "<ul>%s</ul>\n" % "".join("<li>%s</li>" % f for f in feats)),
        section(2, "Pinout", pins),
        section(3, "Timing", sub("3.1", "SPI timing", timing) + sub("3.2", "Timing diagram",
                timing_svg(mode >> 1, mode & 1, bits - 1, "tLEAD", "tTRAIL", "tIDLE"))),
        section(4, "SPI protocol and frame format", sub("4.1", "Frame format", frame) +
                sub("4.2", "SPI mode", mode_text(mode, "SDI", "SDO")) +
                sub("4.3", "Bit order", "<p>MSB first, in every frame and every field.</p>\n") +
                sub("4.4", "CRC", crc_text) + sub("4.5", "Reply", reply)),
        section(5, "Registers", regs),
        section(6, "Watchdog", wd)])


# ----------------------------------------------------------------------------- LEE25
def lee25(vs):
    d = vs["eeprom"]
    ab = d["addressBytes"]
    feats = ["%d bytes (%d KiB), %d-byte pages" % (d["sizeBytes"], d["sizeBytes"] // 1024, d["pageSize"]),
             "%d-bit addresses (%d address bytes)" % (ab * 8, ab),
             "Write cycle time t<sub>WC</sub> %s" % ms(d["twcUs"]),
             "SPI modes 0 and 3, MSB first, 8-bit words, up to %s" % hz(d["sclkMaxHz"]),
             "Block protection of the upper quarter, half or all of the array"]
    pins = table(["Pin", "Direction", "Function"], [
        ["CS", "input", "chip select, <b>active low</b>; every command is one CS-low period"],
        ["SCK", "input", "SPI clock"],
        ["SI", "input", "serial data in (from the master's MOSI)"],
        ["SO", "output", "serial data out (to the master's MISO); high impedance while CS is high"]])
    timing = table(["Symbol", "Parameter", "Min", "Max"], [
        ["f<sub>SCK</sub>", "SCK frequency", "", hz(d["sclkMaxHz"])],
        ["t<sub>CSS</sub>", "CS falling to the first SCK edge (lead)", "%d ns" % d["csLeadMinNs"], ""],
        ["t<sub>CSH</sub>", "last SCK edge to CS rising (trail)", "%d ns" % d["csTrailMinNs"], ""],
        ["t<sub>CSD</sub>", "CS high between two commands (idle)", "%d ns" % d["csIdleMinNs"], ""],
        ["t<sub>WC</sub>", "write cycle time", "", ms(d["twcUs"])]], num=(2, 3))
    proto = ("<p>The command byte, the %d address bytes and the data bytes of one command are sent in <b>one CS-low period</b>. "
             "If CS rises in the middle of a command, the command is aborted; a WRITE aborted before its last data byte writes "
             "nothing. The chip select must therefore stay low across the whole command, including every data byte.</p>\n") % ab
    modes = ("<p>Modes 0 (CPOL = 0, CPHA = 0) and 3 (CPOL = 1, CPHA = 1) are both accepted: SI is sampled on the rising edge "
             "of SCK and SO changes on the falling edge.</p>\n")
    addr = ("<p>Addresses are %d bytes, MSB first. A WRITE that runs past the end of a %d-byte page wraps to the start of the "
            "same page. A READ continues to the next address until CS rises.</p>\n") % (ab, d["pageSize"])
    status = table(["Bit", "Name", "Meaning"], [
        ["0", "WIP", "write in progress: 1 for t<sub>WC</sub> after a WRITE or WRSR; every command except RDSR is ignored meanwhile"],
        ["1", "WEL", "write enable latch: set by WREN; cleared by WRDI and after every WRITE or WRSR"],
        ["3:2", "BP1:BP0", "block protection: 0 none, 1 the upper quarter, 2 the upper half, 3 all; writes into a protected "
         "area are ignored silently"],
        ["7:4", "—", "read as 0"]])
    cmds = table(["Opcode", "Name", "Then", "Description"], [
        ["0x06", "WREN", "—", "set WEL"],
        ["0x04", "WRDI", "—", "clear WEL"],
        ["0x05", "RDSR", "status byte out", "read the status register (§5)"],
        ["0x01", "WRSR", "status byte in", "write BP1:BP0; needs WEL"],
        ["0x03", "READ", "%d address bytes, data out" % ab, "read from the address on"],
        ["0x02", "WRITE", "%d address bytes, 1..%d data bytes" % (ab, d["pageSize"]), "write within one page; needs WEL; "
         "WIP is 1 for t<sub>WC</sub> afterwards"]])
    return page(vs, "lee25", "Lab datasheet · SPI EEPROM", "LEE25 SPI EEPROM", d["name"], source_of(vs, "eeprom"), [
        section(1, "Features", "<ul>%s</ul>\n" % "".join("<li>%s</li>" % f for f in feats)),
        section(2, "Pinout", pins),
        section(3, "Timing", sub("3.1", "SPI timing", timing) + sub("3.2", "Timing diagram (mode 0)",
                timing_svg(0, 0, 7, "tCSS", "tCSH", "tCSD"))),
        section(4, "SPI protocol", sub("4.1", "Commands and chip select", proto) + sub("4.2", "SPI modes", modes) +
                sub("4.3", "Bit order and word size", "<p>MSB first, 8-bit words.</p>\n") + sub("4.4", "Addresses", addr)),
        section(5, "Status register", status),
        section(6, "Commands", cmds)])


BUILDERS = {"lsbc": lsbc, "lee25": lee25}


def pages(vs):
    """{page key: HTML text} for a variant set."""
    return {k: BUILDERS[k](vs) for k, _ in PAGES}


def write_pages(vs, out):
    os.makedirs(out, exist_ok=True)
    texts = pages(vs)
    for k, text in texts.items():
        with open(os.path.join(out, k + ".html"), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    return sorted(texts)


def main(argv):
    if len(argv) != 3 or argv[1] != "--out":
        print(__doc__.strip())
        return 2
    try:
        vs = load_set(argv[0])
    except VariantError as err:
        print("ERROR " + str(err).replace("\n", "\nERROR "))
        return 1
    names = write_pages(vs, argv[2])
    print("wrote %d pages for %s in %s" % (len(names), vs["name"], argv[2]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t3-tools-build-py-1 t3-tools-datasheet-py
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_datasheet.py`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Ran 12 tests`, then `OK`, then `RESULT (aurix, reference): 260/260 passed` and `RESULT (spc58, reference): 261/261 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_datasheet.py tools/build.py tools/datasheet.py
git commit -m "feat(mcal-lab): LSBC and LEE25 datasheet pages" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 4: Datasheet pages: MCU, Board, Requirements and the index

**Files:**
- Modify: `tools/datasheet.py`
- Test: `tests/test_datasheet.py` (classes `Mcu`, `Board`, `Requirements`; `SECTIONS` for the new pages)

**Interfaces:**
- Consumes: `variants.pin_by_name`, `variants.pin_text` (Task 2).
- Produces: `datasheet.mcu(vs)`, `datasheet.board(vs)`, `datasheet.requirements_page(vs)`, `datasheet.index(vs)`; `datasheet.requirements(vs) -> (traffic, budgets)` with traffic a list of (name, period in ms, deadline text) and budgets a dict of name to percent (M3 reads it); `datasheet.miso_choices(vs)` (list of value and pin-name pairs); `datasheet.board_nets(vs)`; `source_of(vs, *kinds)` now takes several kinds. `pages(vs)` returns six keys: `lsbc`, `lee25`, `mcu`, `board`, `requirements`, `index`.

The MCU page gives the formulas of `vmcu/aurix/regs.h` and `vmcu/spc58/regs.h` (QSPI: f<sub>SCLK</sub> = f<sub>QSPI</sub> / ((TQ+1)(Q+1)(A+B+C+1)), CS times in units of (TQ+1)(Q+1) clocks, `ECON.CPH = 1` is CPHA 0; DSPI: f<sub>PER</sub> × (1+DBR) / (PBR × BR), delays prescaler × 2<sup>scaler+1</sup>). The MISO select table puts the board's pin at its value and free pins of the same port (no other SPI signal) at the other values 0..7.

- [ ] **Step 1: Write the failing tests**

`tests/test_datasheet.py` (6 edits):

```python id=t4-tests-test-datasheet-py-1 replace=tests/test_datasheet.py
<<<<<<< FIND
#!/usr/bin/env python3
"""test_datasheet.py - step 0: the datasheet pages of a variant set have their fixed section numbers
and show the values of the variant files. Run:
    python tests/test_datasheet.py
"""
=======
#!/usr/bin/env python3
"""test_datasheet.py - step 0: the datasheet pages of a variant set (LSBC, LEE25, MCU, board,
requirements, index) have their fixed section numbers and show the values of the variant files. Run:
    python tests/test_datasheet.py
"""
>>>>>>> REPLACE
```

```python id=t4-tests-test-datasheet-py-2 replace=tests/test_datasheet.py
<<<<<<< FIND
    "lsbc": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s4-5", "s5", "s6"],
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
}

=======
    "lsbc": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s4-5", "s5", "s6"],
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
    "mcu": ["s1", "s1-1", "s2", "s2-1", "s2-2", "s2-3", "s2-4", "s2-5", "s3", "s3-1", "s3-2", "s4", "s5"],
    "board": ["s1", "s2", "s3"],
    "requirements": ["s1", "s2"],
    "index": ["s1"],
}

>>>>>>> REPLACE
```

```python id=t4-tests-test-datasheet-py-3 replace=tests/test_datasheet.py
<<<<<<< FIND

class Sections(unittest.TestCase):
    def test_every_shipped_chip_has_the_fixed_sections(self):
        for sbc in ("SBC-A", "SBC-B", "SBC-C"):
            for ee in ("EE-A", "EE-B"):
                pages = datasheet.pages(variants.load_set("%s,%s,aurix-1" % (sbc, ee)))
                for key, want in SECTIONS.items():
                    with self.subTest(set=(sbc, ee), page=key):
                        self.assertEqual(ids(pages[key]), want)

    def test_random_set_has_the_same_sections(self):
=======

class Sections(unittest.TestCase):
    def test_every_shipped_variant_has_the_fixed_sections(self):
        for sbc in ("SBC-A", "SBC-B", "SBC-C"):
            for ee in ("EE-A", "EE-B"):
                for mcu in ("aurix-1", "aurix-2", "spc58-1", "spc58-2"):
                    pages = datasheet.pages(variants.load_set("%s,%s,%s" % (sbc, ee, mcu)))
                    self.assertEqual(sorted(pages), sorted(SECTIONS))
                    for key, want in SECTIONS.items():
                        with self.subTest(set=(sbc, ee, mcu), page=key):
                            self.assertEqual(ids(pages[key]), want)

    def test_every_page_links_to_all_pages(self):
        for key, page in datasheet.pages(variants.load_set("SBC-A,EE-A,aurix-1")).items():
            for target in ("index", "lsbc", "lee25", "mcu", "board", "requirements"):
                self.assertIn('href="%s.html"' % target, page, key)

    def test_random_set_has_the_same_sections(self):
>>>>>>> REPLACE
```

```python id=t4-tests-test-datasheet-py-4 replace=tests/test_datasheet.py
<<<<<<< FIND


class Output(unittest.TestCase):
    def test_names_are_escaped(self):
=======


class Mcu(unittest.TestCase):
    def test_aurix(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("AURIX-style lab MCU", "f QSPI , the module clock of QSPI0, is 100 MHz", "hold 4 frames",
                     "ECON.CPH = 1 latches data on the leading edge, which is SPI CPHA 0", "SCLK P15.3 ALT3: QSPI0 SCLK clock out",
                     "CS1 P15.1 ALT3: QSPI0 CS1", "QSPI0 PISEL.MRIS (bits 2:0)", "1 P15.7", "(TQ + 1) × (Q + 1) × (A + B + C + 1)"):
            self.assertIn(want, t)

    def test_spc58(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,spc58-2")))
        for want in ("SPC58-style lab MCU", "f PER , the module clock of DSPI_0, is 40 MHz", "hold 5 frames", "CS0 PC3 ALT2: DSPI_0 CS0",
                     "SIUL2 IMCR40 (DSPI_0 SIN)", "3 PC2", "f PER × (1 + DBR) / (PBR × BR)", "MSCR: SSS = n with OBE = 1"):
            self.assertIn(want, t)

    def test_miso_table_names_the_board_pin_once_and_no_other_spi_pin(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-A,EE-A,aurix-2", "SBC-A,EE-A,spc58-1", "SBC-A,EE-A,spc58-2", "seed:5:spc58"):
            vs = variants.load_set(spec)
            rows = datasheet.miso_choices(vs)
            pins = vs["mcu"]["pins"]
            with self.subTest(spec):
                self.assertEqual([v for v, p in rows], list(range(8)))
                self.assertEqual(dict(rows)[pins["miso"]["select"]], pins["miso"]["pin"])
                names = [p for v, p in rows]
                self.assertEqual(len(set(names)), 8)
                self.assertFalse({pins[k]["pin"] for k in ("sclk", "mosi", "cs0", "cs1")} & set(names))


class Board(unittest.TestCase):
    def test_nets_follow_the_board(self):
        t = text(datasheet.board(variants.load_set("SBC-B,EE-B,spc58-2")))
        for want in ("SPI_CS0_N PC3 (CS0) EEPROM CS", "SPI_CS1_N PC4 (CS1) SBC CSN", "SPI_MISO PC2 (MISO) SBC SDO, EEPROM SO",
                     "The SBC is on CS1 and the EEPROM on CS0", "no pull resistor"):
            self.assertIn(want, t)

    def test_pull_resistor_is_drawn_only_when_fitted(self):
        self.assertIn("10 kΩ to VDD", datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("10 kΩ pull-up", text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1"))))
        self.assertNotIn("10 kΩ to", datasheet.board(variants.load_set("SBC-A,EE-A,aurix-2")))
        down = variants.load_set("SBC-A,EE-A,aurix-1")
        down["mcu"]["board"]["misoPull"] = "DOWN"
        self.assertIn("10 kΩ to GND", datasheet.board(down))


class Requirements(unittest.TestCase):
    def test_traffic_comes_from_the_chips(self):
        traffic, budgets = datasheet.requirements(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertEqual([p for _, p, _ in traffic], [20.0, 10.0, 100.0])
        self.assertEqual(budgets, {"SPI bus load in any 10 ms window": 60, "CPU time in SPI interrupts": 5})
        t = text(datasheet.requirements_page(variants.load_set("SBC-B,EE-B,aurix-1")))
        for want in ("write WD_TRIG 20 ms inside the window: 15 ms to 25 ms", "read STATUS 10 ms 2 ms", "100 ms 8 ms (t WC + 5 ms)",
                     "SPI bus load in any 10 ms window 60 %"):
            self.assertIn(want, t)


class Output(unittest.TestCase):
    def test_names_are_escaped(self):
>>>>>>> REPLACE
```

```python id=t4-tests-test-datasheet-py-5 replace=tests/test_datasheet.py
<<<<<<< FIND
        self.assertIn("from devices/sbc/SBC-A.json", datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("from the random set seed:7:aurix", datasheet.lee25(variants.load_set("seed:7:aurix")))

    def test_command_line_writes_the_pages(self):
=======
        self.assertIn("from devices/sbc/SBC-A.json", datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("from the random set seed:7:aurix", datasheet.lee25(variants.load_set("seed:7:aurix")))
        self.assertIn("from devices/sbc/SBC-B.json and devices/eeprom/EE-A.json",
                      datasheet.requirements_page(variants.load_set("SBC-B,EE-A,aurix-1")))
        self.assertIn("from devices/sbc/SBC-B.json, devices/eeprom/EE-A.json and devices/mcu/aurix-1.json",
                      datasheet.index(variants.load_set("SBC-B,EE-A,aurix-1")))

    def test_command_line_writes_the_pages(self):
>>>>>>> REPLACE
```

```python id=t4-tests-test-datasheet-py-6 replace=tests/test_datasheet.py
<<<<<<< FIND
            with contextlib.redirect_stdout(io.StringIO()) as o:
                self.assertEqual(datasheet.main(["SBC-B,EE-A,spc58-2", "--out", out]), 0)
            self.assertEqual(sorted(os.listdir(out)), ["lee25.html", "lsbc.html"])
            self.assertIn("for SBC-B,EE-A,spc58-2", o.getvalue())

=======
            with contextlib.redirect_stdout(io.StringIO()) as o:
                self.assertEqual(datasheet.main(["SBC-B,EE-A,spc58-2", "--out", out]), 0)
            self.assertEqual(sorted(os.listdir(out)), ["board.html", "index.html", "lee25.html", "lsbc.html", "mcu.html", "requirements.html"])
            self.assertIn("for SBC-B,EE-A,spc58-2", o.getvalue())

>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t4-tests-test-datasheet-py-1 t4-tests-test-datasheet-py-2 t4-tests-test-datasheet-py-3 t4-tests-test-datasheet-py-4 t4-tests-test-datasheet-py-5 t4-tests-test-datasheet-py-6
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_datasheet.py`
Expected: `Ran 19 tests`, then `FAILED (failures=3, errors=8)` (`datasheet.mcu`, `board`, `requirements` and `index` do not exist yet, and `pages` has two keys)

- [ ] **Step 3: Add the MCU, Board, Requirements and index pages**

`tools/datasheet.py` (6 edits):

```python id=t4-tools-datasheet-py-1 replace=tools/datasheet.py
<<<<<<< FIND
    python tools/datasheet.py seed:7:aurix --out DIR           the same for a random set

Pages: lsbc (system basis chip), lee25 (EEPROM). Both chips are made-up lab parts. Section numbers
are the same for every variant, so checker messages and hints can cite them ("LSBC §4.2").
Every value comes from the variant files (devices/*/<name>.json) through variants.load_set.
=======
    python tools/datasheet.py seed:7:aurix --out DIR           the same for a random set

Pages: lsbc (system basis chip), lee25 (EEPROM), mcu (clocks, SPI unit, pin mux), board (schematic and
nets), requirements (traffic and budgets), plus index.html. The chips are made-up lab parts. Section numbers
are the same for every variant, so checker messages and hints can cite them ("LSBC §4.2").
Every value comes from the variant files (devices/*/<name>.json) through variants.load_set.
>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-2 replace=tools/datasheet.py
<<<<<<< FIND

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, load_set, number  # noqa: E402

CSS = """
=======

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import VariantError, load_set, number, pin_by_name, pin_text  # noqa: E402

CSS = """
>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-3 replace=tools/datasheet.py
<<<<<<< FIND
"""

PAGES = [("lsbc", "LSBC"), ("lee25", "LEE25")]
e = html.escape

=======
"""

PAGES = [("lsbc", "LSBC"), ("lee25", "LEE25"), ("mcu", "MCU"), ("board", "Board"), ("requirements", "Requirements")]
e = html.escape

>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-4 replace=tools/datasheet.py
<<<<<<< FIND

def page(vs, key, kind, title, variant_name, source, sections):
    nav = "".join('<a href="%s.html">%s</a>' % (k, label) for k, label in PAGES)
    return ("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s · %s</title>\n<style>%s</style>\n</head>\n"
            "<body>\n<header>\n<p class=\"kind\">%s</p>\n<h1>%s</h1>\n<p class=\"variant\">Variant <b>%s</b> · variant set <code>%s</code></p>\n"
=======

def page(vs, key, kind, title, variant_name, source, sections):
    nav = "".join('<a href="%s.html">%s</a>' % (k, label) for k, label in [("index", "All pages")] + PAGES)
    return ("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>%s · %s</title>\n<style>%s</style>\n</head>\n"
            "<body>\n<header>\n<p class=\"kind\">%s</p>\n<h1>%s</h1>\n<p class=\"variant\">Variant <b>%s</b> · variant set <code>%s</code></p>\n"
>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-5 replace=tools/datasheet.py
<<<<<<< FIND


def source_of(vs, kind):
    name = vs[kind]["name"]
    return "devices/%s/%s.json" % (kind, name) if not vs["name"].startswith("seed:") else "the random set %s" % vs["name"]


=======


def source_of(vs, *kinds):
    """The variant files a page is made from: 'devices/sbc/SBC-A.json and devices/eeprom/EE-A.json'."""
    if vs["name"].startswith("seed:"):
        return "the random set %s" % vs["name"]
    files = ["devices/%s/%s.json" % (k, vs[k]["name"]) for k in kinds]
    return files[0] if len(files) == 1 else "%s and %s" % (", ".join(files[:-1]), files[-1])


>>>>>>> REPLACE
```

```python id=t4-tools-datasheet-py-6 replace=tools/datasheet.py
<<<<<<< FIND


BUILDERS = {"lsbc": lsbc, "lee25": lee25}


def pages(vs):
    """{page key: HTML text} for a variant set."""
    return {k: BUILDERS[k](vs) for k, _ in PAGES}


=======


# ----------------------------------------------------------------------------- MCU
UNIT = {
    "aurix": {
        "title": "AURIX-style lab MCU", "clock": "f<sub>QSPI</sub>", "unit": "QSPI0",
        "regs": [["GLOBALCON", "EN (bit 24) starts the module; TQ (bits 7:0) is the time quantum shared by all channels; MS (bits 26:25) 0 = master"],
                 ["ECON0..7", "per chip-select channel: Q (5:0), A (7:6), B (9:8), C (11:10), CPH (12), CPOL (13)"],
                 ["BACONENTRY", "per frame: LAST (0), IDLE (6:4), LEAD (12:10), TRAIL (18:16), MSB (21), BYTE (22), DL (27:23), CS (31:28)"],
                 ["DATAENTRY", "a write queues {BACONENTRY, data} in the TX FIFO"],
                 ["RXEXIT", "the oldest received frame"],
                 ["SSOC", "AOL (bit cs): active level of SLSOcs, 0 = low; OEN (bit 16 + cs): the QSPI drives SLSOcs"],
                 ["PISEL", "MRIS (2:0): which pin is the MISO (MRST) input (§3.2)"],
                 ["STATUS / FLAGSCLEAR", "TXF, RXF, PT1F (frame finished) flags and their clear register"]],
        "baud": ("<p>f<sub>SCLK</sub> = f<sub>QSPI</sub> / ((TQ + 1) × (Q + 1) × (A + B + C + 1)), with TQ from GLOBALCON and "
                 "Q, A, B, C from the ECON of the channel. Q is 0..63; A, B and C are 0..3 each.</p>\n"),
        "delays": ("<p>The CS times count in units of (TQ + 1) × (Q + 1) module clocks: t<sub>LEAD</sub> = (LEAD + 1) units, "
                   "t<sub>TRAIL</sub> = (TRAIL + 1) units, t<sub>IDLE</sub> = (IDLE + 1) units, each field 0..7 in BACON. Because "
                   "the unit is shared with the baud rate, a slow CS time can force a smaller Q.</p>\n"),
        "frame": ("<p>ECON.CPOL = 1: SCLK idles high. <b>ECON.CPH = 1 latches data on the leading edge, which is SPI CPHA 0</b>; "
                  "CPH = 0 is CPHA 1. BACON.MSB = 1 sends MSB first. A frame is DL + 1 bits (2..32).</p>\n"),
        "outputs": "Port IOCR: PCx = 0x10 + n selects the push-pull output function ALTn",
        "miso": "QSPI0 PISEL.MRIS (bits 2:0)",
    },
    "spc58": {
        "title": "SPC58-style lab MCU", "clock": "f<sub>PER</sub>", "unit": "DSPI_0",
        "regs": [["MCR", "MSTR (31) master; PCSIS (23:16) inactive level of each PCS line, 1 = high; MDIS (14), HALT (0)"],
                 ["CTAR0, CTAR1", "frame attributes: DBR (31), FMSZ (30:27), CPOL (26), CPHA (25), LSBFE (24), PCSSCK (23:22), "
                  "PASC (21:20), PDT (19:18), PBR (17:16), CSSCK (15:12), ASC (11:8), DT (7:4), BR (3:0)"],
                 ["PUSHR", "a write queues a frame: CONT (31), CTAS (30:28), EOQ (27), PCS (23:16), TXDATA (15:0)"],
                 ["POPR", "the oldest received frame"],
                 ["SR", "TCF (31), EOQF (28), TFFF (25), RFDF (17), TXCTR (15:12), RXCTR (7:4)"],
                 ["RSER", "interrupt and DMA request enables"]],
        "baud": ("<p>f<sub>SCLK</sub> = f<sub>PER</sub> × (1 + DBR) / (PBR × BR), with PBR = 2, 3, 5 or 7 (CTAR.PBR 0..3) and "
                 "BR = 2, 4, 6, 8, 16, 32, … 32768 (CTAR.BR 0..15).</p>\n"),
        "delays": ("<p>t<sub>LEAD</sub> = PCSSCK × 2<sup>CSSCK + 1</sup> / f<sub>PER</sub>, t<sub>TRAIL</sub> = PASC × 2<sup>ASC + 1</sup> "
                   "/ f<sub>PER</sub>, t<sub>IDLE</sub> = PDT × 2<sup>DT + 1</sup> / f<sub>PER</sub>, where the prescalers PCSSCK, PASC "
                   "and PDT are 1, 3, 5 or 7 (field values 0..3) and the scalers CSSCK, ASC, DT are 0..15.</p>\n"),
        "frame": ("<p>CTAR.CPOL = 1: SCLK idles high. CTAR.CPHA = 1: data is captured on the trailing edge (SPI CPHA 1). "
                  "CTAR.LSBFE = 1 sends LSB first. A frame is FMSZ + 1 bits (4..16); wider data is sent as two frames with "
                  "PUSHR.CONT = 1 between them.</p>\n"),
        "outputs": "SIUL2 MSCR: SSS = n with OBE = 1 selects the output function ALTn",
        "miso": "SIUL2 IMCR40 (DSPI_0 SIN), field SSS (bits 3:0)",
    },
}
SIGNALS = [("sclk", "SCLK", "clock out"), ("mosi", "MOSI", "data out"), ("miso", "MISO", "data in"),
           ("cs0", "CS0", "chip select 0 out"), ("cs1", "CS1", "chip select 1 out")]


def miso_choices(vs):
    """(value, pin name) rows of the MISO input select: the board's pin at its value, free pins of its port
    (no other SPI signal) at the others. Values 0..7 are listed; higher values select no pin."""
    fl, m = vs["flavor"], vs["mcu"]
    pin, sel = pin_by_name(fl, m["pins"]["miso"]["pin"]), m["pins"]["miso"]["select"]
    used = {pin_by_name(fl, p["pin"]) for p in m["pins"].values()}
    free = [p for p in range(pin // 16 * 16, pin // 16 * 16 + 16) if p not in used]
    rows, k = [], pin % 16
    for v in range(max(8, sel + 1)):
        if v == sel:
            rows.append((v, pin_text(fl, pin)))
        else:
            rows.append((v, pin_text(fl, free[k % len(free)])))
            k += 1
    return rows


def mcu(vs):
    m, fl = vs["mcu"], vs["flavor"]
    u = UNIT[fl]
    clock = "<p>%s, the module clock of %s, is <b>%s</b> on this board (%d Hz). It does not depend on the Mcu clock settings.</p>\n" % (
        u["clock"], u["unit"], hz(m["spiClockHz"]), m["spiClockHz"])
    unit = ("<p>%s is the only SPI unit of this MCU. The lab uses it as master with two chip-select lines, CS0 and CS1.</p>\n" % u["unit"]
            + table(["Register", "Fields and use"], u["regs"]))
    fifo = "<p>The TX and RX FIFOs hold <b>%d</b> frames each.</p>\n" % m["fifoDepth"]
    outs = table(["Signal", "Pin", "Function", "Direction"],
                 [[sig, m["pins"][k]["pin"], "ALT%d: %s %s" % (m["pins"][k]["alt"], u["unit"], sig), d]
                  for k, sig, d in SIGNALS if k != "miso"])
    outs += "<p>%s.</p>\n" % u["outputs"]
    miso = ("<p>The MISO input of %s can come from several pins; the select field %s picks one. The pin itself is configured as a "
            "plain input (GPIO input function).</p>\n" % (u["unit"], u["miso"])
            + table(["Value", "MISO from pin"], [[str(v), p] for v, p in miso_choices(vs)], num=(0,))
            + "<p>Values not listed select no pin.</p>\n")
    later = "<p>Reserved: this section is filled in with the interrupt and DMA exercises. The lab's Spi driver does not use it yet.</p>\n"
    return page(vs, "mcu", "Lab datasheet · microcontroller", u["title"], m["name"], source_of(vs, "mcu"), [
        section(1, "Clocks", sub("1.1", "SPI module clock", clock)),
        section(2, "SPI unit", sub("2.1", "Registers", unit) + sub("2.2", "FIFO depth", fifo) + sub("2.3", "Baud rate", u["baud"]) +
                sub("2.4", "Chip-select delays", u["delays"]) + sub("2.5", "Frame attributes", u["frame"])),
        section(3, "Pin mux", sub("3.1", "SPI output pins", outs) + sub("3.2", "MISO input select", miso)),
        section(4, "DMA", later),
        section(5, "Interrupt sources", later)])


# ----------------------------------------------------------------------------- board
CHIP_PINS = {"sbc": {"sclk": "SCLK", "mosi": "SDI", "miso": "SDO", "cs": "CSN"},
             "eeprom": {"sclk": "SCK", "mosi": "SI", "miso": "SO", "cs": "CS"}}
NETS = {"sclk": "SPI_SCLK", "mosi": "SPI_MOSI", "miso": "SPI_MISO", "cs0": "SPI_CS0_N", "cs1": "SPI_CS1_N"}


def board_nets(vs):
    """[(net, MCU signal key, MCU pin, [(chip, chip pin)])] of the board."""
    m = vs["mcu"]
    on_cs = {m["board"]["sbcCs"]: "sbc", m["board"]["eepromCs"]: "eeprom"}
    nets = []
    for key, _, _ in SIGNALS:
        if key.startswith("cs"):
            chip = on_cs[int(key[2])]
            ends = [(chip, CHIP_PINS[chip]["cs"])]
        else:
            ends = [("sbc", CHIP_PINS["sbc"][key]), ("eeprom", CHIP_PINS["eeprom"][key])]
        nets.append((NETS[key], key, m["pins"][key]["pin"], ends))
    return nets


def board_svg(vs):
    nets = board_nets(vs)
    pull = vs["mcu"]["board"]["misoPull"]
    label = {"sbc": "LSBC %s" % vs["sbc"]["name"], "eeprom": "LEE25 %s" % vs["eeprom"]["name"]}
    chip_rows = {"sbc": ["cs", "sclk", "mosi", "miso"], "eeprom": ["cs", "sclk", "mosi", "miso"]}
    chip_top = {"sbc": 30, "eeprom": 250}
    out = ['<svg viewBox="0 0 760 450" width="760" height="450" role="img" aria-label="Board schematic">',
           '<rect x="30" y="30" width="190" height="250" fill="#eef1f6" stroke="#1d2330"/>',
           '<text x="45" y="52" font-weight="bold">%s %s</text>' % (e(vs["flavor"].upper()), e(vs["mcu"]["name"]))]
    for chip in ("sbc", "eeprom"):
        out.append('<rect x="560" y="%d" width="170" height="170" fill="#eef1f6" stroke="#1d2330"/>' % chip_top[chip])
        out.append('<text x="575" y="%d" font-weight="bold">%s</text>' % (chip_top[chip] + 22, e(label[chip])))
    for i, (net, key, pin, ends) in enumerate(nets):
        y = 80 + 42 * i
        x = 290 + 40 * i
        out.append('<text x="212" y="%d" text-anchor="end">%s %s</text>' % (y - 4, e(pin), key.upper()))
        out.append('<line x1="220" y1="%d" x2="%d" y2="%d" stroke="#1d2330"/>' % (y, x, y))
        out.append('<text x="%d" y="%d" font-size="11">%s</text>' % (226, y + 14, e(net)))
        ys = []
        for chip, cpin in ends:
            row = chip_rows[chip].index("cs" if key.startswith("cs") else key)
            cy = chip_top[chip] + 50 + 32 * row
            ys.append(cy)
            out.append('<line x1="%d" y1="%d" x2="560" y2="%d" stroke="#1d2330"/>' % (x, cy, cy))
            out.append('<text x="568" y="%d">%s</text>' % (cy + 4, e(cpin)))
            out.append('<circle cx="%d" cy="%d" r="3"/>' % (x, cy))
        out.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#1d2330"/>' % (x, min(ys + [y]), x, max(ys + [y])))
        out.append('<circle cx="%d" cy="%d" r="3"/>' % (x, y))
    if pull != "NONE":
        # the pull resistor hangs from the SBC's SDO line, in the free space between the two chips
        py = chip_top["sbc"] + 50 + 32 * chip_rows["sbc"].index("miso")
        out.append('<circle cx="500" cy="%d" r="3"/><line x1="500" y1="%d" x2="500" y2="%d" stroke="#1d2330"/>' % (py, py, py + 64))
        out.append('<rect x="495" y="%d" width="10" height="34" fill="#fff" stroke="#1d2330"/>' % (py + 15))
        out.append('<line x1="490" y1="%d" x2="510" y2="%d" stroke="#1d2330" stroke-width="2"/>' % (py + 64, py + 64))
        out.append('<text x="512" y="%d">10 kΩ to %s</text>' % (py + 36, "VDD" if pull == "UP" else "GND"))
    out.append("</svg>\n")
    return "".join(out)


def board(vs):
    m = vs["mcu"]
    rows = [[net, "%s (%s)" % (pin, key.upper()), ", ".join("%s %s" % ("SBC" if c == "sbc" else "EEPROM", p) for c, p in ends)]
            for net, key, pin, ends in board_nets(vs)]
    pull = {"UP": "SPI_MISO has a <b>10 kΩ pull-up</b> to VDD: it reads 1 while no chip drives it.",
            "DOWN": "SPI_MISO has a <b>10 kΩ pull-down</b> to GND: it reads 0 while no chip drives it.",
            "NONE": "SPI_MISO has <b>no pull resistor</b>: it floats while no chip drives it, and the MCU reads noise."}[m["board"]["misoPull"]]
    cs = ("<p>The SBC is on <b>CS%d</b> and the EEPROM on <b>CS%d</b>. Both chip selects are active low and have no pull "
          "resistor: the MCU must drive them high while a chip is not selected.</p>\n") % (m["board"]["sbcCs"], m["board"]["eepromCs"])
    return page(vs, "board", "Lab board", "Board %s" % m["name"], m["name"], source_of(vs, "mcu"), [
        section(1, "Schematic", board_svg(vs)),
        section(2, "Nets", table(["Net", "MCU pin", "Chip pins"], rows) + cs),
        section(3, "Pull resistors", "<p>%s</p>\n" % pull)])


# ----------------------------------------------------------------------------- requirements
def requirements(vs):
    """The traffic and budgets of the set: [(name, period ms, deadline text)] and {budget: percent}."""
    s, d = vs["sbc"], vs["eeprom"]
    traffic = [
        ("SBC watchdog trigger: write WD_TRIG", (s["wdOpenUs"] + s["wdCloseUs"]) / 2000.0,
         "inside the window: %s to %s after the previous trigger" % (ms(s["wdOpenUs"]), ms(s["wdCloseUs"]))),
        ("SBC status poll: read STATUS", 10.0, "2 ms"),
        ("EEPROM event log: one 32-byte record (WREN, WRITE, then RDSR until WIP = 0)", 100.0,
         "%s (t<sub>WC</sub> + 5 ms)" % ms(d["twcUs"] + 5000)),
    ]
    return traffic, {"SPI bus load in any 10 ms window": 60, "CPU time in SPI interrupts": 5}


def requirements_page(vs):
    traffic, budgets = requirements(vs)
    rows = [[n, "%g ms" % p, dl] for n, p, dl in traffic]
    body = table(["Traffic", "Period", "Deadline"], rows, num=(1,))
    body += "<p>Periods are measured from the start of the application. The watchdog period is the middle of the SBC window (LSBC §6).</p>\n"
    bud = table(["Budget", "At most"], [[n, "%d %%" % v] for n, v in budgets.items()], num=(1,))
    bud += "<p>The lab measures both from the interrupt and DMA exercises on.</p>\n"
    return page(vs, "requirements", "Lab requirements sheet", "Requirements", vs["name"], source_of(vs, "sbc", "eeprom"), [
        section(1, "Traffic", body), section(2, "Budgets", bud)])


def index(vs):
    rows = [['<a href="%s.html">%s</a>' % (k, label), what] for (k, label), what in zip(PAGES, [
        "system basis chip %s" % e(vs["sbc"]["name"]), "SPI EEPROM %s" % e(vs["eeprom"]["name"]),
        "%s: clocks, SPI unit, pin mux" % e(vs["mcu"]["name"]), "schematic and nets of %s" % e(vs["mcu"]["name"]),
        "traffic and budgets"])]
    return page(vs, "index", "Lab datasheets", "Datasheets of the variant set", vs["name"], source_of(vs, "sbc", "eeprom", "mcu"), [
        section(1, "Pages", table(["Page", "Content"], rows) +
                "<p>Configure <code>config/%s/Mcal.arxml</code> from these pages alone.</p>\n" % e(vs["flavor"]))])


BUILDERS = {"lsbc": lsbc, "lee25": lee25, "mcu": mcu, "board": board, "requirements": requirements_page, "index": index}


def pages(vs):
    """{page key: HTML text} for a variant set: the five pages and index."""
    return {k: BUILDERS[k](vs) for k in BUILDERS}


>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t4-tools-datasheet-py-1 t4-tools-datasheet-py-2 t4-tools-datasheet-py-3 t4-tools-datasheet-py-4 t4-tools-datasheet-py-5 t4-tools-datasheet-py-6
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_datasheet.py`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Ran 19 tests`, then `OK`, then `RESULT (aurix, reference): 267/267 passed` and `RESULT (spc58, reference): 268/268 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_datasheet.py tools/datasheet.py
git commit -m "feat(mcal-lab): MCU, board and requirements datasheet pages" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 5: `build.py --seed` and `sheets`

**Files:**
- Modify: `tools/build.py`
- Test: `tests/test_datasheet.py` (class `BuildCommand`)

**Interfaces:**
- Consumes: `datasheet.write_pages` (Tasks 3–4), `variants.load_set` with `seed:N:<flavor>` (Task 2).
- Produces: `build.py ... --seed N` (the set `seed:N:<flavor>`, `<flavor>` defaulting to aurix; refused together with `--variant`); `build.py sheets`; `build.write_sheets(flavor, variant) -> path of index.html`, also called by `build_app`, so `build/<flavor>/datasheet/` exists after every app build. Task 6 serves that folder.

The tests run `build.py sheets` as a subprocess; it writes into `build/` (ignored by git) and compiles nothing.

- [ ] **Step 1: Write the failing tests**

`tests/test_datasheet.py` (2 edits):

```python id=t5-tests-test-datasheet-py-1 replace=tests/test_datasheet.py
<<<<<<< FIND
import os
import re
import sys
import tempfile
=======
import os
import re
import subprocess
import sys
import tempfile
>>>>>>> REPLACE
```

```python id=t5-tests-test-datasheet-py-2 replace=tests/test_datasheet.py
<<<<<<< FIND


if __name__ == "__main__":
    unittest.main()
=======


def build(*args):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py")] + list(args), cwd=ROOT,
                       capture_output=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


class BuildCommand(unittest.TestCase):
    def test_sheets_of_a_seed_set(self):
        code, out = build("sheets", "--flavor", "spc58", "--seed", "7")
        self.assertEqual(code, 0, out)
        self.assertIn("datasheets of seed:7:spc58: build", out)
        with open(os.path.join(ROOT, "build", "spc58", "datasheet", "mcu.html"), encoding="utf-8") as f:
            self.assertIn("seed:7:spc58", f.read())

    def test_sheets_of_a_shipped_set_without_flavor(self):
        code, out = build("sheets", "--variant", "SBC-C,EE-B,aurix-2")
        self.assertEqual(code, 0, out)
        with open(os.path.join(ROOT, "build", "aurix", "datasheet", "lsbc.html"), encoding="utf-8") as f:
            self.assertIn("Variant <b>SBC-C</b>", f.read())

    def test_seed_and_variant_together_are_refused(self):
        code, out = build("sheets", "--seed", "7", "--variant", "SBC-A,EE-A,aurix-1")
        self.assertNotEqual(code, 0)
        self.assertIn("give --variant or --seed, not both", out)


if __name__ == "__main__":
    unittest.main()
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t5-tests-test-datasheet-py-1 t5-tests-test-datasheet-py-2
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `python tests/test_datasheet.py`
Expected: `Ran 22 tests`, then `FAILED (failures=3)` (the three `BuildCommand` tests: `build.py` has no `sheets` command or `--seed` yet)

- [ ] **Step 3: Add `--seed` and `sheets` to `tools/build.py`**

`tools/build.py` (5 edits):

```python id=t5-tools-build-py-1 replace=tools/build.py
<<<<<<< FIND
    python tools/build.py gen  --flavor aurix                      run the configuration generator only
    python tools/build.py app  --flavor aurix [--ref]              build build/<flavor>/app.exe only

--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
--variant SBC,EEPROM,MCU picks the SPI chips and board (devices/*.json) of the app build; the MCU variant
fixes the flavour, so --flavor may be left out. Default: SBC-A,EE-A,<flavor>-1. The tests always use the
default set of their flavour; the step 8 check holds config/<flavor>/Mcal.arxml against --variant
(with --ref: the fixture configuration against the default set).
Needs clang and Python 3 (standard library only).
"""
=======
    python tools/build.py gen  --flavor aurix                      run the configuration generator only
    python tools/build.py app  --flavor aurix [--ref]              build build/<flavor>/app.exe only
    python tools/build.py sheets --flavor aurix [--seed N]         write the datasheets of the variant set

--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
--variant SBC,EEPROM,MCU picks the SPI chips and board (devices/*.json) of the app build; the MCU variant
fixes the flavour, so --flavor may be left out. Default: SBC-A,EE-A,<flavor>-1. --seed N picks the random
set seed:N:<flavor> instead. The tests always use the default set of their flavour; the step 8 check holds
config/<flavor>/Mcal.arxml against --variant or --seed (with --ref: the fixture configuration against the
default set). 'app' and 'sheets' write the set's datasheets to build/<flavor>/datasheet/ (open index.html).
Needs clang and Python 3 (standard library only).
"""
>>>>>>> REPLACE
```

```python id=t5-tools-build-py-2 replace=tools/build.py
<<<<<<< FIND

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402
=======

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import datasheet  # noqa: E402
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402
>>>>>>> REPLACE
```

```python id=t5-tools-build-py-3 replace=tools/build.py
<<<<<<< FIND
    compile_exe(flavor, ref, sources, includes, out)
    print("built %s (variant set %s)" % (rel(out), variant))
    return out


=======
    compile_exe(flavor, ref, sources, includes, out)
    print("built %s (variant set %s)" % (rel(out), variant))
    write_sheets(flavor, variant)
    return out


def write_sheets(flavor, variant):
    """The datasheets of the variant set in build/<flavor>/datasheet/; returns the path of index.html."""
    out = os.path.join(ROOT, "build", flavor, "datasheet")
    datasheet.write_pages(load_set(variant), out)
    index = os.path.join(out, "index.html")
    print("datasheets of %s: %s" % (variant, rel(index)))
    return index


>>>>>>> REPLACE
```

```python id=t5-tools-build-py-4 replace=tools/build.py
<<<<<<< FIND
        sys.stdout.reconfigure(encoding="utf-8")   # the step summary uses a middle dot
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
=======
        sys.stdout.reconfigure(encoding="utf-8")   # the step summary uses a middle dot
    ap = argparse.ArgumentParser(description="MCAL lab build driver")
    ap.add_argument("command", choices=["test", "run", "gen", "app", "sheets"])
    ap.add_argument("--flavor", choices=["aurix", "spc58"])
    ap.add_argument("--variant", help="variant set SBC,EEPROM,MCU for the app build, e.g. SBC-B,EE-A,spc58-2")
    ap.add_argument("--seed", type=int, help="random variant set seed:N:<flavor> instead of --variant")
    ap.add_argument("--ref", action="store_true", help="link mcal/reference instead of mcal/src")
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    args = ap.parse_args()
    if args.seed is not None:
        if args.variant is not None:
            sys.exit("ERROR give --variant or --seed, not both")
        if args.seed < 0:
            sys.exit("ERROR --seed must be 0 or more")
        args.variant = "seed:%d:%s" % (args.seed, args.flavor or "aurix")
    if args.variant is None:
        args.flavor = args.flavor or "aurix"
>>>>>>> REPLACE
```

```python id=t5-tools-build-py-5 replace=tools/build.py
<<<<<<< FIND
        build_app(args.flavor, args.ref, args.variant)
        return 0
    if args.command == "run":
        return cmd_run(args)
=======
        build_app(args.flavor, args.ref, args.variant)
        return 0
    if args.command == "sheets":
        write_sheets(args.flavor, args.variant)
        return 0
    if args.command == "run":
        return cmd_run(args)
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t5-tools-build-py-1 t5-tools-build-py-2 t5-tools-build-py-3 t5-tools-build-py-4 t5-tools-build-py-5
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `python tests/test_datasheet.py`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `Ran 22 tests`, then `OK`, then `RESULT (aurix, reference): 270/270 passed` and `RESULT (spc58, reference): 271/271 passed`.

Run: `python tools/build.py run --seed 7 --flavor spc58 --ref --ms 300`
Expected: the app builds for `seed:7:spc58`, prints `datasheets of seed:7:spc58: build\spc58\datasheet\index.html` (with `/` on Linux) and runs 300 ms with `0 DET reports, 0 warnings`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_datasheet.py tools/build.py
git commit -m "feat(mcal-lab): build.py --seed and sheets; app builds write the datasheets" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 6: Dashboard: datasheets at `/datasheet/`

**Files:**
- Modify: `tools/dashboard.mjs`, `tools/dashboard.html`
- Test: `tests/test_dashboard.mjs`

**Interfaces:**
- Consumes: `build/<flavor>/datasheet/*.html`, written by `build.py app` (Task 5).
- Produces: `GET /datasheet` (301 to `/datasheet/`), `GET /datasheet/` (index.html), `GET /datasheet/<name>.html` (`<name>` matches `[a-z0-9]+`; anything else or a missing file is 404); `--variant S` (the flavour follows the MCU variant) and `--seed N` pass through to `build.py app`; a **Datasheets** link in the page header.

Only plain page names are accepted, so no request can read a file outside the datasheet folder; the test tries an encoded `../`, a normalised `../../` and a missing page.

- [ ] **Step 1: Write the failing tests**

`tests/test_dashboard.mjs` (2 edits):

```js id=t6-tests-test-dashboard-mjs-1 replace=tests/test_dashboard.mjs
<<<<<<< FIND
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, an unknown command and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
=======
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, an unknown command, the datasheet pages and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
>>>>>>> REPLACE
```

```js id=t6-tests-test-dashboard-mjs-2 replace=tests/test_dashboard.mjs
<<<<<<< FIND

const page = await fetch(url);
check('serves the page', page.status === 200 && (await page.text()).includes('MCAL lab dashboard'));

// read the event stream until a predicate matches
=======

const page = await fetch(url);
const pageText = await page.text();
check('serves the page', page.status === 200 && pageText.includes('MCAL lab dashboard'));
check('page links to the datasheets', pageText.includes('href="/datasheet/"'));

const sheetIndex = await fetch(url + 'datasheet/');
check('serves the datasheet index of the variant set', sheetIndex.status === 200 &&
      (await sheetIndex.text()).includes(`SBC-A,EE-A,${flavor}-1`));
const sheet = await fetch(url + 'datasheet/lsbc.html');
check('serves a datasheet page', sheet.status === 200 && (await sheet.text()).includes('LSBC system basis chip'));
const outside = await Promise.all(['datasheet/..%2Fapp.exe', 'datasheet/../../tools/build.py', 'datasheet/nope.html']
  .map((p) => fetch(url + p).then((r) => r.status)));
check('refuses paths outside the datasheet pages', outside.every((s) => s === 404), outside.join(','));

// read the event stream until a predicate matches
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t6-tests-test-dashboard-mjs-1 t6-tests-test-dashboard-mjs-2
```

- [ ] **Step 2: Run the tests to see them fail**

Run: `node tests/test_dashboard.mjs --flavor aurix`
Expected: `RESULT dashboard (aurix): 18/21 passed` (the link and the two datasheet pages fail; the refused paths already get 404)

- [ ] **Step 3: Add the route, the options and the link**

`tools/dashboard.html` (1 edit):

```html id=t6-tools-dashboard-html-1 replace=tools/dashboard.html
<<<<<<< FIND
  <span id="status">connecting…</span>
  <span class="spacer"></span>
  <button id="pause">Pause</button>
  <label>Speed <select id="speed"><option value="1">×1</option><option value="10">×10</option><option value="100">×100</option></select></label>
=======
  <span id="status">connecting…</span>
  <span class="spacer"></span>
  <a href="/datasheet/" target="_blank" rel="noopener">Datasheets</a>
  <button id="pause">Pause</button>
  <label>Speed <select id="speed"><option value="1">×1</option><option value="10">×10</option><option value="100">×100</option></select></label>
>>>>>>> REPLACE
```

`tools/dashboard.mjs` (4 edits):

```js id=t6-tools-dashboard-mjs-1 replace=tools/dashboard.mjs
<<<<<<< FIND
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--ref] [--port 8090] [--no-build]
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
// Node 22, no npm packages.
import http from 'node:http';
=======
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--variant SBC,EEPROM,MCU | --seed N] [--ref] [--port 8090] [--no-build]
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
// GET /datasheet/ serves the datasheets of the variant set that the build wrote to build/<flavor>/datasheet/.
// Node 22, no npm packages.
import http from 'node:http';
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-2 replace=tools/dashboard.mjs
<<<<<<< FIND
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); return i >= 0 && i + 1 < args.length ? args[i + 1] : dflt; };
const flavor = opt('--flavor', 'aurix');
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
=======
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); return i >= 0 && i + 1 < args.length ? args[i + 1] : dflt; };
const variant = opt('--variant', null);
const seed = opt('--seed', null);
// a variant set names its MCU variant (aurix-1, spc58-2, ...), and that fixes the flavour
const flavor = opt('--flavor', variant ? (variant.split(',')[2] || '').trim().split('-')[0] : 'aurix');
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-3 replace=tools/dashboard.mjs
<<<<<<< FIND

if (!args.includes('--no-build')) {
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, ...(ref ? ['--ref'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
=======

if (!args.includes('--no-build')) {
  const set = variant ? ['--variant', variant] : seed ? ['--seed', seed, '--flavor', flavor] : ['--flavor', flavor];
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', ...set, ...(ref ? ['--ref'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
>>>>>>> REPLACE
```

```js id=t6-tools-dashboard-mjs-4 replace=tools/dashboard.mjs
<<<<<<< FIND
// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const server = http.createServer((req, res) => {
  if (req.method === 'GET' && (req.url === '/' || req.url === '/index.html')) {
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    res.end(page());
  } else if (req.method === 'GET' && req.url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store', connection: 'keep-alive' });
=======
// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const SHEETS = join(ROOT, 'build', flavor, 'datasheet');
// /datasheet/ and /datasheet/<page>.html: only plain page names, so no path can leave the folder
function datasheet(req, res) {
  if (req.url === '/datasheet') { res.writeHead(301, { location: '/datasheet/' }).end(); return; }
  const m = /^\/datasheet\/([a-z0-9]+\.html)?$/.exec(req.url);
  const file = m && join(SHEETS, m[1] || 'index.html');
  if (!file || !existsSync(file)) {
    res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8' }).end('no such datasheet page (build the app without --no-build to write them)');
    return;
  }
  res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
  res.end(readFileSync(file));
}
const server = http.createServer((req, res) => {
  if (req.method === 'GET' && (req.url === '/' || req.url === '/index.html')) {
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    res.end(page());
  } else if (req.method === 'GET' && req.url.startsWith('/datasheet')) {
    datasheet(req, res);
  } else if (req.method === 'GET' && req.url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store', connection: 'keep-alive' });
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t6-tools-dashboard-html-1 t6-tools-dashboard-mjs-1 t6-tools-dashboard-mjs-2 t6-tools-dashboard-mjs-3 t6-tools-dashboard-mjs-4
```

- [ ] **Step 4: Run the tests to see them pass**

Run: `node tests/test_dashboard.mjs --flavor aurix`, then `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT dashboard (aurix): 21/21 passed`, then `RESULT (aurix, reference): 270/270 passed` and `RESULT (spc58, reference): 271/271 passed`. Also run `node tests/test_dashboard.mjs --flavor spc58`: `RESULT dashboard (spc58): 21/21 passed`.

- [ ] **Step 5: Commit**

```bash
git add tests/test_dashboard.mjs tools/dashboard.html tools/dashboard.mjs
git commit -m "feat(mcal-lab): dashboard serves the datasheets of the variant set" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---
### Task 7: README

**Files:**
- Modify: `README.md`

**Interfaces:** none (documentation only).

The README gets the `sheets` command in the quick start, the new files, the datasheets as the source of the step 8 values, sections on random sets and datasheets, the dashboard's datasheet link, the new commands and the deviations listed above.

- [ ] **Step 1: Update the README**

`README.md` (6 edits):

````markdown id=t7-readme-md-1 replace=README.md
<<<<<<< FIND
python tools/build.py test --flavor aurix --step 1     # your drivers, tests of steps 0..1
node tools/dashboard.mjs --flavor aurix --ref          # the door-lock app live in the browser
```

=======
python tools/build.py test --flavor aurix --step 1     # your drivers, tests of steps 0..1
node tools/dashboard.mjs --flavor aurix --ref          # the door-lock app live in the browser
python tools/build.py sheets --flavor aurix            # the datasheets of the SPI chips and board
```

>>>>>>> REPLACE
````

````markdown id=t7-readme-md-2 replace=README.md
<<<<<<< FIND
├── config/<flavour>/     Mcal.arxml + board.json for the door-lock app (yours to edit)
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, variants.py, dashboard.mjs, dashboard.html
```

=======
├── config/<flavour>/     Mcal.arxml + board.json for the door-lock app (yours to edit)
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_variants.py, test_datasheet.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, variants.py, refcfg.py, datasheet.py, dashboard.mjs, dashboard.html
```

>>>>>>> REPLACE
````

```markdown id=t7-readme-md-3 replace=README.md
<<<<<<< FIND
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI, CS0 and CS1 (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect` and `SpiLabModuleClockHz`. The values are in `devices/mcu/<variant>.json` | `config/<flavour>/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the SBC's `DEV_ID` | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
=======
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |
| 8 | Wire the SPI unit: add a `PortPin` for SCLK, MOSI, CS0 and CS1 (output, initial mode the board's ALTn) and MISO (input, DIO) of the MCU variant, and set `SpiLabMisoSelect` and `SpiLabModuleClockHz`. The values are on the MCU and Board datasheets (`python tools/build.py sheets`) | `config/<flavour>/Mcal.arxml` | config check |
| 9 | `Spi_Init`, `Spi_DeInit`, the status and result calls; the unit's set-up registers | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
| 10 | `Spi_WriteIB`, `Spi_ReadIB`, `Spi_SyncTransmit` of one frame: read the SBC's `DEV_ID` | `Spi.c`, `<flavour>/Spi_Hw.c` | Spi |
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-4 replace=README.md
<<<<<<< FIND
**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.

## Dashboard

`node tools/dashboard.mjs --flavor aurix [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only).

- **Board**: the LEDs light up; click a switch to close or open it.
=======
**SPI variants.** The SPI bus has a system basis chip (`devices/sbc/SBC-A|B|C.json`: SPI mode, 16-bit or 24-bit frames with CRC, watchdog window), an EEPROM (`devices/eeprom/EE-A|B.json`: address bytes, page size, write time) and an MCU board (`devices/mcu/<flavour>-1|2.json`: SPI pins and their ALT functions, MISO select, module clock, FIFO depth, which CS each chip is on). `--variant SBC-B,EE-A,spc58-2` builds the app for that set; the step 8 check then holds your configuration against that board. Change the variant and find what your configuration must change with it.

**Random sets.** `--seed N` (with `--flavor`) draws a whole set, `seed:N:<flavour>`, from the ranges of the shipped files: SPI mode, frame size and CRC, maximum SCLK and CS times of both chips, the module clock, the SPI pins and their ALT functions, the MISO select and the board wiring. The same N always gives the same set. Every set is proven solvable before you see it: `tools/refcfg.py` writes the configuration the datasheets ask for into a copy of the test fixture and runs the generator and the step 8 check on it (`python tools/refcfg.py seed:7:aurix` shows that proof for one set).

**Datasheets.** `python tools/build.py sheets --flavor F [--variant S | --seed N]` writes six printable pages for a set to `build/F/datasheet/`: `index.html`, LSBC, LEE25, MCU (clocks, SPI unit registers and formulas, pin mux), Board (schematic and nets) and Requirements (traffic and budgets). `build.py app` writes them too, and the dashboard serves them at `/datasheet/`. Section numbers are the same for every variant, so a hint can say "LSBC §4.2". Configure from these pages: the JSON files are the lab's source, not something a real project would have.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.

## Dashboard

`node tools/dashboard.mjs --flavor aurix [--variant S | --seed N] [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only). The **Datasheets** link in the header opens the datasheets of the variant set.

- **Board**: the LEDs light up; click a switch to close or open it.
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-5 replace=README.md
<<<<<<< FIND
| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, (step 7) `tests/test_gen.py` and (step 8) the SPI wiring check of `config/F` against the variant set S |
| `python tools/build.py app --variant SBC-B,EE-B,aurix-2` | build the app for another SPI variant set (the MCU variant picks the flavour) |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
| `python tools/build.py gen --flavor F` | run the generator only (both configurations) |
| `node tools/dashboard.mjs --flavor F [--ref]` | the live dashboard |
| `node tests/test_dashboard.mjs --flavor F` | smoke test of the dashboard bridge (builds with `--ref`) |
| `python tests/test_gen.py` | generator tests only |
=======
| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N] [--variant S \| --seed N]` | generate the fixture config, build and run the C tests, the source checks, `tests/test_variants.py`, `tests/test_datasheet.py`, (step 7) `tests/test_gen.py` and (step 8) the SPI wiring check of `config/F` against the variant set |
| `python tools/build.py app --variant SBC-B,EE-B,aurix-2` | build the app for another SPI variant set (the MCU variant picks the flavour); `--seed N --flavor F` for a random set |
| `python tools/build.py sheets --flavor F [--variant S \| --seed N]` | write the datasheets of the set to `build/F/datasheet/` |
| `python tools/refcfg.py S [--out FILE]` | prove a set solvable; `--out` writes its reference ARXML (the answer: only for checking) |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
| `python tools/build.py gen --flavor F` | run the generator only (both configurations) |
| `node tools/dashboard.mjs --flavor F [--variant S \| --seed N] [--ref]` | the live dashboard, with the datasheets at `/datasheet/` |
| `node tests/test_dashboard.mjs --flavor F` | smoke test of the dashboard bridge (builds with `--ref`) |
| `python tests/test_gen.py` | generator tests only |
>>>>>>> REPLACE
```

```markdown id=t7-readme-md-6 replace=README.md
<<<<<<< FIND
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.
- Spi: `Spi_DataBufferType` is `uint32`, one element per frame (the SWS leaves frames wider than 8 bits to the implementation). A job lists its channels with repeated `SpiChannelAssignment` references. The MISO input select is the lab parameter `SpiLabMisoSelect` of `SpiDriver`, and the module clock the lab parameter `SpiLabModuleClockHz`. `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` returns `E_NOT_OK` until milestone 3. `Spi_SyncTransmit` calls no notifications and gives up on a frame after 100000 status polls (job and sequence `FAILED`). In polling mode each `Spi_MainFunction_Handling` call moves the transmission by at most one frame. `Spi_Cancel` lets the job on the unit finish, then marks the sequence `SPI_SEQ_CANCELED` without its notification. `SPI_E_SEQ_PENDING` and `SPI_E_SEQ_IN_PROCESS` are reported as development errors here (R4.4 classifies them as runtime errors).

## References (public)
=======
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.
- Spi: `Spi_DataBufferType` is `uint32`, one element per frame (the SWS leaves frames wider than 8 bits to the implementation). A job lists its channels with repeated `SpiChannelAssignment` references. The MISO input select is the lab parameter `SpiLabMisoSelect` of `SpiDriver`, and the module clock the lab parameter `SpiLabModuleClockHz`. `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` returns `E_NOT_OK` until milestone 3. `Spi_SyncTransmit` calls no notifications and gives up on a frame after 100000 status polls (job and sequence `FAILED`). In polling mode each `Spi_MainFunction_Handling` call moves the transmission by at most one frame. `Spi_Cancel` lets the job on the unit finish, then marks the sequence `SPI_SEQ_CANCELED` without its notification. `SPI_E_SEQ_PENDING` and `SPI_E_SEQ_IN_PROCESS` are reported as development errors here (R4.4 classifies them as runtime errors).
- Datasheets: the variant files hold parameters only; the page text is written by `tools/datasheet.py`. MCU §4 (DMA) and §5 (interrupt sources) are reserved until milestone 3, and the Requirements traffic is sent by the application only from milestone 3 on. The MISO select table lists values 0..7, so random sets draw the select from 0..7. A random set is named `seed:N:<flavour>` and its parts `SBC-sN`, `EE-sN` and `<flavour>-sN`.

## References (public)
>>>>>>> REPLACE
```

With the block tool:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py docs/2026-12-08-spi-lab-m2a-plan.md . t7-readme-md-1 t7-readme-md-2 t7-readme-md-3 t7-readme-md-4 t7-readme-md-5 t7-readme-md-6
```

- [ ] **Step 2: Check the commands it names**

Run: `python tools/refcfg.py seed:7:aurix` and `python tools/build.py sheets --flavor spc58 --seed 3`
Expected: `seed:7:aurix: solvable` and `datasheets of seed:3:spc58: build\spc58\datasheet\index.html`.

- [ ] **Step 3: Commit**

```bash
git add README.md
git commit -m "docs(mcal-lab): random sets and datasheets in the README" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 8: Final verification

**Files:** none changed.

- [ ] **Step 1: Reference builds, both flavours**

Run: `python tools/build.py test --flavor aurix --ref` and `python tools/build.py test --flavor spc58 --ref`
Expected: `RESULT (aurix, reference): 270/270 passed` and `RESULT (spc58, reference): 271/271 passed`.

- [ ] **Step 2: Learner builds**

Run: `python tools/build.py test --flavor aurix` and `python tools/build.py test --flavor spc58`
Expected: `RESULT (aurix): 201/270 passed` and `RESULT (spc58): 202/271 passed`. The failures are the same as before this milestone (the step 8 check and the Spi cases of steps 9–12); every new Python test passes.

- [ ] **Step 3: Dashboard**

Run: `node tests/test_dashboard.mjs --flavor aurix` and `node tests/test_dashboard.mjs --flavor spc58`
Expected: `RESULT dashboard (aurix): 21/21 passed` and `RESULT dashboard (spc58): 21/21 passed`.

- [ ] **Step 4: Look at the pages**

Run: `python tools/build.py sheets --variant SBC-B,EE-B,spc58-2` and open `build/spc58/datasheet/index.html` in a browser.
Expected: six pages linked from each other; the LSBC timing diagram shows bits 23..20 in mode 0, the board schematic has no pull resistor (spc58-2 has none), and the SBC is on CS1.

- [ ] **Step 5: Nothing left uncommitted**

Run: `git status --short .`
Expected: no output, apart from files that were untracked before Task 1.

## What comes next

Milestone 2b (separate plan): `tools/image.py` (32-bit configuration image, ELF32 and Intel HEX readers, layout file with `_Static_assert`s), `app.exe --snapshot`, `tools/check_config.py` (rules for frame, timing, wiring, pins, MISO select and clock, each citing the datasheet sections fixed here; three sources side by side; `--reveal`), the checker exercise step, and the checker added to the solvability proof of random sets.
