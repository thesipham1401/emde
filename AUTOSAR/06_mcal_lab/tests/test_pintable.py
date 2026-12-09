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

    def test_no_signal_is_a_wrapped_fragment(self):
        # a name cut by the PDF's line wrap leaves a one-letter module prefix ("T_B")
        for chip in pintable.chips():
            for pin, r in pintable.load(chip)["pins"].items():
                for s in r["in"] + list(r["out"].values()):
                    self.assertGreaterEqual(len(s.split("_")[0]), 2, "%s %s" % (pin, s))

    def test_the_emergency_stop_inputs_are_whole(self):
        # fixed values from the data sheet (P21.2 page 66, P33.8 page 82), not from the reader
        self.assertEqual(pintable.row("tc36x", "P21.2")["in"][3:5], ["SCU_EMGSTOP_PORT_B", "ASCLIN3_ARXGN"])
        self.assertEqual(pintable.row("tc36x", "P33.8")["in"][3:], ["SCU_EMGSTOP_PORT_A"])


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


# a SYNTHETIC pin block (P20.15 is not a TC36x pin; its functions are made up, not the data sheet's) laid out the
# way pdftotext -layout prints a real one: columns interleaved, On codes off by a line
BLOCK = """\
Table 2-9 Port 20 Functions (cont'd)
Ball Symbol                Ctrl. Buffer       Function
E19 P20.15                                    Transmit output
           GTM_TIM2_IN6_6             PU1 /   Monitor input 2
           P20.15                             Reference input 2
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
        symbols, page = b["2-9"]["P20.15"]
        self.assertEqual(page, 62)
        ins, outs = pintable.decode(symbols, "P20.15")
        self.assertEqual(ins, ["GTM_TIM2_IN6_6"])
        self.assertEqual(outs, {"O1": "GTM_TOUT66", "O2": "ASCLIN1_ATX", "O3": "QSPI0_SLSO6", "O5": "CAN03_TXD",
                                "O7": "ASCLIN1_ASCLK"})

    def test_a_wrapped_name_is_joined(self):
        text = BLOCK.replace("GTM_TIM2_IN6_6 ", "SCU_EMGSTOP_POR\n           T_B\n           GTM_TIM2_IN6_6 ")
        symbols, _ = pintable.blocks(text)["2-9"]["P20.15"]
        self.assertEqual(pintable.decode(symbols, "P20.15")[0], ["SCU_EMGSTOP_PORT_B", "GTM_TIM2_IN6_6"])
        # two real symbols are not merged: a name that merely ends in _POR followed by an ordinary one
        text = BLOCK.replace("GTM_TIM2_IN6_6 ", "FOO_POR\n           GTM_TIM2_IN6_6 ")
        symbols, _ = pintable.blocks(text)["2-9"]["P20.15"]
        self.assertEqual(pintable.decode(symbols, "P20.15")[0], ["FOO_POR", "GTM_TIM2_IN6_6"])


class DataSheet(unittest.TestCase):
    def test_files_match_their_data_sheets(self):
        for chip in pintable.chips():
            text = pintable.datasheet_text(chip)
            if text is None:
                self.skipTest("datasheet text not found: needs pdftotext and %s" % pintable.SOURCES[chip]["pdf"])
            self.assertEqual(pintable.differences(chip, text), [], chip)


if __name__ == "__main__":
    unittest.main()
