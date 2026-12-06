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

    def __init__(self, flavor="aurix"):
        self.flavor = flavor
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

    def add(self, name, param, value):
        pv, found = self._values(name, param)
        copy = ET.fromstring(ET.tostring(found[0]))
        copy.find(Q + "VALUE").text = str(value)
        pv.append(copy)
        return self

    def generate(self):
        """Runs the generator; returns (exit code, printed lines)."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
            self.tree.write(path, encoding="utf-8", xml_declaration=True)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", self.flavor, "--arxml", path, "--board", board(self.flavor),
                                      "--out", os.path.join(tmp, "gen")])
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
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
                        "Mcu_Cfg.h", "Mcu_PBcfg.c", "Port_Cfg.h", "Port_PBcfg.c"]))

    def test_pll_dividers_are_computed(self):
        self.assertEqual(gen_config.pll_aurix(300e6)[1], {"Ndiv": 29, "Pdiv": 0, "K2div": 1})
        self.assertEqual(gen_config.pll_spc58(160e6)[1], {"Prediv": 1, "Mfd": 16, "Rfdphi": 4})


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


if __name__ == "__main__":
    unittest.main()
