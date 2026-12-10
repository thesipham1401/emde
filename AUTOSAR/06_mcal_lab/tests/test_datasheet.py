#!/usr/bin/env python3
"""test_datasheet.py - step 0: the datasheet pages of a variant set (LSBC, LEE25, MCU, board,
requirements, index) have their fixed section numbers and show the values of the variant files. Run:
    python tests/test_datasheet.py
"""
import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import datasheet  # noqa: E402
import pintable  # noqa: E402
import variants  # noqa: E402

SECTIONS = {
    "lsbc": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s4-5", "s5", "s6"],
    "lee25": ["s1", "s2", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s5", "s6"],
    "mcu": ["s1", "s1-1", "s2", "s2-1", "s2-2", "s2-3", "s2-4", "s2-5", "s3", "s3-1", "s3-2", "s4", "s5"],
    "board": ["s1", "s2", "s3", "s4"],
    "requirements": ["s1", "s2"],
    "index": ["s1"],
}
REAL_SECTIONS = dict(SECTIONS, requirements=["s1", "s2", "s3"])   # a real board (format 2) adds Requirements §3 Board chips


def text(page):
    """Visible text of a page: tags removed, entities kept as written."""
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", page))


def ids(page):
    return re.findall(r'<(?:section|h3) id="([^"]+)"', page)


class Sections(unittest.TestCase):
    def test_every_shipped_variant_has_the_fixed_sections(self):
        for sbc in ("SBC-A", "SBC-B", "SBC-C"):
            for ee in ("EE-A", "EE-B"):
                for mcu in ("aurix-1", "aurix-2", "spc58-1", "spc58-2"):
                    pages = datasheet.pages(variants.load_set("%s,%s,%s" % (sbc, ee, mcu)))
                    self.assertEqual(sorted(pages), sorted(SECTIONS))
                    for key, want in (REAL_SECTIONS if mcu.startswith("aurix") else SECTIONS).items():
                        with self.subTest(set=(sbc, ee, mcu), page=key):
                            self.assertEqual(ids(pages[key]), want)

    def test_every_page_links_to_all_pages(self):
        for key, page in datasheet.pages(variants.load_set("SBC-A,EE-A,aurix-1")).items():
            for target in ("index", "lsbc", "lee25", "mcu", "board", "requirements"):
                self.assertIn('href="%s.html"' % target, page, key)

    def test_random_set_has_the_same_sections(self):
        pages = datasheet.pages(variants.load_set("seed:7:aurix"))
        for key, want in REAL_SECTIONS.items():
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
        for want in ("set WEL when CS rises after exactly this one byte (8 bits)", "clear WEL when CS rises after exactly this one byte (8 bits)",
                     "cleared by WRDI, by a WRSR, and by a WRITE that ends on a byte boundary after at least one data byte (even when the bytes fall in a protected area)", "leave WEL clear and the WRITE does nothing",
                     "when CS rises after exactly one status byte; needs WEL",
                     "write within one page when CS rises on a byte boundary"):
            self.assertIn(want, t)

    def test_read_wraps_at_the_end_of_the_array(self):
        t = text(datasheet.lee25(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("wraps to address 0 after the last byte of the array", t)
        self.assertIn("read from the address on; wraps to address 0 after the last byte", t)


class Mcu(unittest.TestCase):
    def test_aurix(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))   # AURIX boards are real boards (format 2)
        for want in ("f QSPI , the module clock of QSPI0, is 100 MHz", "hold 4 frames",
                     "ECON.CPH = 1 latches data on the leading edge, which is SPI CPHA 0", "QSPI0_SCLK P20.11 ALT3",
                     "QSPI0 PISEL.MRIS (bits 2:0)", "(TQ + 1) × (Q + 1) × (A + B + C + 1)"):
            self.assertIn(want, t)
        self.assertNotIn("AURIX-style lab MCU", t)

    def test_a_seed_board_is_a_real_chip(self):
        vs = variants.load_set("seed:6:aurix")
        t = text(datasheet.mcu(vs))
        name = {"tc36x": "TC36x", "tc33x": "TC33x/TC32x"}[vs["mcu"]["chip"]]
        self.assertIn("%s (lab model)" % name, t)
        self.assertIn("this board wires %s" % vs["mcu"]["spiUnit"], t)
        self.assertNotIn("AURIX-style lab MCU", t)

    def test_tc33x_board_on_qspi3(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-2")))
        for want in ("TC33x/TC32x (lab model)", "f QSPI , the module clock of QSPI3, is 80 MHz", "hold 6 frames",
                     "this board wires QSPI3", "QSPI3_SCLK P22.3 ALT3 TC33x/TC32x Table 2-43, page 168",
                     "QSPI3_SLSO1 P02.0 ALT3 TC33x/TC32x Table 2-35, page 136",
                     "QSPI3 PISEL.MRIS (bits 2:0)", "0 QSPI3_MRSTA P02.5 TC33x/TC32x Table 2-35, page 139",
                     "3 QSPI3_MRSTD P22.1 TC33x/TC32x Table 2-43, page 167", "package TQFP-144",
                     "The TC33x/TC32x (TQFP-144) has several QSPI modules"):
            self.assertIn(want, t)

    def test_one_builder_for_both_formats(self):
        # the MCU page of a real chip and of a lab MCU come from the same builder: shared sections, word for word
        self.assertFalse(hasattr(datasheet, "chip_mcu"))
        real = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        lab = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,spc58-1")))   # the lab branch stays for SPC58
        self.assertIn("The TC36x (LFBGA-292) has several QSPI modules; this board wires QSPI0", real)
        self.assertIn("DSPI_0 is the only SPI unit of this MCU", lab)
        for t in (real, lab):
            self.assertIn("It does not depend on the Mcu clock settings.", t)
            self.assertIn("Values not listed select no pin.", t)

    def test_real_mcu_cites_its_data_sheet(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("TC36x (lab model)", "The TC36x (LFBGA-292) has several QSPI modules; this board wires QSPI0",
                     "QSPI0_SCLK P20.11 ALT3 TC36x Table 2-9, page 63", "QSPI0_SLSO1 P20.9 ALT3 TC36x Table 2-9, page 62",
                     "input MRSTA is value 0", "0 QSPI0_MRSTA P20.12 TC36x Table 2-9, page 63", "On is ALTn. CSn is QSPI0_SLSOn in the data sheet.",
                     "Pin rows from the TC36x AA-Step Data Sheet V1.1, 2021-03, package LFBGA-292"):
            self.assertIn(want, t)
        self.assertNotIn("A made-up lab part", t)
        self.assertEqual(datasheet.miso_choices(variants.load_set("SBC-A,EE-A,aurix-1")), [(0, "P20.12")])

    def test_aurix_status_and_frame_length_follow_the_model(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("PT1F (11, end of a LAST frame)", t)
        self.assertIn("DL + 1 bytes (1..4 bytes: the total is limited to 32 bits) when BACON.BYTE = 1", t)
        self.assertNotIn("PT1F (frame finished)", t)

    def test_spc58(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,spc58-2")))
        for want in ("SPC58-style lab MCU", "f PER , the module clock of DSPI_0, is 40 MHz", "hold 5 frames", "CS0 PC3 ALT2: DSPI_0 CS0",
                     "SIUL2 IMCR40 (DSPI_0 SIN)", "3 PC2", "f PER × (1 + DBR) / (PBR × BR)", "MSCR: SSS = n with OBE = 1"):
            self.assertIn(want, t)

    def test_miso_table_names_the_board_pin_once_and_no_other_spi_pin(self):
        for spec in ("seed:6:spc58", "SBC-A,EE-A,spc58-1", "SBC-A,EE-A,spc58-2", "seed:5:spc58"):
            vs = variants.load_set(spec)
            rows = datasheet.miso_choices(vs)
            pins = vs["mcu"]["pins"]
            with self.subTest(spec):
                self.assertEqual([v for v, p in rows], list(range(8)))
                self.assertEqual(dict(rows)[pins["miso"]["select"]], pins["miso"]["pin"])
                names = [p for v, p in rows]
                self.assertEqual(len(set(names)), 8)
                self.assertFalse({pins[k]["pin"] for k in ("sclk", "mosi", "cs0", "cs1")} & set(names))


class PinOptions(unittest.TestCase):
    """MCU §3.1 of a real chip: every output option of the board's QSPI module, not a table of the board's own pins"""
    def section(self, vs):
        page = datasheet.mcu(vs)
        return text(page[page.index('id="s3-1"'):page.index('id="s3-2"')])

    def test_the_boards_sclk_pin_appears_with_its_alt(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-A,EE-A,aurix-2", "seed:6:aurix", "seed:11:aurix"):
            vs = variants.load_set(spec)
            m, t = vs["mcu"], self.section(vs)
            with self.subTest(spec):
                q, chip = m["spiUnit"], m["chip"]
                lines = m["board"]["csLines"]
                for key, sig in (("sclk", "SCLK"), ("mosi", "MTSR"), ("csTcan", "SLSO%d" % lines["tcan"]),
                                 ("csPair", "SLSO%d" % lines["l9966Pair"]), ("csC", "SLSO%d" % lines["l9966C"])):
                    pin = m["pins"][key]["pin"]
                    self.assertIn("%s_%s %s ALT%d %s" % (q, sig, pin, m["pins"][key]["alt"], pintable.cite(chip, pin)), t)
                self.assertIn("§3.1 %s pin options" % q, t)

    def test_options_that_are_not_on_the_board_appear_too(self):
        t = self.section(variants.load_set("SBC-A,EE-A,aurix-1"))   # the board: SCLK P20.11, MTSR P20.14, SLSO0/1 P20.8/9
        for want in ("QSPI0_SCLK P20.13 ALT5 TC36x Table 2-9, page 64", "QSPI0_MTSR P20.12 ALT4",
                     "QSPI0_SLSO7 P33.5 ALT2 TC36x Table 2-14, page 79", "QSPI0_SLSO13 P15.0 ALT3"):
            self.assertIn(want, t)
        t = self.section(variants.load_set("SBC-A,EE-A,aurix-2"))
        self.assertIn("QSPI3_SCLK P02.7 ALT3", t)
        self.assertIn("QSPI3_SLSO4 P00.2 ALT6", t)

    def test_no_table_of_the_boards_pins(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-A,EE-A,aurix-2", "seed:6:aurix"):
            page = datasheet.mcu(variants.load_set(spec))
            with self.subTest(spec):
                self.assertNotIn("<th>Signal</th><th>Pin</th><th>Function</th><th>Direction</th>", page)
                self.assertIn("<th>Function</th><th>Pin</th><th>ALT</th><th>Data sheet</th>", page)
                for gone in ("SPI output pins", "clock out", "chip select 0 out"):
                    self.assertNotIn(gone, page)
                self.assertIn("The board's own pins are on the Board page", text(page))
        lab = datasheet.mcu(variants.load_set("SBC-A,EE-A,spc58-1"))   # the lab page keeps its table of the board's pins
        self.assertIn("§3.1 SPI output pins", lab)
        self.assertIn("<th>Signal</th><th>Pin</th><th>Function</th><th>Direction</th>", lab)

    def test_rows_are_the_data_sheet_sorted_by_function_then_pin(self):
        for chip in ("tc36x", "tc33x"):
            for q in ("QSPI0", "QSPI1", "QSPI2", "QSPI3"):
                rows = datasheet.pin_options(chip, q)
                with self.subTest(chip=chip, q=q):
                    self.assertTrue(rows)
                    for f, pin, alt in rows:
                        self.assertEqual(pintable.row(chip, pin)["out"]["O%d" % alt], f)
                        self.assertRegex(f, r"^%s_(SCLK|MTSR|SLSO\d+)$" % q)
                    want = [(f, pin) for pin, r in pintable.load(chip)["pins"].items() for f in r["out"].values()
                            if re.fullmatch(r"%s_(SCLK|MTSR|SLSO\d+)" % q, f)]
                    self.assertEqual(sorted((f, pin) for f, pin, _ in rows), sorted(want))
                    order = [({"SCLK": (0, 0), "MTSR": (1, 0)}.get(f.split("_")[1]) or (2, int(f.split("SLSO")[1])),
                              (int(pin[1:3]), int(pin.split(".")[1]))) for f, pin, _ in rows]
                    self.assertEqual(order, sorted(order))
        self.assertNotIn("QSPI2_SCLKN", [f for f, _, _ in datasheet.pin_options("tc36x", "QSPI2")])   # LVDS outputs are not SPI master pins
        self.assertEqual([r[0] for r in datasheet.pin_options("tc36x", "QSPI0")][:4], ["QSPI0_SCLK", "QSPI0_SCLK", "QSPI0_MTSR", "QSPI0_MTSR"])


class Board(unittest.TestCase):
    def test_nets_follow_the_board(self):
        t = text(datasheet.board(variants.load_set("SBC-B,EE-B,spc58-2")))
        for want in ("SPI_CS0_N PC3 (CS0) EEPROM CS", "SPI_CS1_N PC4 (CS1) SBC CSN", "SPI_MISO PC2 (MISO) SBC SDO, EEPROM SO",
                     "The SBC is on CS1 and the EEPROM on CS0", "no pull resistor"):
            self.assertIn(want, t)

    def test_other_chips_of_a_real_board(self):
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("L9966_RST_AB P33.0 out L9966 A RST, L9966 B RST 10 kΩ to GND", "L9966_SYNC P33.2 out",
                     "L9966_INT_C P33.6 in L9966 C INT 10 kΩ to VDD", "TCAN_nINT P33.4 in TCAN2451 nINT 10 kΩ to VDD", "TCAN_nRST ESR0 – TCAN2451 nRST none (resets the ECU)",
                     "L9966 A LOW 10b P20.9, shared with L9966 B",
                     "L9966 C OPEN 11b P20.13", "BrakeSw L9966 A IO3 switch to battery (12 V) – open, closed open",
                     "CoolantTemp L9966 B IO4 NTC thermistor to GND R25 10 kΩ, β 3435 K −40 to 150 °C 25 °C",
                     "PedalPos L9966 C IO5 potentiometer (wiper voltage) – 0 to 5000 mV 2500 mV",
                     "the MCU, TCAN2451 and L9966 are real parts"):
            self.assertIn(want, t)
        self.assertNotIn("wired at the switch-over", t)
        self.assertIn("This board has no other chips.", text(datasheet.board(variants.load_set("SBC-A,EE-A,spc58-1"))))
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-2")))
        for want in ("L9966_RST_A P00.0 out L9966 A RST 10 kΩ to GND", "L9966_RST_C P00.3 out L9966 C RST",
                     "L9966_SYNC P00.4 out L9966 A SYNC, L9966 B SYNC, L9966 C SYNC", "L9966_INT_C P33.7 in L9966 C INT 10 kΩ to VDD",
                     "L9966 B OPEN 11b P02.0, shared with L9966 A", "L9966 C HIGH 11b P22.2",
                     "OilPressSw L9966 C IO6 switch to GND – open, closed open",
                     "IntakeAirTemp L9966 A IO2 NTC thermistor to GND R25 10 kΩ, β 3435 K −40 to 150 °C 40 °C",
                     "ThrottlePos L9966 B IO9 potentiometer (wiper voltage) – 0 to 5000 mV 900 mV"):
            self.assertIn(want, t)

    def test_the_spi_nets_of_a_real_board_go_to_its_three_chips(self):
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        for want in ("SPI_CS_TCAN_N P20.8 (SLSO0) TCAN2451 nCS", "SPI_CS_L9966AB_N P20.9 (SLSO1) L9966 A, B CS",
                     "SPI_CS_L9966C_N P20.13 (SLSO2) L9966 C CS", "SPI_SCLK P20.11 (SCLK) TCAN2451 SCK, L9966 A, B SCLK, L9966 C SCLK",
                     "SPI_MISO P20.12 (MISO) TCAN2451 SDO, L9966 A, B MISO, L9966 C MISO",
                     "The TCAN2451 is on CS0 (SLSO0), the L9966 pair (A and B, told apart by their chip address) on CS1 and L9966 C on CS2"):
            self.assertIn(want, t)
        for gone in ("The SBC is on", "SPI_CS0_N", "SBC CSN", "EEPROM CS"):
            self.assertNotIn(gone, t)
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-2")))   # the CS lines need not be 0, 1, 2
        self.assertIn("SPI_CS_L9966C_N P22.2 (SLSO12) L9966 C CS", t)

    def test_the_board_names_the_watchdog_jumper_as_a_lab_aid(self):
        t = text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("TCAN2451 watchdog jumper (a lab development-board aid, not a TCAN2451 feature)", t)
        self.assertIn("tcanWatchdogJumper", t)

    def test_pull_resistor_is_drawn_only_when_fitted(self):
        self.assertIn("10 kΩ to VDD", datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("10 kΩ pull-up", text(datasheet.board(variants.load_set("SBC-A,EE-A,aurix-1"))))
        self.assertNotIn("10 kΩ to", datasheet.board(variants.load_set("SBC-A,EE-A,spc58-2")))   # no pull, no chips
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


CHIP_LINES = [
    "RST lines (L9966_RST_*) held low until Port is initialised",
    "the chips stay in reset until a driver releases them",
    "SYNC line (L9966_SYNC) idles low",
    "TCAN2451 SPI clock f SCK at most 4 MHz; at most 2 MHz in two-byte mode (SPI_CONFIG.BYTE_CNT = 1) "
    "TCAN2451-Q1 data sheet (SLLSFO8C) §6.9 Switching Characteristics, page 24",
    "TCAN2451 SPI mode mode 0 after reset (CPOL = 0, CPHA = 0",
    "§8.3.9.3 Table 8-7, page 49; §9.1.3 Table 9-5, page 118",
    "L9966 SPI clock f SPICLK up to 10 MHz L9966 data sheet (DS12459 Rev 10) §13.1, page 51; §13.6 Table 39, page 58",
    "L9966 SPI mode CPOL = 0, CPHA = 1",
    "L9966 data sheet (DS12459 Rev 10) §13.3, page 53",
    "L9966 First SPI frame after RST release not before the blanking time PB (160 µs, its default after every reset)",
    "§5.6, pages 12 and 15; §16.17 Table 69 (PB reset value 00b = 160 µs), page 96",
]


class BoardChips(unittest.TestCase):
    """Requirements §3 Board chips: on a real board only; every chip figure cited from its data sheet"""
    def test_each_line_is_on_a_real_board(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-B,EE-B,aurix-2", "seed:6:aurix"):
            t = text(datasheet.requirements_page(variants.load_set(spec)))
            with self.subTest(spec):
                self.assertIn("§3 Board chips", t)
                for want in CHIP_LINES:
                    self.assertIn(want, t)
            self.assertIn("traffic, budgets and the board chips' needs", text(datasheet.index(variants.load_set(spec))))

    def test_footer_fits_a_real_board(self):
        for spec in ("SBC-A,EE-A,aurix-1", "SBC-B,EE-B,aurix-2"):
            t = text(datasheet.requirements_page(variants.load_set(spec)))
            with self.subTest(spec):
                self.assertNotIn("copies no real chip", t)
                self.assertIn("made-up lab parts (the SBC and the EEPROM); §3 quotes the real TCAN2451 and L9966 data sheets.", t)
                self.assertRegex(t, r"from devices/sbc/SBC-\w\.json, devices/eeprom/EE-\w\.json and devices/mcu/aurix-\d\.json")
        self.assertIn("copies no real chip", text(datasheet.requirements_page(variants.load_set("SBC-A,EE-A,spc58-1"))))

    def test_no_line_on_spc58(self):
        for spec in ("SBC-A,EE-A,spc58-1", "SBC-B,EE-A,spc58-2", "seed:6:spc58"):
            vs = variants.load_set(spec)
            t = text(datasheet.requirements_page(vs))
            with self.subTest(spec):
                self.assertEqual(datasheet.chip_requirements(vs), [])
                self.assertNotIn("Board chips", t)
                for word in ("TCAN2451", "L9966", "RST", "SYNC"):
                    self.assertNotIn(word, t)
                self.assertIn("traffic and budgets", text(datasheet.index(vs)))

    def test_every_chip_figure_cites_a_page(self):
        for chip, need, value, source in datasheet.chip_requirements(variants.load_set("SBC-A,EE-A,aurix-1")):
            if chip == "TCAN2451" or "MHz" in value or "µs" in value or "CPOL" in value:
                self.assertRegex(source, r"(SLLSFO8C|DS12459 Rev 10).*page \d+", need)

    def test_figures_agree_with_the_chip_models(self):
        # the page and vmcu/dev_*.c state the same data-sheet figures
        with open(os.path.join(ROOT, "vmcu", "dev_l9966.c"), encoding="utf-8") as f:
            l9966 = f.read()
        with open(os.path.join(ROOT, "vmcu", "dev_tcan2451.c"), encoding="utf-8") as f:
            tcan = f.read()
        self.assertIn("c->slave.sclkMaxHz = 10000000u;", l9966)
        self.assertIn("c->slave.cpol = 0u;", l9966)
        self.assertIn("c->slave.cpha = 1u;", l9966)
        self.assertIn("static const uint32_t pb[4] = { 160u, 80u, 40u, 16u };", l9966)
        self.assertIn("s_slave.sclkMaxHz = two_byte() ? 2000000u : 4000000u;", tcan)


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
        self.assertIn("from devices/sbc/SBC-B.json, devices/eeprom/EE-A.json and devices/mcu/aurix-1.json",
                      datasheet.requirements_page(variants.load_set("SBC-B,EE-A,aurix-1")))
        self.assertIn("from devices/sbc/SBC-B.json and devices/eeprom/EE-A.json",
                      datasheet.requirements_page(variants.load_set("SBC-B,EE-A,spc58-1")))
        self.assertIn("from devices/sbc/SBC-B.json, devices/eeprom/EE-A.json and devices/mcu/aurix-1.json",
                      datasheet.index(variants.load_set("SBC-B,EE-A,aurix-1")))

    def test_footer_names_a_fixture_board_file(self):
        self.assertIn("from tests/devices/mcu/aurix-fx-q2.json", datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-fx-q2")))

    def test_mcu_page_of_a_qspi2_fixture(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-fx-q2")))
        for want in ("QSPI2", "QSPI2_SCLK P15.3 ALT3 TC36x Table 2-8, page 55", "QSPI2_SLSO1 P14.2 ALT3 TC36x Table 2-7, page 49"):
            self.assertIn(want, t)
        self.assertNotIn("QSPI0", t)

    def test_command_line_writes_the_pages(self):
        with tempfile.TemporaryDirectory() as out:
            with contextlib.redirect_stdout(io.StringIO()) as o:
                self.assertEqual(datasheet.main(["SBC-B,EE-A,spc58-2", "--out", out]), 0)
            self.assertEqual(sorted(os.listdir(out)), ["board.html", "index.html", "lee25.html", "lsbc.html", "mcu.html", "requirements.html"])
            self.assertIn("for SBC-B,EE-A,spc58-2", o.getvalue())

    def test_command_line_reports_a_bad_set(self):
        with contextlib.redirect_stdout(io.StringIO()) as o:
            self.assertEqual(datasheet.main(["SBC-X,EE-A,aurix-1", "--out", "unused"]), 1)
        self.assertIn("ERROR devices/sbc/SBC-X.json: no such sbc variant", o.getvalue())


def build(*args):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py")] + list(args), cwd=ROOT,
                       capture_output=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


class ModelWording(unittest.TestCase):
    """sentences that must agree with the C models (final review)"""
    def test_watchdog_missed_window_wording(self):
        t = text(datasheet.lsbc(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("after a missed window the next trigger is accepted at any time, provided it comes within", t)
        self.assertNotIn("starts the next one where it closed", t)
        self.assertIn("First 4 bits of the frame shown.", t)

    def test_aurix_mcu_wording(self):
        t = text(datasheet.mcu(variants.load_set("SBC-A,EE-A,aurix-1")))
        self.assertIn("a long CS time needs a larger unit", t)
        self.assertNotIn("force a smaller Q", t)
        self.assertIn("DL + 1 bytes (1..4 bytes: the total is limited to 32 bits)", t)
        self.assertIn("TXF (9), RXF (10), PT1F (11", t)

    def test_floating_miso_needs_the_pin_pull_off(self):
        vs = variants.load_set("SBC-A,EE-A,aurix-1")
        vs["mcu"]["board"]["misoPull"] = "NONE"
        self.assertIn("unless the MISO pin's own pull is on, the MCU reads noise", text(datasheet.board(vs)))


class BuildCommand(unittest.TestCase):
    def test_sheets_of_a_seed_set(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--flavor", "spc58", "--seed", "7", "--out", d)
            self.assertEqual(code, 0, out)
            self.assertIn("datasheets of seed:7:spc58: ", out)
            with open(os.path.join(d, "mcu.html"), encoding="utf-8") as f:
                self.assertIn("seed:7:spc58", f.read())

    def test_sheets_of_a_shipped_set_without_flavor(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--variant", "SBC-C,EE-B,aurix-2", "--out", d)
            self.assertEqual(code, 0, out)
            with open(os.path.join(d, "lsbc.html"), encoding="utf-8") as f:
                self.assertIn("Variant <b>SBC-C</b>", f.read())

    def test_sheets_of_an_aurix_seed_are_a_real_board(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--seed", "6", "--out", d)
            self.assertEqual(code, 0, out)
            with open(os.path.join(d, "board.html"), encoding="utf-8") as f:
                self.assertIn("L9966_SYNC", f.read())

    def test_seeds_command(self):
        # 'seeds' runs whole suites, so a unit test only checks the empty run and the argument check
        code, out = build("seeds", "--count", "0", "--start", "5")
        self.assertEqual((code, out.strip()), (0, "RESULT seeds: 0/0 passed"))
        code, out = build("seeds", "--count", "-1")
        self.assertNotEqual(code, 0)
        self.assertIn("--count and --start must be 0 or more", out)

    def test_seed_and_variant_together_are_refused(self):
        code, out = build("sheets", "--seed", "7", "--variant", "SBC-A,EE-A,aurix-1")
        self.assertNotEqual(code, 0)
        self.assertIn("give --variant or --seed, not both", out)


if __name__ == "__main__":
    unittest.main()
