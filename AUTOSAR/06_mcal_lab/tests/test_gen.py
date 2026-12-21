#!/usr/bin/env python3
"""test_gen.py - step 7: the configuration generator accepts the lab configurations and rejects
every invalid configuration with `ERROR <ARXML path>: <message>`.

Each test takes a valid fixture ARXML, breaks one value, and checks the error. Run:
    python tests/test_gen.py
"""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402

NS = "http://autosar.org/schema/r4.0"
ET.register_namespace("", NS)
Q = "{%s}" % NS


def fixture(flavor):
    return os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml")


def board(flavor):
    return os.path.join(ROOT, "tests", "config", flavor, "board.json")


class Arxml:
    """A fixture ARXML that a test can change before running the generator."""

    def __init__(self, flavor="aurix", variant=None):
        self.flavor, self.variant = flavor, variant
        self.tree = ET.parse(fixture(flavor))

    def _values(self, name, param):
        """The PARAMETER-VALUES of the container called `name` that has `param` (Port pins and
        Dio channels share short names), and the values of `param` in it."""
        for c in self.tree.iter(Q + "ECUC-CONTAINER-VALUE"):
            pv = c.find(Q + "PARAMETER-VALUES")
            if c.find(Q + "SHORT-NAME").text != name or pv is None:
                continue
            found = [p for p in pv if p.find(Q + "DEFINITION-REF").text.split("/")[-1] == param]
            if found:
                return pv, found
        raise KeyError("%s/%s" % (name, param))

    def set(self, name, param, value):
        _, found = self._values(name, param)
        found[0].find(Q + "VALUE").text = str(value)
        return self

    def remove(self, name, param):
        pv, found = self._values(name, param)
        for p in found:
            pv.remove(p)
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

    def clone(self, name, times):
        """Adds `times` copies of the container `name` (with new short names) next to it."""
        for parent in self.tree.iter():
            for c in list(parent):
                if c.tag == Q + "ECUC-CONTAINER-VALUE" and c.find(Q + "SHORT-NAME").text == name:
                    for i in range(times):
                        copy = ET.fromstring(ET.tostring(c))
                        copy.find(Q + "SHORT-NAME").text = "%s_x%d" % (name, i)
                        parent.append(copy)
                    return self
        raise KeyError(name)

    def add(self, name, param, value):
        pv, found = self._values(name, param)
        copy = ET.fromstring(ET.tostring(found[0]))
        copy.find(Q + "VALUE").text = str(value)
        pv.append(copy)
        return self

    def generate(self, read=None):
        """Runs the generator; returns (exit code, printed lines, file names), plus the text of file `read`."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
            self.tree.write(path, encoding="utf-8", xml_declaration=True)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", self.flavor, "--arxml", path, "--board", board(self.flavor),
                                      "--out", os.path.join(tmp, "gen")] + (["--variant", self.variant] if self.variant else []))
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
            if read is not None:
                with open(os.path.join(tmp, "gen", read), encoding="utf-8") as f:
                    return rc, out.getvalue().splitlines(), files, f.read()
        return rc, out.getvalue().splitlines(), files


class ValidConfigurations(unittest.TestCase):
    def test_fixtures_and_learner_configurations_generate(self):
        spi = {"aurix": ["Spi_Cfg.h", "Spi_PBcfg.c"], "spc58": ["Bench_Cfg.h"]}   # SPC58: no Spi module, a NULL bench pointer
        for flavor in ("aurix", "spc58"):
            for base in (os.path.join("tests", "config"), "config"):
                with tempfile.TemporaryDirectory() as tmp:
                    out = io.StringIO()
                    with contextlib.redirect_stdout(out):
                        rc = gen_config.main(["--flavor", flavor,
                                              "--arxml", os.path.join(ROOT, base, flavor, "Mcal.arxml"),
                                              "--board", os.path.join(ROOT, base, flavor, "board.json"), "--out", tmp])
                    self.assertEqual(rc, 0, "%s/%s: %s" % (base, flavor, out.getvalue()))
                    self.assertEqual(sorted(os.listdir(tmp)), sorted([
                        "Board_Cfg.c", "Board_Cfg.h", "Dio_Cfg.h", "Dio_Lcfg.c", "Gpt_Cfg.h", "Gpt_PBcfg.c",
                        "Mcu_Cfg.h", "Mcu_PBcfg.c", "Port_Cfg.h", "Port_PBcfg.c"] + spi[flavor] +
                        (["os"] if (flavor, base) == ("aurix", "config") else [])))   # the learner's starter Os module (integration lab)

    def test_pll_dividers_are_computed(self):
        self.assertEqual(gen_config.pll_aurix(300e6)[1], {"Ndiv": 29, "Pdiv": 0, "K2div": 1})
        self.assertEqual(gen_config.pll_spc58(160e6)[1], {"Prediv": 1, "Mfd": 16, "Rfdphi": 4})

    def test_spi_prescalers_are_computed(self):
        # AURIX, fQSPI 100 MHz: TCAN2451 (mode 0, CPHA 0) 2 MHz = Q 4 (unit 50 ns), A = B = C = 3 (SCLK = 100 MHz / (5 x 10));
        # lead and trail 2 units = 100 ns, idle 1 unit = 50 ns. L9966 (CPHA 1) 10 MHz = Q 4, A = 1, B = C = 0; lead 4 units = 200 ns,
        # trail 1 = 50 ns, idle 8 = 400 ns
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, TRUE, FALSE, 0u, 0u, 2000000u, 0x00000FC4u, 0x00010400u },", c)
        self.assertIn("{ 1u, TRUE, FALSE, 0u, 1u, 10000000u, 0x00000044u, 0x00000C70u },", c)

    def test_spi_module_is_generated(self):
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    0u,   /* SpiLabModule: QSPI0 */", c)
        rc, _, _, c = (Arxml().set("SpiDriver", "SpiLabModule", 2).set("Tcan", "SpiHwUnit", "QSPI2")
                       .set("L9966Pair", "SpiHwUnit", "QSPI2").set("L9966C", "SpiHwUnit", "QSPI2").generate("Spi_PBcfg.c"))
        self.assertEqual(rc, 0)
        self.assertIn("    2u,   /* SpiLabModule: QSPI2 */", c)

    def test_spi_baud_rate_rounds_down(self):
        # a rate the prescalers cannot hit exactly is rounded down, never up
        rc, _, _, c = Arxml().set("Tcan", "SpiBaudrate", "3.0E6").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertRegex(c, r"Tcan: \d+ Hz \(asked 3000000\)")
        self.assertNotRegex(c, r"Tcan: 3000000 Hz")

    def test_spc58_has_no_bench_but_a_null_pointer(self):
        rc, _, files, h = Arxml("spc58").generate("Bench_Cfg.h")
        self.assertEqual(rc, 0)
        self.assertIn("#define BENCH_CONFIG NULL", h)
        self.assertNotIn("Bench_Cfg.c", files)
        self.assertNotIn("Spi_Cfg.h", files)


class ChipFile(unittest.TestCase):
    """Chip_Cfg.c: the pins and ALT functions of the AURIX on the board."""

    def test_real_chip_from_its_pin_table(self):
        rc, _, files, c = Arxml(variant="aurix-1").generate("Chip_Cfg.c")
        self.assertEqual(rc, 0)
        self.assertIn('"tc36x",', c)
        self.assertIn("0x7FCFu", c)   # P20: pins 0..3 and 6..14
        self.assertIn("{ 0xAEu, 0xC6u, 0xF6u, 0xD6u, 0xDEu, 0xFEu, 0xE6u, 0xE6u, 0xEEu, 0xFEu, 0xC6u, 0x16u, 0x82u, 0x00u, 0x00u, 0x00u },   /* P00 */", c)
        self.assertIn("pins of P00, P02, P10, P11, P12, P13, P14, P15, P20, P21, P22, P23, P32, P33, P34 */", c)
        # input-only: P20.2 (TESTMODE), the 9th port
        self.assertIn("{ 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0004u, 0x0000u, 0x0000u, "
                      "0x0000u, 0x0000u, 0x0000u, 0x0000u },   /* input-only pins */", c)

    def test_a_seed_board_is_a_real_chip(self):
        # seed boards are real boards (R3a-1 slice 3): Chip_Cfg.c comes from the drawn chip's pin table, never the lab chip
        for seed in (6, 7):
            mcu = gen_config.load_set("seed:%d:aurix" % seed)["mcu"]
            c = gen_config.chip_c(mcu)
            self.assertIn('"%s",' % mcu["chip"], c)
            self.assertIn("generated by tools/gen_config.py from devices/mcu/pins/%s.json" % mcu["chip"], c)
            self.assertNotIn('"lab"', c)
        self.assertFalse(hasattr(gen_config, "LAB_PORTS"))

    def test_spc58_has_none(self):
        rc, _, files = Arxml("spc58").generate()
        self.assertEqual(rc, 0)
        self.assertNotIn("Chip_Cfg.c", files)


class WatchdogJumper(unittest.TestCase):
    """board.json tcanWatchdogJumper: the lab board's TCAN2451 watchdog jumper, carried into Bench_Cfg.c."""

    def run_gen(self, jumper):
        with tempfile.TemporaryDirectory() as tmp:
            with open(board("aurix"), encoding="utf-8") as f:
                data = json.load(f)
            if jumper is not None:
                data["tcanWatchdogJumper"] = jumper
            path = os.path.join(tmp, "board.json")
            with open(path, "w", encoding="utf-8") as f:
                json.dump(data, f)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", "aurix", "--arxml", fixture("aurix"), "--board", path, "--out", os.path.join(tmp, "gen"),
                                      "--variant", "aurix-1"])
            text = ""
            if rc == 0:
                with open(os.path.join(tmp, "gen", "Bench_Cfg.c"), encoding="utf-8") as f:
                    text = f.read()
            return rc, out.getvalue(), text

    def test_default_on(self):
        rc, _, c = self.run_gen(None)
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, 1u, 2u }, 1u, 0u, 0u };", c)
        self.assertIn("TCAN2451 watchdog jumper on", c)

    def test_explicit_values(self):
        self.assertIn("{ 0u, 1u, 2u }, 1u, 0u, 0u };", self.run_gen(True)[2])
        rc, _, c = self.run_gen(False)
        self.assertEqual(rc, 0)
        self.assertIn("{ 0u, 1u, 2u }, 0u, 0u, 0u };", c)
        self.assertIn("TCAN2451 watchdog jumper off", c)

    def test_only_true_or_false(self):
        rc, out, _ = self.run_gen("yes")
        self.assertEqual(rc, 1)
        self.assertIn("board.json/tcanWatchdogJumper: must be true or false, got 'yes'", out)

    def test_the_shipped_app_board_sets_it(self):
        with open(os.path.join(ROOT, "config", "aurix", "board.json"), encoding="utf-8") as f:
            self.assertIs(json.load(f)["tcanWatchdogJumper"], True)


class InvalidConfigurations(unittest.TestCase):
    def expect_error(self, arxml, path_end, message):
        rc, lines, files = arxml.generate()
        self.assertEqual(rc, 1, "the generator accepted a broken configuration")
        self.assertEqual(files, [], "no file may be written when there are errors")
        hits = [l for l in lines if l.startswith("ERROR ") and l.split(": ", 1)[0].endswith(path_end) and message in l]
        self.assertTrue(hits, "expected an error at ...%s containing '%s', got:\n%s" % (path_end, message, "\n".join(lines)))

    def test_duplicate_port_pin_id(self):
        self.expect_error(Arxml().set("AuxLed", "PortPinId", 5), "/AuxLed/PortPinId", "duplicate PortPinId 5")

    def test_pin_id_outside_the_chip(self):
        self.expect_error(Arxml().set("LockLed", "PortPinId", 600), "/LockLed/PortPinId", "does not exist")
        self.expect_error(Arxml("spc58").set("LockLed", "PortPinId", 128), "/LockLed/PortPinId", "does not exist")

    def test_initial_mode_not_in_the_mode_list(self):
        self.expect_error(Arxml().set("Flex", "PortPinInitialMode", "PORT_PIN_MODE_ALT3"),
                          "/Flex/PortPinInitialMode", "not one of the PortPinMode values")

    def test_alternate_mode_the_pin_does_not_have(self):
        self.expect_error(Arxml().add("LockLed", "PortPinMode", "PORT_PIN_MODE_ALT5"),
                          "/LockLed/PortPinMode", "does not support PORT_PIN_MODE_ALT5")

    def test_alternate_mode_the_real_pin_does_not_have(self):
        a = Arxml(variant="aurix-1").set("SpiSclk", "PortPinMode", "PORT_PIN_MODE_ALT5")
        self.expect_error(a.set("SpiSclk", "PortPinInitialMode", "PORT_PIN_MODE_ALT5"), "/SpiSclk/PortPinMode",
                          "P20.11 has no ALT5 (TC36x Table 2-9, page 63: O1 GTM_TOUT67, O3 QSPI0_SCLK, O7 CCU61_COUT60)")

    def test_pin_the_real_package_does_not_have(self):
        self.expect_error(Arxml(variant="aurix-1").set("LockLed", "PortPinId", 324), "/LockLed/PortPinId",
                          "P20.4 (PortPinId 324) does not exist on the TC36x LFBGA-292")

    def test_output_on_an_input_only_pin(self):
        # P20.2 = PortPinId 322 (TESTMODE): no O0 in the data sheet
        self.expect_error(Arxml(variant="aurix-1").set("LockLed", "PortPinId", 322), "/LockLed/PortPinDirection",
                          "P20.2 is input-only (TC36x Table 2-9, page 59: no O0); it cannot be an output")

    def test_input_on_an_input_only_pin_is_accepted(self):
        # the check refuses outputs only: P20.2 (PortPinId 322) as PORT_PIN_IN is fine
        _, lines, _ = Arxml(variant="aurix-1").set("LockLed", "PortPinId", 322).set("LockLed", "PortPinDirection", "PORT_PIN_IN").generate()
        self.assertFalse([l for l in lines if "input-only" in l or "PortPinDirection" in l], lines)   # other errors (the Dio channel) are not the point

    def test_output_without_level(self):
        self.expect_error(Arxml().remove("LockLed", "PortPinLevelValue"), "/LockLed/PortPinLevelValue", "needs PortPinLevelValue")

    def test_dio_channel_without_port_pin(self):
        self.expect_error(Arxml().set("Sense", "DioChannelId", 9), "/Sense/DioChannelId", "no PortPin is configured")

    def test_duplicate_dio_channel_id(self):
        self.expect_error(Arxml().set("Bus1", "DioChannelId", 0), "/Bus1/DioChannelId", "duplicate DioChannelId 0")

    def test_duplicate_gpt_channel_id(self):
        self.expect_error(Arxml().set("OneShot", "GptChannelId", 0), "/OneShot/GptChannelId", "duplicate GptChannelId 0")

    def test_group_mask_not_contiguous_with_offset(self):
        self.expect_error(Arxml().set("Nibble", "DioPortMask", 11), "/Nibble/DioPortMask", "not a contiguous run")
        self.expect_error(Arxml().set("Upper2", "DioPortOffset", 1), "/Upper2/DioPortMask", "not a contiguous run")

    def test_tick_frequency_differs_from_the_timer_clock(self):
        self.expect_error(Arxml().set("Cont", "GptChannelTickFrequency", 50000000),
                          "/Cont/GptChannelTickFrequency", "differs from the timer clock")

    def test_tick_value_max_above_32_bits(self):
        self.expect_error(Arxml().set("Cont", "GptChannelTickValueMax", 4294967296),
                          "/Cont/GptChannelTickValueMax", "does not fit the 32-bit timer")

    def test_unsupported_gpt_mode(self):
        self.expect_error(Arxml().set("Cont", "GptChannelMode", "GPT_CH_MODE_FREERUN"),
                          "/Cont/GptChannelMode", "is not supported")

    def test_unknown_hardware_channel(self):
        self.expect_error(Arxml().set("Cont", "GptHwChannel", "STM2_CMP0"), "/Cont/GptHwChannel", "is not a timer channel")

    def test_unreachable_pll_frequency(self):
        self.expect_error(Arxml().set("Main", "McuTargetFrequency", 900000000), "/Main/McuTargetFrequency", "cannot reach")
        self.expect_error(Arxml("spc58").set("Main", "McuTargetFrequency", 2000000000), "/Main/McuTargetFrequency", "cannot reach")

    def test_notification_without_function_name(self):
        self.expect_error(Arxml().set("OneShot", "GptNotification", ""), "/OneShot/GptNotification", "has no function name")


class InvalidSpiConfigurations(InvalidConfigurations):
    def test_level_other_than_2(self):
        self.expect_error(Arxml().set("SpiGeneral", "SpiLevelDelivered", 1), "/SpiGeneral/SpiLevelDelivered", "level 2")

    def test_missing_required_scalar(self):
        self.expect_error(Arxml().remove("SpiDriver", "SpiLabMisoSelect"), "/SpiDriver/SpiLabMisoSelect", "missing parameter SpiLabMisoSelect")
        self.expect_error(Arxml().remove("SpiGeneral", "SpiLevelDelivered"), "/SpiGeneral/SpiLevelDelivered", "missing parameter SpiLevelDelivered")

    def test_unreachable_baud_rate(self):
        self.expect_error(Arxml().set("Tcan", "SpiBaudrate", "100.0"), "/Tcan/SpiBaudrate", "cannot be reached")

    def test_cs_times_longer_than_the_qspi_can_delay_at_this_rate(self):
        self.expect_error(Arxml().set("Tcan", "SpiLabTimeCsIdleNs", 50000), "/Tcan/SpiBaudrate", "at most 8 units")

    def test_unknown_chip_select(self):
        # AURIX: CS0..CS15 (BACON.CS is 4 bits); the identifier is CS and the number, written without a sign or a leading zero
        for bad in ("CS16", "CS99", "CS-1", "CS01", "CS", "cs1", "CS1x", "SLSO1"):
            self.expect_error(Arxml().set("L9966C", "SpiCsIdentifier", bad), "/L9966C/SpiCsIdentifier",
                              "SpiCsIdentifier must be CS0..CS15 on AURIX, got '%s'" % bad)

    def test_every_aurix_chip_select_up_to_cs15_is_accepted(self):
        for n in (3, 7, 8, 12, 15):
            arxml = Arxml().set("L9966C", "SpiCsIdentifier", "CS%d" % n)
            if n == 8:
                arxml.set("Tcan", "SpiCsIdentifier", "CS5")   # CS8 would share ECON0 with Tcan's CS0 (next test)
            rc, lines, _, h = arxml.generate("Spi_Cfg.h")
            self.assertEqual(rc, 0, lines)
            self.assertIn("SpiConf_SpiExternalDevice_L9966C 2u   /* CS%d */" % n, h)

    def test_chip_selects_that_differ_by_8_share_one_econ(self):
        # the QSPI keeps one configuration per ECON[n & 7]: CS0 and CS8 would overwrite each other's baud and mode
        self.expect_error(Arxml().set("L9966C", "SpiCsIdentifier", "CS8"), "/L9966C/SpiCsIdentifier",
                          "CS8 shares the QSPI configuration ECON0 (ECON[n & 7]) with CS0 of Tcan: the chip-select lines of the devices must differ modulo 8")
        self.expect_error(Arxml().set("L9966Pair", "SpiCsIdentifier", "CS15").set("L9966C", "SpiCsIdentifier", "CS7"),
                          "/L9966C/SpiCsIdentifier", "shares the QSPI configuration ECON7")
        # the same line twice is not that problem
        rc, lines, _ = Arxml().set("L9966C", "SpiCsIdentifier", "CS1").generate()
        self.assertEqual(rc, 0, lines)

    def test_hardware_unit_of_the_other_chip(self):
        self.expect_error(Arxml().set("Tcan", "SpiHwUnit", "DSPI_0"), "/Tcan/SpiHwUnit", "is not the SPI unit of this aurix")

    def test_data_width_the_unit_cannot_send(self):
        self.expect_error(Arxml().set("TcanFrame", "SpiDataWidth", 33), "/TcanFrame/SpiDataWidth", "QSPI frames are 2..32 bits")

    def test_default_data_wider_than_the_frame(self):
        self.expect_error(Arxml().set("TcanFrame", "SpiDefaultData", 65536), "/TcanFrame/SpiDefaultData", "does not fit 16 bits")

    def test_ib_buffers_beyond_the_pool(self):
        self.expect_error(Arxml().set("TcanFrame", "SpiIbNBuffers", 63), "/SpiDriver", "the IB channels need 65 buffer elements")

    def test_more_containers_than_the_driver_tables_hold(self):
        for name, kind in (("TcanJob", "SpiJob"), ("TcanWide", "SpiChannel")):
            self.expect_error(Arxml().clone(name, 16), "/SpiDriver", "at most 16 SpiChannel / SpiJob / SpiSequence containers")

    def test_channel_id_gap(self):
        self.expect_error(Arxml().set("L9966Burst", "SpiChannelId", 7), "/SpiChannelId", "without gaps")

    def test_job_refers_to_something_that_is_not_a_channel(self):
        self.expect_error(Arxml().set_ref("TcanJob", "SpiChannelAssignment", 0, "Tcan"), "/TcanJob/SpiChannelAssignment",
                          "which is not a SpiChannel")

    def test_job_priority_above_3(self):
        self.expect_error(Arxml().set("TcanJob", "SpiJobPriority", 4), "/TcanJob/SpiJobPriority", "outside 0..3")

    def test_job_twice_in_a_sequence(self):
        self.expect_error(Arxml().set_ref("BoardSeq", "SpiJobAssignment", 2, "PairJob"), "/BoardSeq/SpiJobAssignment",
                          "only once in a sequence")

    def test_interruptible_sequence_not_allowed(self):
        self.expect_error(Arxml().set("SpiGeneral", "SpiInterruptibleSeqAllowed", "false"),
                          "/BoardSeq/SpiInterruptibleSequence", "not allowed")

    def test_spi_module_missing_or_out_of_range(self):
        self.expect_error(Arxml().remove("SpiDriver", "SpiLabModule"), "/SpiDriver/SpiLabModule", "missing parameter SpiLabModule")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 4), "/SpiDriver/SpiLabModule", "4 is outside 0..3")

    def test_irq_priority_is_generated(self):
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    10u,   /* SpiLabIrqPriority: SRPN of the RX request */", c)
        for v in (1, 255):
            rc, _, _, c = Arxml().set("SpiDriver", "SpiLabIrqPriority", v).generate("Spi_PBcfg.c")
            self.assertEqual(rc, 0)
            self.assertIn("    %du,   /* SpiLabIrqPriority" % v, c)

    def test_irq_priority_missing_or_out_of_range(self):
        self.expect_error(Arxml().remove("SpiDriver", "SpiLabIrqPriority"), "/SpiDriver/SpiLabIrqPriority", "missing parameter SpiLabIrqPriority")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabIrqPriority", 0), "/SpiDriver/SpiLabIrqPriority", "0 is outside 1..255")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabIrqPriority", 256), "/SpiDriver/SpiLabIrqPriority", "256 is outside 1..255")

    def test_layout_includes_the_irq_priority(self):
        st = gen_config.config_layout()["structs"]["Spi_ConfigType"]
        f = st["fields"]
        self.assertEqual(list(f)[-4:], ["IrqPriority", "DmaEnable", "DmaTxChannel", "DmaRxChannel"])
        self.assertEqual((f["IrqPriority"]["offset"], f["IrqPriority"]["size"]), (f["Module"]["offset"] + 1, 1))
        self.assertGreaterEqual(st["size"], f["DmaRxChannel"]["offset"] + 1)
        check = gen_config.config_layout_check_c(gen_config.config_layout())
        for name in ("IrqPriority", "DmaEnable", "DmaTxChannel", "DmaRxChannel"):
            self.assertIn("offsetof(Spi_ConfigType, %s)" % name, check)

    def test_dma_parameters_are_generated(self):
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    TRUE,  /* SpiLabDmaEnable: interrupt mode runs jobs by DMA */\n    4u,   /* SpiLabDmaTxChannel */\n"
                      "    5u,   /* SpiLabDmaRxChannel */\n};", c)
        rc, _, _, c = Arxml().set("SpiDriver", "SpiLabDmaEnable", "false").set("SpiDriver", "SpiLabDmaTxChannel", 15) \
            .set("SpiDriver", "SpiLabDmaRxChannel", 0).generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    FALSE, /* SpiLabDmaEnable", c)
        self.assertIn("    15u,   /* SpiLabDmaTxChannel */\n    0u,   /* SpiLabDmaRxChannel */", c)

    def test_dma_parameters_missing_or_invalid(self):
        for param in ("SpiLabDmaEnable", "SpiLabDmaTxChannel", "SpiLabDmaRxChannel"):
            self.expect_error(Arxml().remove("SpiDriver", param), "/SpiDriver/" + param, "missing parameter " + param)
        self.expect_error(Arxml().set("SpiDriver", "SpiLabDmaEnable", "maybe"), "/SpiDriver/SpiLabDmaEnable", "must be true or false")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabDmaTxChannel", 16), "/SpiDriver/SpiLabDmaTxChannel", "16 is outside 0..15")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabDmaTxChannel", -1), "/SpiDriver/SpiLabDmaTxChannel", "-1 is outside 0..15")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabDmaRxChannel", 16), "/SpiDriver/SpiLabDmaRxChannel", "16 is outside 0..15")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabDmaRxChannel", 4), "/SpiDriver/SpiLabDmaRxChannel", "same channel as SpiLabDmaTxChannel")

    def test_dma_job_frame_limit(self):
        burst = Arxml().set("L9966Burst", "SpiEbMaxLength", 64)
        rc, _, _, _ = burst.generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)   # exactly 64 frames
        self.expect_error(Arxml().set("L9966Burst", "SpiEbMaxLength", 64).set_ref("PairBurstJob", "SpiChannelAssignment", 1, "L9966Frame"),
                          "/PairBurstJob", "has 65 frames")
        rc, _, _, _ = Arxml().set("SpiDriver", "SpiLabDmaEnable", "false").set("L9966Burst", "SpiEbMaxLength", 64) \
            .set_ref("PairBurstJob", "SpiChannelAssignment", 1, "L9966Frame").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)   # the limit is DMA mode's

    def test_spc58_refuses_a_spi_module(self):
        a = Arxml("spc58")
        spi = next(m for m in ET.parse(fixture("aurix")).iter(Q + "ECUC-MODULE-CONFIGURATION-VALUES") if m.find(Q + "SHORT-NAME").text == "Spi")
        next(a.tree.getroot().iter(Q + "ELEMENTS")).append(spi)
        self.expect_error(a, "/EcucConfig/Spi", "SPC58 has no SPI steps")
        rc, lines, _ = a.generate()
        self.assertIn("ERROR /EcucConfig/Spi: SPC58 has no SPI steps", lines)

    def test_device_on_another_qspi_than_the_module(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 2), "/Tcan/SpiHwUnit",
                          "'QSPI0' is not the SPI unit of this aurix (QSPI2)")

    def test_module_clock_out_of_range(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModuleClockHz", 0), "/SpiDriver/SpiLabModuleClockHz", "outside 1 MHz..300 MHz")


if __name__ == "__main__":
    unittest.main()
