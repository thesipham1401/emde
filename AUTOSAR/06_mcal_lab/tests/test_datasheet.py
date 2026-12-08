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

    def test_ignored_frames_include_timing_violations_and_zero_the_next_reply(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("clocked faster than f SCLK max", "CS lead or trail time shorter than its minimum",
                     "An ignored frame also makes the data byte of the next reply 0"):
            self.assertIn(want, t)

    def test_mode_register_and_status_wake_bit(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("0 INIT (the reset state only), 1 NORMAL, 2 STANDBY, 3 SLEEP; writable values are 1 to 3, "
                      "writing 0 or any other value is refused and sets SPIERR", t)
        self.assertNotIn("other values set SPIERR", t)
        self.assertIn("bit 3 WAKE (reserved in the lab part, always reads 0)", t)

    def test_watchdog_stops_in_standby_and_fails_accumulate(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("Fails add up over the run: a good trigger does not clear the count, only the reset does", t)
        self.assertIn("Writing STANDBY or SLEEP to MODE stops the watchdog, and a later return to NORMAL does not restart it; "
                      "only a reset (which puts MODE back to INIT) arms it again", t)


class Lee25(unittest.TestCase):
    def test_values(self):
        t = text(datasheet.lee25(variants.load_set("SBC-A,EE-B,aurix-1")))
        for want in ("131072 bytes (128 KiB), 64-byte pages", "24-bit addresses (3 address bytes)", "t WC write cycle time 3 ms",
                     "f SCK SCK frequency 10 MHz", "one CS-low period", "Modes 0 (CPOL = 0, CPHA = 0) and 3", "0x02 WRITE 3 address bytes, 1..64 data bytes"):
            self.assertIn(want, t)
        self.assertEqual(re.findall(r">bit (\d+)<", datasheet.lee25(variants.load_set("SBC-A,EE-B,aurix-1"))), ["7", "6", "5", "4"])

    def test_commands_take_effect_when_cs_rises_on_a_byte_boundary(self):
        t = text(datasheet.lee25(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("A command takes effect only when CS rises on a byte boundary", t)
        self.assertIn("if CS rises in the middle of a byte, the command is aborted and does nothing", t)
        self.assertIn("A WRITE ended on a byte boundary programs the data bytes received so far (within the page)", t)
        self.assertIn("must therefore stay low across the whole command", t)
        self.assertNotIn("aborted before its last data byte writes nothing", t)
        for want in ("set WEL when CS rises on a byte boundary", "clear WEL when CS rises on a byte boundary",
                     "when CS rises after exactly one status byte; needs WEL",
                     "write within one page when CS rises on a byte boundary"):
            self.assertIn(want, t)

    def test_read_wraps_at_the_end_of_the_array(self):
        t = text(datasheet.lee25(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("wraps to address 0 after the last byte of the array", t)
        self.assertIn("read from the address on; wraps to address 0 after the last byte", t)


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
