#!/usr/bin/env python3
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board; every set has a reference configuration the
generator accepts, and random sets (seed:N:<flavor>) are repeatable, valid and solvable. Run:
    python tests/test_variants.py
"""
import contextlib
import copy
import hashlib
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

NONE14 = ", ".join(["VMCU_PIN_NONE"] * 14)   # CS lines 2..15 of a lab bench are not wired
NONE13 = ", ".join(["VMCU_PIN_NONE"] * 13)   # CS lines 3..15 of the aurix-1 bench (lines 0, 1, 2) are not wired

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402
import pintable  # noqa: E402
import refcfg  # noqa: E402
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


class PortOrder(unittest.TestCase):
    def test_python_and_c_list_the_ports_in_the_same_order(self):
        with open(os.path.join(ROOT, "vmcu", "aurix", "aurix.c"), encoding="utf-8") as f:
            m = re.search(r"Vmcu_AurixPortNumbers\[VMCU_NUM_PORTS\] = \{([^}]*)\}", f.read())
        self.assertEqual([int(n.strip().rstrip("u")) for n in m.group(1).split(",")], variants.AURIX_PORTS)
        with open(os.path.join(ROOT, "vmcu", "aurix", "regs.h"), encoding="utf-8") as f:
            self.assertIn("#define VMCU_NUM_PORTS %du" % len(variants.AURIX_PORTS), f.read())

    def test_the_lab_chip_is_gone_from_aurix(self):
        # format 1 is retired for AURIX: no lab ports, no random lab pins
        self.assertFalse(hasattr(variants, "LAB_PORTS"))
        self.assertNotIn("aurix", variants.RANDOM_PORTS)


class BenchFile(unittest.TestCase):
    def test_aurix_default_set(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P20.11, P20.14, P20.12, CS lines 0 P20.8 (TCAN2451), 1 P20.9 (L9966 pair), 2 P20.13 (L9966 C), ALT3 (TC36x pin table),
        # MRIS 0 (MRSTA), pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 331u, 334u, 332u, { 328u, 329u, 333u, " + NONE13 + " }, 3u, 3u, { 3u, 3u, 3u }, 0u, VMCU_PULL_UP, 100000000u, 4u, 0u },", c)
        # the LSBC and the LEE25 are not on the wire of a real board
        self.assertIn("    VMCU_CS_NONE,   /* the LSBC is not on the wire of a real board */", c)
        self.assertIn("    VMCU_CS_NONE,   /* the LEE25 is not on the wire of a real board */", c)
        # SBC-A: mode 1 = CPOL 0, CPHA 1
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
                     '{ 532u, VMCU_NET_TCAN_NINT, 0x0u, "TCAN_nINT" },   /* P33.4 */',
                     '{ VMCU_PIN_NONE, VMCU_NET_TCAN_ESR0, 0x0u, "TCAN_nRST" },   /* ESR0 */',
                     '{ "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0, 0u, 0u },   /* L9966 A IO3, switch to BAT, open at reset */',
                     '{ "CoolantTemp", 1u, 4u, VMCU_SENSOR_NTC, 0u, 25, 10000u, 3435u },   '
                     '/* L9966 B IO4, NTC to GND, R25 10000 ohm, beta 3435 K, 25 deg C at reset */',
                     '{ "PedalPos", 2u, 5u, VMCU_SENSOR_POT, 0u, 2500, 0u, 0u },   /* L9966 C IO5, pot, 2500 mV at reset */',
                     "static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 8u, s_sensors, 3u, { 0u, 1u, 2u }, 1u };   "
                     "/* CTRL_CFG LOW, HIGH, OPEN; wire lines of the TCAN2451, the L9966 pair and L9966 C; TCAN2451 watchdog jumper on */",
                     "    &s_chips,\n};"):
            self.assertIn(want, c)

    def test_board_without_sensors(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        vs["mcu"]["board"]["sensors"] = []
        self.assertIn("s_nets, 8u, NULL, 0u, { 0u, 1u, 2u }, 1u };", variants.bench_c(vs))

    def test_the_watchdog_jumper_is_a_bench_argument(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        self.assertIn("{ 0u, 1u, 2u }, 1u };", variants.bench_c(vs))               # on by default
        off = variants.bench_c(vs, wd_jumper=False)
        self.assertIn("{ 0u, 1u, 2u }, 0u };", off)
        self.assertIn("TCAN2451 watchdog jumper off", off)

    def test_the_chips_sit_on_the_wire_lines_of_their_cs_outputs(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-2")   # TC33x QSPI3: P02.4 SLSO0, P02.0 SLSO1, P22.2 SLSO12
        c = variants.bench_c(vs)
        self.assertIn("{ 0u, 1u, 12u }, 1u };", c)
        self.assertIn("line 0 P02.4, line 1 P02.0, line 12 P22.2", c)
        self.assertIn("{ 3u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u }", c)   # csAlt up to line 12

    def test_lab_board_has_no_chips(self):
        self.assertIn("    NULL,   /* no chips beside the bench */\n};", variants.bench_c(variants.load_set("SBC-A,EE-A,spc58-1")))   # a lab board (format 1)

    def test_crc_variant_and_swapped_chip_selects(self):
        c = variants.bench_c(variants.load_set("SBC-B,EE-B,spc58-2"))
        self.assertIn("{ 32u, 33u, 34u, { 35u, 36u, " + NONE14 + " }, 1u, 1u, { 2u, 2u }, 3u, VMCU_PULL_NONE, 40000000u, 5u, 0u },", c)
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
        self.expect("mcu", "spc58-1", lambda d: d["pins"]["sclk"].update(pin="PJ3"), "pins.sclk.pin: 'PJ3' is not a pin of this spc58")

    def test_alternate_function_the_pin_does_not_have(self):
        self.expect("mcu", "spc58-2", lambda d: d["pins"]["cs0"].update(alt=5), "pins.cs0.alt: 5 is outside 1..4")

    def test_pin_used_twice(self):
        self.expect("mcu", "spc58-1", lambda d: d["pins"]["cs1"].update(pin="PB5"), "pins.cs1.pin: PB5 is already used by cs0")

    def test_both_chips_on_one_chip_select(self):
        self.expect("mcu", "spc58-1", lambda d: d["board"].update(eepromCs=0), "board.eepromCs: the SBC and the EEPROM cannot share CS0")

    def test_name_must_match_the_file(self):
        self.expect("eeprom", "EE-B", lambda d: d.update(name="EE-X"), "name: must be 'EE-B' (the file name)")


def fixture(flavor):
    return gen_config.read_arxml(os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml"))


def port_pin(modules, name):
    return [c for c in gen_config.walk(modules["Port"], "PortPin") if c.name == name][0]


class BoardVariants(unittest.TestCase):
    """Format 2: an MCU variant with a chip, whose pins come from the chip's pin table."""

    def expect(self, change, message):
        with Broken("mcu", "aurix-1", lambda d: change(d["board"])):
            with self.assertRaises(variants.VariantError) as e:
                variants.load("mcu", "aurix-1")
        self.assertIn("devices/mcu/aurix-1.json: " + message, str(e.exception))

    def test_load_adds_the_derived_keys(self):
        m = variants.load("mcu", "aurix-1")
        self.assertEqual(m["spiUnit"], "QSPI0")
        self.assertEqual(m["pins"], {"sclk": {"pin": "P20.11", "alt": 3}, "mosi": {"pin": "P20.14", "alt": 3},
                                     "miso": {"pin": "P20.12", "select": 0}, "csTcan": {"pin": "P20.8", "alt": 3},
                                     "csPair": {"pin": "P20.9", "alt": 3}, "csC": {"pin": "P20.13", "alt": 3}})
        self.assertEqual(m["board"]["csLines"], {"tcan": 0, "l9966Pair": 1, "l9966C": 2})   # the SLSOn numbers: wire lines
        self.assertNotIn("sbcCs", m["board"])   # the LSBC and the LEE25 are not on a real board

    def test_format_1_is_retired_for_aurix(self):
        msg = ('devices/mcu/aurix-1.json: an AURIX MCU variant needs "chip" (format 1 is retired for AURIX; '
               'see devices/mcu/aurix-1.json)')
        with Broken("mcu", "aurix-1", lambda d: d.pop("chip")):
            with self.assertRaises(variants.VariantError) as e:
                variants.load("mcu", "aurix-1")
        self.assertEqual(str(e.exception), msg)

    def test_an_inline_format_1_aurix_variant_is_refused(self):
        lab = {"name": "lab", "flavor": "aurix", "spiUnit": "QSPI0", "spiClockHz": 80000000, "fifoDepth": 4,
               "pins": {s: {"pin": "P14.%d" % i, "alt": 2} for i, s in enumerate(("sclk", "mosi", "cs0", "cs1"))},
               "board": {"sbcCs": 0, "eepromCs": 1, "misoPull": "NONE"}}
        lab["pins"]["miso"] = {"pin": "P14.9", "select": 1}
        self.assertEqual(variants.validate("mcu", lab, "lab"),
                         ['lab: an AURIX MCU variant needs "chip" (format 1 is retired for AURIX; see devices/mcu/aurix-1.json)'])
        spc = shipped("mcu", "spc58-1")   # SPC58 keeps format 1
        self.assertEqual(variants.validate("mcu", spc, "spc58-1"), [])

    def test_pin_without_the_function(self):
        self.expect(lambda b: b.update(sclk="P20.14"), "board.sclk: P20.14 has no QSPI0_SCLK output (TC36x Table 2-9, page 64)")

    def test_pin_the_package_does_not_have(self):
        self.expect(lambda b: b.update(mrst="P20.4"), "board.mrst: 'P20.4' is not a pin of the TC36x LFBGA-292")

    def test_an_input_only_pin_cannot_be_an_output(self):
        msg = "P20.2 is input-only (TC36x Table 2-9, page 59: no O0); it cannot be an output"
        self.expect(lambda b: b["pins"].update(l9966Sync="P20.2"), "board.pins.l9966Sync: " + msg)
        self.expect(lambda b: b["pins"]["l9966Rst"].__setitem__(2, "P20.2"), "board.pins.l9966Rst[2]: " + msg)
        self.expect(lambda b: b["cs"].update(l9966C="P20.2"), "board.cs.l9966C: " + msg)
        self.expect(lambda b: b.update(sclk="P20.2"), "board.sclk: " + msg)

    def test_an_input_only_pin_may_be_an_int_line(self):
        with Broken("mcu", "aurix-1", lambda d: d["board"]["pins"]["l9966Int"].__setitem__(2, "P20.2")):
            self.assertEqual(variants.load("mcu", "aurix-1")["board"]["pins"]["l9966Int"][2], "P20.2")

    def test_every_port_of_the_pin_table_is_modelled(self):
        # P32 and P12 are TC36x ports the lab models since R3a-1 slice 2
        with Broken("mcu", "aurix-1", lambda d: d["board"]["pins"].update(l9966Sync="P32.0")):
            self.assertEqual(variants.load("mcu", "aurix-1")["board"]["pins"]["l9966Sync"], "P32.0")
        for chip in ("tc36x", "tc33x"):
            for port in pintable.load(chip)["ports"]:
                self.assertIn(int(port[1:]), variants.AURIX_PORTS, chip)

    def test_a_chip_entry_must_be_an_object(self):
        self.expect(lambda b: b["l9966"].__setitem__(1, "HIGH"), "board.l9966[1]: must be an object")

    def test_the_chips_may_use_any_valid_slso_order(self):
        # the old rule (cs.tcan = SLSO0, cs.l9966Pair = SLSO1) is gone: swapped, shifted and high lines all load
        for tcan, pair, c, lines in (("P20.9", "P20.8", "P20.13", (1, 0, 2)), ("P20.13", "P20.9", "P20.8", (2, 1, 0))):
            with Broken("mcu", "aurix-1", lambda d: d["board"]["cs"].update(tcan=tcan, l9966Pair=pair, l9966C=c)):
                m = variants.load("mcu", "aurix-1")
            self.assertEqual(tuple(m["board"]["csLines"][k] for k in ("tcan", "l9966Pair", "l9966C")), lines)
            self.assertEqual(m["pins"]["csTcan"]["pin"], tcan)
        with Broken("mcu", "aurix-2", lambda d: d["board"]["cs"].update(tcan="P22.2", l9966C="P02.4")):
            self.assertEqual(variants.load("mcu", "aurix-2")["board"]["csLines"], {"tcan": 12, "l9966Pair": 1, "l9966C": 0})

    def test_the_cs_lines_differ_modulo_8(self):
        # the QSPI model picks the per-CS configuration as ECON[cs & 7]: SLSO8 shares ECON0 with SLSO0
        with Broken("mcu", "aurix-2", lambda d: d["board"]["cs"].update(l9966C="P10.5")):
            with self.assertRaises(variants.VariantError) as e:
                variants.load("mcu", "aurix-2")
        self.assertIn("devices/mcu/aurix-2.json: board.cs.l9966C: P10.5 is QSPI3_SLSO8, which shares ECON0 with cs.tcan "
                      "(SLSO0): the three CS lines must differ modulo 8", str(e.exception))
        # SLSO12 (aurix-2's P22.2) is ECON4: no other line has it
        self.assertEqual(variants.slso_of("tc33x", variants.load("mcu", "aurix-2")["board"]["cs"]["l9966C"], "QSPI3"), 12)
        for name in ("aurix-1", "aurix-2", "aurix-fx-q1", "aurix-fx-q2", "aurix-fx-q3"):
            m = variants.load("mcu", name)
            ns = [variants.slso_of(m["chip"], m["board"]["cs"][k], m["board"]["qspi"]) % 8 for k in ("tcan", "l9966Pair", "l9966C")]
            self.assertEqual(len(set(ns)), 3, name)

    def test_the_pair_needs_two_addresses(self):
        self.expect(lambda b: b["l9966"][1].update(ctrlCfg="LOW"), "board.l9966: L9966 0 and 1 share a chip select")

    def test_the_tcan_pins(self):
        b = variants.load("mcu", "aurix-1")["board"]["pins"]
        self.assertEqual((b["tcanNint"], b["tcanNrst"]), ("P33.4", "ESR0"))
        nets = variants.chip_nets(variants.load("mcu", "aurix-1"))
        self.assertEqual(nets[-2:], [("TCAN_nINT", "P33.4", "INT", ["TCAN"]), ("TCAN_nRST", "ESR0", "RST", ["TCAN"])])

    def test_tcan_nint_is_needed_and_is_a_pin_of_the_table(self):
        self.expect(lambda b: b["pins"].pop("tcanNint"), "board.pins.tcanNint: missing")
        self.expect(lambda b: b["pins"].update(tcanNint="P99.9"), "board.pins.tcanNint: 'P99.9' is not a pin of the")

    def test_tcan_nint_is_not_used_twice(self):
        self.expect(lambda b: b["pins"].update(tcanNint="P33.3"),
                    "board.pins.tcanNint: P33.3 is already used by board.pins.l9966Int[0]")
        self.expect(lambda b: b["pins"].update(tcanNint="P20.11"), "board.pins.tcanNint: P20.11 is already used by board.sclk")

    def test_tcan_nint_may_be_input_only(self):
        with Broken("mcu", "aurix-1", lambda d: d["board"]["pins"].update(tcanNint="P20.2")):
            self.assertEqual(variants.load("mcu", "aurix-1")["board"]["pins"]["tcanNint"], "P20.2")

    def test_tcan_nrst_is_esr0(self):
        msg = 'board.pins.tcanNrst: tcanNrst: only "ESR0" (the MCU reset input) is possible'
        self.expect(lambda b: b["pins"].update(tcanNrst="P33.4"), msg)
        self.expect(lambda b: b["pins"].pop("tcanNrst"), msg)

    def test_reset_lines_may_be_shared_interrupt_lines_not(self):
        self.expect(lambda b: b["pins"]["l9966Int"].__setitem__(1, "P33.3"),
                    "board.pins.l9966Int[1]: P33.3 is already used by board.pins.l9966Int[0]")

    def test_qspi_modules_0_to_3(self):
        self.expect(lambda b: b.update(qspi="QSPI4"), "board.qspi: 'QSPI4' is not one of QSPI0, QSPI1, QSPI2, QSPI3")

    def test_pins_of_another_module(self):
        # aurix-1's pins are QSPI0 pins: on QSPI2 the table has none of these functions for them
        self.expect(lambda b: b.update(qspi="QSPI2"), "board.sclk: P20.11 has no QSPI2_SCLK output (TC36x Table 2-9, page 63)")

    def test_sensor_kinds(self):
        self.expect(lambda b: b["sensors"][0].update(kind="lamp"), "board.sensors[0].kind: 'lamp' is not one of switch, ntc, pot")

    def test_ntc_fields(self):
        self.expect(lambda b: b["sensors"][1].pop("beta"), "board.sensors[1].beta: missing")
        self.expect(lambda b: b["sensors"][1].update(r25=0), "board.sensors[1].r25: 0 is outside 1..10000000")
        self.expect(lambda b: b["sensors"][1].update(beta=70000), "board.sensors[1].beta: 70000 is outside 1..65535")
        self.expect(lambda b: b["sensors"][1].update(celsius=151), "board.sensors[1].celsius: 151 is outside -40..150")

    def test_sensor_name_charset_and_length(self):
        self.expect(lambda b: b["sensors"][1].update(name="Pedal Pos"), 'board.sensors[1].name: \'Pedal Pos\' must be 1-31 letters, digits or _')
        self.expect(lambda b: b["sensors"][1].update(name="A" * 32), "board.sensors[1].name: '" + "A" * 32 + "' must be 1-31 letters, digits or _")
        self.expect(lambda b: b["sensors"][1].update(name=""), "board.sensors[1].name: '' must be 1-31 letters, digits or _")

    def test_pot_fields(self):
        self.expect(lambda b: b["sensors"][2].pop("mv"), "board.sensors[2].mv: missing")
        self.expect(lambda b: b["sensors"][2].update(mv=5001), "board.sensors[2].mv: 5001 is outside 0..5000")

    def test_a_field_of_another_kind(self):
        self.expect(lambda b: b["sensors"][1].update(mv=100), "board.sensors[1].mv: is not a field of a sensor of kind ntc")
        self.expect(lambda b: b["sensors"][0].update(celsius=20), "board.sensors[0].celsius: is not a field of a sensor of kind switch")


class FixtureBoards(unittest.TestCase):
    """The test-only boards in tests/devices/mcu: one on each of QSPI1..QSPI3, real TC36x pin options."""
    WANT = {   # module, pins (sclk, mosi, miso, csTcan, csPair), ALTs (sclk, mosi, csTcan, csPair), MRST letter as the MISO select
        "aurix-fx-q1": ("QSPI1", ("P10.2", "P10.3", "P10.1", "P20.8", "P20.9"), (3, 3, 4, 4), 0),   # MRSTA
        "aurix-fx-q2": ("QSPI2", ("P15.3", "P15.5", "P15.7", "P15.2", "P14.2"), (3, 3, 3, 3), 1),   # MRSTB
        "aurix-fx-q3": ("QSPI3", ("P02.7", "P02.6", "P22.1", "P02.4", "P02.0"), (3, 3, 3, 3), 3),   # MRSTD
    }

    def test_each_fixture_board_loads_with_its_module(self):
        for name, (q, pins, alts, select) in self.WANT.items():
            m = variants.load("mcu", name)
            self.assertEqual(m["spiUnit"], q, name)
            self.assertEqual(tuple(m["pins"][s]["pin"] for s in ("sclk", "mosi", "miso", "csTcan", "csPair")), pins, name)
            self.assertEqual(tuple(m["pins"][s]["alt"] for s in ("sclk", "mosi", "csTcan", "csPair")), alts, name)
            self.assertEqual(m["pins"]["miso"]["select"], select, name)
            self.assertEqual(variants.spi_module(m), int(q[-1]), name)

    def test_fixture_boards_are_not_listed(self):
        with self.assertRaises(variants.VariantError) as e:
            variants.load("mcu", "no-such-board")
        self.assertNotIn("aurix-fx", str(e.exception))

    def test_bench_names_the_module(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-fx-q2"))
        self.assertIn("{ 243u, 245u, 247u, { 242u, 226u, 230u, " + NONE13 + " }, 3u, 3u, { 3u, 3u, 3u }, 1u, VMCU_PULL_UP, 100000000u, 4u, 2u },", c)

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
        self.assertEqual(port_pin(m, "Bus0").value("PortPinId"), "208")   # the Dio test bus stays, on P13.0


class SpiWiring(unittest.TestCase):
    def test_fixture_fits_the_default_set(self):
        for fl in ("aurix", "spc58"):
            self.assertEqual(gen_config.spi_wiring_problems(fixture(fl), variants.load_set(variants.default_set(fl))), [])

    def test_board_on_another_module_needs_spi_lab_module(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-fx-q2"))
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModule: 0, aurix-fx-q2 needs 2", p)

    def test_other_board_needs_other_pins_select_and_clock(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("SCLK pin P22.3 (PortPinId 355): no PortPin configures it", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModule: 0, aurix-2 needs 3", p)
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabMisoSelect: 0, aurix-2 needs 3", p)   # TC33x P22.1 is QSPI3_MRSTD
        self.assertIn("/EcucConfig/Spi/SpiDriver/SpiLabModuleClockHz: 100000000, aurix-2 needs 80000000", p)

    def test_pin_in_the_wrong_alternate_function(self):
        m = fixture("spc58")
        port_pin(m, "SpiCs1").params["PortPinInitialMode"] = ["PORT_PIN_MODE_ALT1"]
        p = gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,spc58-1"))
        self.assertEqual(len(p), 1)
        self.assertIn("SpiCs1: PortPinInitialMode is PORT_PIN_MODE_ALT1, CS1 pin PB6 (PortPinId 22) needs PORT_PIN_MODE_ALT2", p[0])

    def test_non_numeric_port_pin_id_is_a_problem_not_a_traceback(self):
        m = fixture("aurix")
        port_pin(m, "SpiMiso").params["PortPinId"] = ["abc"]
        p = gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn("/SpiMiso/PortPinId: 'abc' is not a number", " ".join(p))

    def test_hex_port_pin_id_is_a_number(self):
        m = fixture("aurix")
        port_pin(m, "SpiSclk").params["PortPinId"] = ["0x14B"]
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set(variants.default_set("aurix"))), [])

    def test_miso_must_be_an_input(self):
        m = fixture("aurix")
        port_pin(m, "SpiMiso").params["PortPinDirection"] = ["PORT_PIN_OUT"]
        p = gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertEqual(len(p), 1)
        self.assertIn("SpiMiso: PortPinDirection is PORT_PIN_OUT, the board needs PORT_PIN_IN", p[0])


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

    def test_sync_must_start_low(self):
        p = self.check(lambda m: port_pin(m, "L9966Sync").params.update(PortPinLevelValue=["PORT_PIN_LEVEL_HIGH"]))
        self.assertEqual(p, ["/EcucConfig/Port/PortConfigSet/PortContainer_L9966/L9966Sync: PortPinLevelValue is "
                             "PORT_PIN_LEVEL_HIGH, L9966_SYNC pin P33.2 (PortPinId 530) needs PORT_PIN_LEVEL_LOW "
                             "(SYNC idles low: a rising edge can start the chips' sequencers)"])
        self.assertNotIn("reset", p[0])

    def test_sync_must_be_an_output(self):
        p = self.check(lambda m: port_pin(m, "L9966Sync").params.update(PortPinDirection=["PORT_PIN_IN"]))
        self.assertEqual(len(p), 1)
        self.assertIn("PortPinDirection is PORT_PIN_IN, L9966_SYNC pin P33.2 (PortPinId 530) needs PORT_PIN_OUT", p[0])

    def test_missing_sync_port_pin_and_channel(self):
        p = self.check(lambda m: port_pin(m, "L9966Sync").params.update(PortPinId=["999"]))
        self.assertEqual(p, ["L9966_SYNC pin P33.2 (PortPinId 530): no PortPin configures it (Board \u00a74, Other chips)"])
        p = self.check(lambda m: dio_channel(m, "L9966Sync").params.update(DioChannelId=["9"]))
        self.assertEqual(p, ["L9966_SYNC pin P33.2 (PortPinId 530): no DioChannel drives it (DioPortId 33, DioChannelId 2)"])

    def test_the_second_rst_line_is_checked(self):
        p = self.check(lambda m: port_pin(m, "L9966RstC").params.update(PortPinLevelValue=["PORT_PIN_LEVEL_HIGH"]))
        self.assertEqual(len(p), 1)
        self.assertIn("PortPinLevelValue is PORT_PIN_LEVEL_HIGH, L9966_RST_C pin P33.1 (PortPinId 529) needs PORT_PIN_LEVEL_LOW", p[0])
        p = self.check(lambda m: port_pin(m, "L9966RstC").params.update(PortPinInitialMode=["PORT_PIN_MODE_ALT1"]))
        self.assertIn("PortPinInitialMode is PORT_PIN_MODE_ALT1, L9966_RST_C pin P33.1 (PortPinId 529) needs PORT_PIN_MODE_DIO", " ".join(p))

    def test_every_int_line_is_checked(self):
        p = self.check(lambda m: port_pin(m, "L9966IntB").params.update(PortPinPull=["DOWN"]))
        self.assertEqual(len(p), 1)
        self.assertIn("PortPinPull is DOWN, L9966_INT_B pin P33.5 (PortPinId 533) needs NONE (the board has a 10 kOhm pull-up)", p[0])
        p = self.check(lambda m: port_pin(m, "L9966IntC").params.update(PortPinDirection=["PORT_PIN_OUT"]))
        self.assertIn("PortPinDirection is PORT_PIN_OUT, L9966_INT_C pin P33.6 (PortPinId 534) needs PORT_PIN_IN", " ".join(p))
        p = self.check(lambda m: dio_channel(m, "L9966IntC").params.update(DioChannelId=["4"]))
        self.assertEqual(p, ["L9966_INT_C pin P33.6 (PortPinId 534): no DioChannel reads it (DioPortId 33, DioChannelId 6)"])

    def test_tcan_nint_is_checked_like_an_int_line(self):
        p = self.check(lambda m: port_pin(m, "TcanNint").params.update(PortPinPull=["UP"]))
        self.assertEqual(len(p), 1)
        self.assertIn("PortPinPull is UP, TCAN_nINT pin P33.4 (PortPinId 532) needs NONE (the board has a 10 kOhm pull-up)", p[0])
        p = self.check(lambda m: port_pin(m, "TcanNint").params.update(PortPinDirection=["PORT_PIN_OUT"]))
        self.assertIn("PortPinDirection is PORT_PIN_OUT, TCAN_nINT pin P33.4 (PortPinId 532) needs PORT_PIN_IN", " ".join(p))
        p = self.check(lambda m: port_pin(m, "TcanNint").params.update(PortPinInitialMode=["PORT_PIN_MODE_ALT1"]))
        self.assertIn("PortPinInitialMode is PORT_PIN_MODE_ALT1, TCAN_nINT pin P33.4 (PortPinId 532) needs PORT_PIN_MODE_DIO", " ".join(p))
        p = self.check(lambda m: dio_channel(m, "TcanNint").params.update(DioChannelId=["5"]))
        self.assertEqual(p, ["TCAN_nINT pin P33.4 (PortPinId 532): no DioChannel reads it (DioPortId 33, DioChannelId 4)"])
        p = self.check(lambda m: port_pin(m, "TcanNint").params.update(PortPinId=["999"]))
        self.assertEqual(p, ["TCAN_nINT pin P33.4 (PortPinId 532): no PortPin configures it (Board \u00a74, Other chips)"])

    def test_the_reference_configuration_gives_the_tcan_a_port_pin_and_a_channel(self):
        m = reference("SBC-A,EE-A,aurix-1")
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1")), [])
        self.assertIn("532", [c.value("PortPinId") for c in gen_config.walk(m["Port"], "PortPin")])
        self.assertIn("TcanNint", [c.name for c in gen_config.walk(m["Dio"], "DioChannel")])

    def test_a_shared_rst_pin_needs_one_port_pin(self):
        m = reference("SBC-A,EE-A,aurix-1")   # chips A and B share RST P33.0
        ids = [c.value("PortPinId") for c in gen_config.walk(m["Port"], "PortPin")]
        self.assertEqual(ids.count("528"), 1)
        self.assertEqual(len([c for c in gen_config.walk(m["Dio"], "DioChannel") if c.name.startswith("L9966Rst")]), 2)
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1")), [])

    def test_lab_board_needs_no_side_pins(self):
        p = gen_config.spi_wiring_problems(fixture("spc58"), variants.load_set("seed:6:spc58"))   # a lab board (format 1)
        self.assertFalse([x for x in p if "L9966" in x])

    def test_side_pins_on_another_real_board(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("L9966_RST_A pin P00.0 (PortPinId 0): no PortPin configures it (Board §4, Other chips)", p)
        self.assertIn("/EcucConfig/Port/PortConfigSet/PortContainer_L9966/L9966RstAB: PortPinDirection is PORT_PIN_OUT, "
                      "L9966_INT_A pin P33.0 (PortPinId 528) needs PORT_PIN_IN", p)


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
    return {"Sbc": "SpiExternalDevice", "Eeprom": "SpiExternalDevice", "Tcan": "SpiExternalDevice", "L9966Pair": "SpiExternalDevice",
            "L9966C": "SpiExternalDevice", "SbcFrame": "SpiChannel", "SpiDriver": "SpiDriver"}[name]


class ReferenceConfiguration(unittest.TestCase):
    def test_no_step_8_problem_on_the_reference_of_real_boards(self):
        for spec in ["SBC-A,EE-A,aurix-1", "SBC-A,EE-A,aurix-2"] + ["seed:%d:aurix" % n for n in range(5)]:
            with self.subTest(spec):
                vs = variants.load_set(spec)
                m = reference(spec)
                self.assertEqual(gen_config.spi_wiring_problems(m, vs), [])
                channels = {pc.value("DioPortId") + "/" + cc.value("DioChannelId")
                            for pc in gen_config.walk(m["Dio"], "DioPort") for cc in pc.children("DioChannel")}
                pins = {int(c.value("PortPinId")) for c in gen_config.walk(m["Port"], "PortPin")}
                for net, pin, kind, _ in variants.chip_nets(vs["mcu"]):   # every side line has a PortPin and a DioChannel
                    if pin == "ESR0":
                        continue   # the TCAN2451's nRST goes to the reset input, no pin
                    pid = variants.pin_by_name("aurix", pin)
                    self.assertIn(pid, pins, net)
                    self.assertIn("%d/%d" % (pid // 16, pid % 16), channels, net)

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

    def test_the_chips_of_a_real_board_come_from_their_fixed_facts(self):
        m = reference("SBC-A,EE-A,aurix-1")   # the SBC and EEPROM variants have no part in a real board's configuration
        tcan, pair, c = (spi_container(m, n) for n in ("Tcan", "L9966Pair", "L9966C"))
        self.assertEqual([x.value("SpiCsIdentifier") for x in (tcan, pair, c)], ["CS0", "CS1", "CS2"])
        # TCAN2451: mode 0 (shift on the trailing edge, SCLK idles low), 2 MHz serves both frame formats (4 MHz one-byte mode)
        self.assertEqual((tcan.value("SpiDataShiftEdge"), tcan.value("SpiShiftClockIdleLevel"), float(tcan.value("SpiBaudrate"))),
                         ("TRAILING", "LOW", 2e6))
        # L9966: CPOL 0, CPHA 1, 10 MHz
        for x in (pair, c):
            self.assertEqual((x.value("SpiDataShiftEdge"), x.value("SpiShiftClockIdleLevel"), float(x.value("SpiBaudrate"))),
                             ("LEADING", "LOW", 10e6))
        self.assertEqual([port_pin(m, n).value("PortPinId") for n in ("SpiCsTcan", "SpiCsPair", "SpiCsC")], ["328", "329", "333"])
        self.assertEqual(gen_config.spi_wiring_problems(m, variants.load_set("SBC-A,EE-A,aurix-1")), [])

    def test_mode_3_shifts_data_on_the_leading_edge_with_a_high_idle_clock(self):
        sbc = spi_container(reference("SBC-C,EE-A,spc58-1"), "Sbc")
        self.assertEqual((sbc.value("SpiDataShiftEdge"), sbc.value("SpiShiftClockIdleLevel")), ("LEADING", "HIGH"))

    def test_a_set_the_generator_cannot_serve_is_not_solvable(self):
        facts = {"Tcan": dict(refcfg.CHIP_FACTS["Tcan"], sclkMaxHz=100000)}   # below the slowest QSPI clock at 100 MHz
        with mock.patch.dict(refcfg.CHIP_FACTS, facts):
            p = refcfg.solve(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn("/Tcan/SpiBaudrate: 100000 Hz with these CS times cannot be reached", p[0])


def digest(x):
    return hashlib.sha256(json.dumps(x, sort_keys=True).encode("utf-8")).hexdigest()


SEEDS = range(200)
FIXTURE_PINS = {"P00.5", "P00.6", "P00.7", "P00.8", "P00.9", "P10.5", "P13.0", "P13.1", "P13.2", "P13.3"}   # LEDs, switches, the unconfigured pin 9 of the Port/Dio tests, Flex, Dio bus


class SeededRealBoards(unittest.TestCase):
    """seed:N:aurix draws a format 2 board from the pin tables (R3a-1 slice 3)."""

    @classmethod
    def setUpClass(cls):
        cls.sets = {seed: variants.load_set("seed:%d:aurix" % seed) for seed in SEEDS}

    def test_two_hundred_seeds_draw_valid_solvable_boards(self):
        chips, modules = set(), set()
        for seed, vs in self.sets.items():
            with self.subTest(seed=seed):
                m = vs["mcu"]
                self.assertIn(m["chip"], ("tc36x", "tc33x"))
                for kind in variants.KINDS:
                    self.assertEqual(variants.validate(kind, vs[kind], kind), [])
                self.assertEqual(refcfg.solve(vs), [])
                chips.add(m["chip"])
                modules.add((m["chip"], m["board"]["qspi"]))
        self.assertEqual(chips, {"tc36x", "tc33x"})
        self.assertGreaterEqual(len(modules), 6)   # several modules of each chip are drawn

    def test_most_first_draws_are_solvable(self):
        redrawn = [seed for seed, vs in self.sets.items() if vs["draw"]]
        self.assertLessEqual(len(redrawn), len(SEEDS) // 20, redrawn)

    def test_only_modules_with_a_full_pin_set_are_drawn(self):
        for chip in ("tc36x", "tc33x"):
            for q in variants.seed_modules(chip):
                t = pintable.load(chip)["pins"]
                self.assertTrue([p for p in t if pintable.alt_of(chip, p, q + "_SCLK")], (chip, q))
                self.assertTrue([p for p in t if pintable.alt_of(chip, p, q + "_MTSR")], (chip, q))
                self.assertTrue([p for p in t if pintable.input_letter(chip, p, q + "_MRST")], (chip, q))
                self.assertGreaterEqual(len({p for p in t if variants.slso_of(chip, p, q) is not None}), 3, (chip, q))

    def test_side_pins_are_free_and_drivable(self):
        for seed, vs in self.sets.items():
            with self.subTest(seed=seed):
                m, b = vs["mcu"], vs["mcu"]["board"]
                chip, side = m["chip"], b["pins"]
                spi = [b["sclk"], b["mtsr"], b["mrst"]] + [b["cs"][k] for k in ("tcan", "l9966Pair", "l9966C")]
                rst = side["l9966Rst"]
                self.assertTrue(len(set(rst)) == 3 or (rst[0] == rst[1] and rst[2] != rst[0]), rst)
                lines = sorted(set(rst)) + [side["l9966Sync"]] + side["l9966Int"]
                every = spi + lines
                self.assertEqual(len(every), len(set(every)), every)   # no pin twice, except the shared RST
                self.assertFalse(set(every) & FIXTURE_PINS, every)
                for p in every:
                    self.assertIsNotNone(pintable.row(chip, p), p)
                for p in sorted(set(rst)) + [side["l9966Sync"]]:   # outputs: the chips stay in reset until a driver releases them
                    self.assertFalse(pintable.input_only(chip, p), p)

    def test_no_seed_pin_is_a_debug_pin(self):
        debug = {"P21.6", "P21.7", "P20.2"}   # JTAG TDI, TDO and TESTMODE
        self.assertTrue(debug <= set(variants.SEED_RESERVED))
        for seed, vs in self.sets.items():
            b = vs["mcu"]["board"]
            pins = {b["sclk"], b["mtsr"], b["mrst"], b["pins"]["l9966Sync"]} | set(b["cs"].values()) \
                | set(b["pins"]["l9966Rst"]) | set(b["pins"]["l9966Int"])
            self.assertFalse(pins & debug, (seed, pins & debug))

    def test_straps_sensors_and_other_fields(self):
        for seed, vs in self.sets.items():
            with self.subTest(seed=seed):
                m, b = vs["mcu"], vs["mcu"]["board"]
                straps = [x["ctrlCfg"] for x in b["l9966"]]
                self.assertEqual(sorted(s == "LOW" for s in straps[:2]), [False, True])
                self.assertIn(straps[2], variants.CTRL_CFG)
                sensors = b["sensors"]
                self.assertTrue(3 <= len(sensors) <= 5)
                self.assertEqual(len({(s["chip"], s["io"]) for s in sensors}), len(sensors))
                names = [s["name"] for s in sensors]
                self.assertEqual(len(set(names)), len(names))
                for s in sensors:
                    self.assertIn(s["name"], variants.SEED_SENSOR_NAMES[s["kind"]])
                    lo, hi = variants.SENSOR_RANGE[s["kind"]]
                    self.assertTrue(lo <= variants.sensor_value(s) <= hi)
                self.assertIn(b["misoPull"], ("NONE", "UP", "DOWN"))
                self.assertIn(m["spiClockHz"], variants.RANDOM_CLOCKS["aurix"])
                self.assertTrue(4 <= m["fifoDepth"] <= 6)
                ns = [variants.slso_of(m["chip"], b["cs"][k], b["qspi"]) for k in ("tcan", "l9966Pair", "l9966C")]
                self.assertEqual(len({n % 8 for n in ns}), 3, ns)   # one ECON each (ECON[cs & 7])
                self.assertEqual([b["csLines"][k] for k in ("tcan", "l9966Pair", "l9966C")], ns)
                self.assertNotIn("sbcCs", b)

    def test_the_cs_lines_are_drawn_in_any_order(self):
        orders = {tuple(vs["mcu"]["board"]["csLines"][k] for k in ("tcan", "l9966Pair", "l9966C")) for vs in self.sets.values()}
        self.assertGreater(len(orders), 20, orders)
        self.assertTrue(any(o[0] != 0 for o in orders) and any(o[1] != 1 for o in orders) and any(max(o) > 7 for o in orders))

    def test_kinds_and_switch_wiring_vary(self):
        sensors = [s for vs in self.sets.values() for s in vs["mcu"]["board"]["sensors"]]
        self.assertEqual({s["kind"] for s in sensors}, {"switch", "ntc", "pot"})
        self.assertEqual({s["to"] for s in sensors if s["kind"] == "switch"}, {"BAT", "GND"})
        rst = [vs["mcu"]["board"]["pins"]["l9966Rst"] for vs in self.sets.values()]
        self.assertTrue(any(r[0] == r[1] for r in rst) and any(len(set(r)) == 3 for r in rst))

    def test_the_same_spec_gives_the_same_variant(self):
        self.assertEqual(variants.load_set("seed:11:aurix"), self.sets[11])
        # and in another process, with another string hash seed
        code = ("import json, sys; sys.path.insert(0, 'tools'); import variants; "
                "print(json.dumps(variants.load_set('seed:11:aurix'), sort_keys=True))")
        env = dict(os.environ, PYTHONHASHSEED="123")
        out = subprocess.run([sys.executable, "-c", code], cwd=ROOT, env=env, capture_output=True, encoding="utf-8").stdout
        self.assertEqual(json.loads(out), json.loads(json.dumps(self.sets[11], sort_keys=True)))

    def test_a_seed_board_is_the_mcu_of_a_set(self):
        vs = variants.load_set("SBC-A,EE-A,seed:6:aurix")
        self.assertEqual(vs["mcu"], self.sets[6]["mcu"])
        self.assertEqual((vs["name"], vs["sbc"]["name"], vs["flavor"]), ("SBC-A,EE-A,seed:6:aurix", "SBC-A", "aurix"))
        self.assertEqual(refcfg.solve(vs), [])

    def test_the_moved_fixture_fits_a_seed_board(self):
        for seed in (0, 6, 13):
            vs = variants.load_set("SBC-A,EE-A,seed:%d:aurix" % seed)
            with tempfile.TemporaryDirectory() as tmp:
                path = os.path.join(tmp, "Mcal.arxml")
                with open(path, "w", encoding="utf-8") as f:
                    f.write(refcfg.fixture_arxml(vs))
                self.assertEqual(gen_config.spi_wiring_problems(gen_config.read_arxml(path), vs), [], seed)


class RandomSets(unittest.TestCase):
    def test_same_seed_same_set(self):
        self.assertEqual(variants.load_set("seed:7:aurix"), variants.load_set("seed:7:aurix"))

    def test_seed_7_aurix_is_pinned(self):
        """fixed values: the same N gives the same set in every process and on every machine"""
        vs = variants.load_set("seed:7:aurix")
        m = vs["mcu"]
        self.assertEqual((vs["name"], vs["draw"], vs["sbc"]["mode"], m["chip"], m["spiClockHz"], m["fifoDepth"]),
                         ("seed:7:aurix", 0, 2, "tc36x", 100000000, 4))
        b = m["board"]
        self.assertEqual((b["qspi"], b["sclk"], b["mtsr"], b["mrst"], b["cs"]), ("QSPI2", "P15.3", "P15.5", "P15.2",
                         {"tcan": "P14.6", "l9966Pair": "P14.7", "l9966C": "P20.6"}))
        self.assertEqual(b["pins"], {"l9966Rst": ["P11.11", "P11.11", "P20.3"], "l9966Sync": "P11.14",
                                     "l9966Int": ["P14.0", "P10.0", "P02.4"], "tcanNint": "P21.4", "tcanNrst": "ESR0"})
        self.assertEqual(([x["ctrlCfg"] for x in b["l9966"]], b["misoPull"]), (["HIGH", "LOW", "LOW"], "DOWN"))
        self.assertEqual([(s["chip"], s["io"], s["kind"], s["name"]) for s in b["sensors"]],
                         [(1, 3, "ntc", "CoolantTemp"), (1, 4, "ntc", "FuelTemp"), (2, 7, "switch", "HoodSw"), (2, 2, "switch", "TrunkSw")])
        # the keys load() adds: ALT numbers, the MISO select (P15.2 is QSPI2_MRSTE) and the CS lines
        # (SLSO2, SLSO4 and SLSO8: any order, three different ECON registers 2, 4 and 0)
        self.assertEqual({k: (p["pin"], p.get("alt", p.get("select"))) for k, p in m["pins"].items()},
                         {"sclk": ("P15.3", 3), "mosi": ("P15.5", 3), "miso": ("P15.2", 4), "csTcan": ("P14.6", 3),
                          "csPair": ("P14.7", 3), "csC": ("P20.6", 4)})
        self.assertEqual(b["csLines"], {"tcan": 2, "l9966Pair": 4, "l9966C": 8})

    def test_seeds_and_flavors_give_different_sets(self):
        a, b, c = (variants.load_set(s) for s in ("seed:7:aurix", "seed:8:aurix", "seed:7:spc58"))
        self.assertNotEqual((a["sbc"], a["eeprom"], a["mcu"]["pins"]), (b["sbc"], b["eeprom"], b["mcu"]["pins"]))
        self.assertEqual((c["flavor"], c["mcu"]["spiUnit"]), ("spc58", "DSPI_0"))

    def test_names(self):
        vs = variants.load_set("seed:12:spc58")
        self.assertEqual((vs["name"], vs["sbc"]["name"], vs["eeprom"]["name"], vs["mcu"]["name"]),
                         ("seed:12:spc58", "SBC-s12", "EE-s12", "spc58-s12"))

    def test_fifty_spc58_seeds_are_valid_and_solvable(self):
        fl = "spc58"
        for seed in range(1, 51):
            with self.subTest(flavor=fl, seed=seed):
                vs = variants.load_set("seed:%d:%s" % (seed, fl))
                for kind in variants.KINDS:
                    self.assertEqual(variants.validate(kind, vs[kind], kind), [])
                self.assertEqual(refcfg.solve(vs), [])
                ports = {variants.pin_by_name(fl, p["pin"]) // 16 for p in vs["mcu"]["pins"].values()}
                self.assertLessEqual(ports, set(variants.RANDOM_PORTS[fl]))

    def test_spc58_seeds_do_not_change(self):
        """the SPC58 seeds are those of slice 2, value for value (a hash of the whole set)"""
        for spec, want in (("seed:7:spc58", "1009b0730c1ed7fd6951452ce1e70b17668643b656bbd0c6bc48490367cc21e3"),
                           ("seed:12:spc58", "5108788cdbb9e699f0f0aae6c3b3157cfdb2490eee0d1696afde040f8b04b40b")):
            self.assertEqual(digest(variants.load_set(spec)), want, spec)

    def test_aurix_sbc_and_eeprom_draws_do_not_change(self):
        vs = variants.load_set("seed:7:aurix")
        self.assertEqual(digest([vs["sbc"], vs["eeprom"]]), "9829dad4fec01b0719ea346a41607198f45bc6526e483ac1f009fa6d933811ec")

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
