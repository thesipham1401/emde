#!/usr/bin/env python3
"""test_gen.py - step 7: the configuration generator accepts the lab configurations and rejects
every invalid configuration with `ERROR <ARXML path>: <message>`.

Each test takes a valid fixture ARXML, breaks one value, and checks the error. Run:
    python tests/test_gen.py
"""
import contextlib
import io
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

    def test_spi_module_is_generated(self):
        rc, _, _, c = Arxml().generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    0u,   /* SpiLabModule: QSPI0 */", c)
        rc, _, _, c = (Arxml().set("SpiDriver", "SpiLabModule", 2).set("Sbc", "SpiHwUnit", "QSPI2")
                       .set("Eeprom", "SpiHwUnit", "QSPI2").generate("Spi_PBcfg.c"))
        self.assertEqual(rc, 0)
        self.assertIn("    2u,   /* SpiLabModule: QSPI2 */", c)
        rc, _, _, c = Arxml("spc58").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("    0u,   /* SpiLabModule: DSPI_0 */", c)

    def test_spi_baud_rate_rounds_down(self):
        # 3 MHz is not reachable from fPER 80 MHz: the highest rate below it is 80 MHz / (PBR 7 x BR 4) = 2.857 MHz
        rc, _, _, c = Arxml("spc58").set("Sbc", "SpiBaudrate", "3.0E6").generate("Spi_PBcfg.c")
        self.assertEqual(rc, 0)
        self.assertIn("2857143 Hz (asked 3000000)", c)


class ChipFile(unittest.TestCase):
    """Chip_Cfg.c: the pins and ALT functions of the AURIX on the board."""

    def test_real_chip_from_its_pin_table(self):
        rc, _, files, c = Arxml(variant="SBC-A,EE-A,aurix-1").generate("Chip_Cfg.c")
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

    def test_only_aurix_has_one(self):
        rc, _, files = Arxml("spc58", variant="SBC-A,EE-A,spc58-1").generate()
        self.assertEqual(rc, 0)
        self.assertNotIn("Chip_Cfg.c", files)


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
        a = Arxml(variant="SBC-A,EE-A,aurix-1").set("SpiSclk", "PortPinMode", "PORT_PIN_MODE_ALT5")
        self.expect_error(a.set("SpiSclk", "PortPinInitialMode", "PORT_PIN_MODE_ALT5"), "/SpiSclk/PortPinMode",
                          "P20.11 has no ALT5 (TC36x Table 2-9, page 63: O1 GTM_TOUT67, O3 QSPI0_SCLK, O7 CCU61_COUT60)")

    def test_pin_the_real_package_does_not_have(self):
        self.expect_error(Arxml(variant="SBC-A,EE-A,aurix-1").set("LockLed", "PortPinId", 324), "/LockLed/PortPinId",
                          "P20.4 (PortPinId 324) does not exist on the TC36x LFBGA-292")

    def test_output_on_an_input_only_pin(self):
        # P20.2 = PortPinId 322 (TESTMODE): no O0 in the data sheet
        self.expect_error(Arxml(variant="SBC-A,EE-A,aurix-1").set("LockLed", "PortPinId", 322), "/LockLed/PortPinDirection",
                          "P20.2 is input-only (TC36x Table 2-9, page 59: no O0); it cannot be an output")

    def test_input_on_an_input_only_pin_is_accepted(self):
        # the check refuses outputs only: P20.2 (PortPinId 322) as PORT_PIN_IN is fine
        _, lines, _ = Arxml(variant="SBC-A,EE-A,aurix-1").set("LockLed", "PortPinId", 322).set("LockLed", "PortPinDirection", "PORT_PIN_IN").generate()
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

    def test_more_containers_than_the_driver_tables_hold(self):
        for name, kind in (("SbcJob", "SpiJob"), ("EeWren", "SpiChannel")):
            self.expect_error(Arxml().clone(name, 16), "/SpiDriver", "at most 16 SpiChannel / SpiJob / SpiSequence containers")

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

    def test_spi_module_missing_or_out_of_range(self):
        self.expect_error(Arxml().remove("SpiDriver", "SpiLabModule"), "/SpiDriver/SpiLabModule", "missing parameter SpiLabModule")
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 4), "/SpiDriver/SpiLabModule", "4 is outside 0..3")
        self.expect_error(Arxml("spc58").set("SpiDriver", "SpiLabModule", 1), "/SpiDriver/SpiLabModule",
                          "1, SPC58 has DSPI_0 only")

    def test_device_on_another_qspi_than_the_module(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModule", 2), "/Sbc/SpiHwUnit",
                          "'QSPI0' is not the SPI unit of this aurix (QSPI2)")

    def test_module_clock_out_of_range(self):
        self.expect_error(Arxml().set("SpiDriver", "SpiLabModuleClockHz", 0), "/SpiDriver/SpiLabModuleClockHz", "outside 1 MHz..300 MHz")


if __name__ == "__main__":
    unittest.main()
