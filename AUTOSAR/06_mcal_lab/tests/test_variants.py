#!/usr/bin/env python3
"""test_variants.py - step 0: the shipped variant files are valid, broken ones are rejected, and a
variant set turns into the Bench_Cfg.c the vmcu models use; the step 8 wiring check finds SPI pins,
MISO select and module clock that do not fit the board; every set has a reference configuration the
generator accepts, and random sets (seed:N:<flavor>) are repeatable, valid and solvable. Run:
    python tests/test_variants.py
"""
import contextlib
import copy
import io
import json
import os
import re
import sys
import tempfile
import unittest
from unittest import mock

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
        self.assertTrue(set(variants.LAB_PORTS) < set(variants.AURIX_PORTS))


class BenchFile(unittest.TestCase):
    def test_aurix_default_set(self):
        c = variants.bench_c(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn('"SBC-A,EE-A,aurix-1",', c)
        # P20.11, P20.14, P20.12, CS0 P20.8, CS1 P20.9, ALT3 (TC36x pin table), MRIS 0 (MRSTA), pull-up, 100 MHz, FIFO 4
        self.assertIn("{ 331u, 334u, 332u, { 328u, 329u }, 3u, 3u, { 3u, 3u }, 0u, VMCU_PULL_UP, 100000000u, 4u, 0u },", c)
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
                     '{ "BrakeSw", 0u, 3u, VMCU_SENSOR_SWITCH, 1u, 0, 0u, 0u },   /* L9966 A IO3, switch to BAT, open at reset */',
                     '{ "CoolantTemp", 1u, 4u, VMCU_SENSOR_NTC, 0u, 25, 10000u, 3435u },   '
                     '/* L9966 B IO4, NTC to GND, R25 10000 ohm, beta 3435 K, 25 deg C at reset */',
                     '{ "PedalPos", 2u, 5u, VMCU_SENSOR_POT, 0u, 2500, 0u, 0u },   /* L9966 C IO5, pot, 2500 mV at reset */',
                     "static const Vmcu_ChipBoard s_chips = { 3u, { 0u, 1u, 1u }, s_nets, 6u, s_sensors, 3u };   /* CTRL_CFG LOW, HIGH, OPEN */",
                     "    &s_chips,\n};"):
            self.assertIn(want, c)

    def test_board_without_sensors(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        vs["mcu"]["board"]["sensors"] = []
        self.assertIn("s_nets, 6u, NULL, 0u };", variants.bench_c(vs))

    def test_lab_board_has_no_chips(self):
        self.assertIn("    NULL,   /* no chips beside the bench */\n};", variants.bench_c(variants.load_set("seed:6:aurix")))   # a lab board (format 1)

    def test_crc_variant_and_swapped_chip_selects(self):
        c = variants.bench_c(variants.load_set("SBC-B,EE-B,spc58-2"))
        self.assertIn("{ 32u, 33u, 34u, { 35u, 36u }, 1u, 1u, { 2u, 2u }, 3u, VMCU_PULL_NONE, 40000000u, 5u, 0u },", c)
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

    def test_the_bench_needs_slso0_and_slso1(self):
        self.expect(lambda b: b["cs"].update(l9966Pair="P20.13", l9966C="P20.9"),
                    "board.cs: the LSBC/LEE25 bench stays on CS0 and CS1 until the switch-over: cs.tcan and cs.l9966Pair must be "
                    "QSPI0_SLSO0 and QSPI0_SLSO1")

    def test_the_pair_needs_two_addresses(self):
        self.expect(lambda b: b["l9966"][1].update(ctrlCfg="LOW"), "board.l9966: L9966 0 and 1 share a chip select")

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

    def test_lab_board_needs_no_side_pins(self):
        p = gen_config.spi_wiring_problems(fixture("aurix"), variants.load_set("seed:6:aurix"))   # a lab board (format 1)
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

    def test_mode_3_shifts_data_on_the_leading_edge_with_a_high_idle_clock(self):
        sbc = spi_container(reference("SBC-C,EE-A,aurix-1"), "Sbc")
        self.assertEqual((sbc.value("SpiDataShiftEdge"), sbc.value("SpiShiftClockIdleLevel")), ("LEADING", "HIGH"))

    def test_a_set_the_generator_cannot_serve_is_not_solvable(self):
        def slow(d):
            d["sclkMaxHz"] = 100000   # below the slowest QSPI clock at 100 MHz
        with Broken("sbc", "SBC-A", slow):
            p = refcfg.solve(variants.load_set("SBC-A,EE-A,aurix-1"))
        self.assertIn("/Sbc/SpiBaudrate: 100000 Hz with these CS times cannot be reached", p[0])


class RandomSets(unittest.TestCase):
    def test_same_seed_same_set(self):
        self.assertEqual(variants.load_set("seed:7:aurix"), variants.load_set("seed:7:aurix"))

    def test_seed_7_aurix_is_pinned(self):
        """fixed values: the same N gives the same set in every process and on every machine"""
        vs = variants.load_set("seed:7:aurix")
        m = vs["mcu"]
        self.assertEqual((vs["name"], vs["draw"], vs["sbc"]["mode"], m["spiClockHz"]), ("seed:7:aurix", 0, 2, 100000000))
        self.assertEqual({k: (p["pin"], p.get("alt", p.get("select"))) for k, p in m["pins"].items()},
                         {"sclk": ("P14.8", 7), "mosi": ("P14.5", 7), "miso": ("P14.7", 6),
                          "cs0": ("P14.4", 4), "cs1": ("P14.10", 6)})
        self.assertEqual(m["board"], {"sbcCs": 0, "eepromCs": 1, "misoPull": "DOWN"})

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
