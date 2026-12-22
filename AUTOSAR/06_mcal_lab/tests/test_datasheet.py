#!/usr/bin/env python3
"""test_datasheet.py - step 0: the datasheet pages of a variant set (MCU, board, requirements, index) have their
fixed section numbers and show the values of the variant files; there are no LSBC or LEE25 pages. Run:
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
    "mcu": ["s1", "s1-1", "s2", "s2-1", "s2-2", "s2-3", "s2-4", "s2-5", "s3", "s3-1", "s3-2", "s4", "s4-1", "s4-2", "s4-3", "s4-4", "s4-5", "s4-6", "s5", "s5-1", "s5-2", "s5-3"],
    "board": ["s1", "s2", "s3", "s4", "s5"],   # §5 CAN bus
    "requirements": ["s1", "s2", "s3", "s4", "s5", "s6", "s7"],   # §1 Board chips, §2 TCAN2451 watchdog, §3 CAN wake, §4 SPI traffic, §5 Timing, §6 Start-up, §7 Modes
    "index": ["s1"],
}


def text(page):
    """Visible text of a page: tags removed, entities kept as written."""
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", page))


def ids(page):
    return re.findall(r'<(?:section|h3) id="([^"]+)"', page)


class Sections(unittest.TestCase):
    def test_every_shipped_variant_has_the_fixed_sections(self):
        for mcu in ("aurix-1", "aurix-2"):
            pages = datasheet.pages(variants.load_set(mcu))
            self.assertEqual(sorted(pages), sorted(SECTIONS))
            for key, want in SECTIONS.items():
                with self.subTest(set=mcu, page=key):
                    self.assertEqual(ids(pages[key]), want)

    def test_there_are_no_lsbc_or_lee25_pages(self):
        for spec in ("aurix-1", "seed:7:aurix"):
            pages = datasheet.pages(variants.load_set(spec))
            self.assertEqual(sorted(pages), ["board", "index", "mcu", "requirements"])
            self.assertEqual([k for k, _ in datasheet.PAGES], ["mcu", "board", "requirements"])
            for key, page in pages.items():
                for gone in ("lsbc", "lee25", "LSBC", "LEE25"):
                    self.assertNotIn(gone, page, (spec, key, gone))
        for name in ("lsbc", "lee25"):
            self.assertFalse(hasattr(datasheet, name), name)

    def test_every_page_links_to_all_pages(self):
        for key, page in datasheet.pages(variants.load_set("aurix-1")).items():
            for target in ("index", "mcu", "board", "requirements"):
                self.assertIn('href="%s.html"' % target, page, key)

    def test_random_set_has_the_same_sections(self):
        pages = datasheet.pages(variants.load_set("seed:7:aurix"))
        for key, want in SECTIONS.items():
            self.assertEqual(ids(pages[key]), want)

    def test_pages_are_repeatable(self):
        vs = variants.load_set("seed:7:aurix")
        self.assertEqual(datasheet.pages(vs), datasheet.pages(vs))


class Mcu(unittest.TestCase):
    def test_aurix(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))   # every board is a real board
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
        t = text(datasheet.mcu(variants.load_set("aurix-2")))
        for want in ("TC33x/TC32x (lab model)", "f QSPI , the module clock of QSPI3, is 80 MHz", "hold 6 frames",
                     "this board wires QSPI3", "QSPI3_SCLK P22.3 ALT3 TC33x/TC32x Table 2-43, page 168",
                     "QSPI3_SLSO1 P02.0 ALT3 TC33x/TC32x Table 2-35, page 136",
                     "QSPI3 PISEL.MRIS (bits 2:0)", "0 QSPI3_MRSTA P02.5 TC33x/TC32x Table 2-35, page 139",
                     "3 QSPI3_MRSTD P22.1 TC33x/TC32x Table 2-43, page 167", "package TQFP-144",
                     "The TC33x/TC32x (TQFP-144) has several QSPI modules"):
            self.assertIn(want, t)

    def test_real_mcu_cites_its_data_sheet(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))
        for want in ("TC36x (lab model)", "The TC36x (LFBGA-292) has several QSPI modules; this board wires QSPI0",
                     "QSPI0_SCLK P20.11 ALT3 TC36x Table 2-9, page 63", "QSPI0_SLSO1 P20.9 ALT3 TC36x Table 2-9, page 62",
                     "input MRSTA is value 0", "0 QSPI0_MRSTA P20.12 TC36x Table 2-9, page 63", "On is ALTn. CSn is QSPI0_SLSOn in the data sheet.",
                     "Pin rows from the TC36x AA-Step Data Sheet V1.1, 2021-03, package LFBGA-292"):
            self.assertIn(want, t)
        self.assertNotIn("A made-up lab part", t)
        self.assertEqual(datasheet.miso_choices(variants.load_set("aurix-1")), [(0, "P20.12")])

    def test_mcu_page_has_the_interrupts_section(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))
        for want in ("§5 Interrupts", "§5.1 Service request nodes", "§5.2 QSPI requests", "§5.3 Dispatch",
                     "SRPN 7:0 service request priority, 0..255; higher wins", "SRE 10 service request enable",
                     "TOS 12:11 type of service: 0 = CPU0", "SRR 24 request pending", "CLRR 25 write 1: clear SRR",
                     "Lab layout", "SRC_QSPI0RX", "0 TXEN SRC_QSPI0TX the TX FIFO becomes empty",
                     "1 RXEN SRC_QSPI0RX a frame's reply enters the RX FIFO", "2 PT1EN SRC_QSPI0PT a frame with BACON.LAST ends",
                     "3 ERREN SRC_QSPI0ERR an ERRORFLAGS bit becomes set", "highest SRPN", "Lab simplification: no nesting (a running ISR delays every other one", "equal priorities run in source order", "SRPN 0 is serviced", "one CPU"):
            self.assertIn(want, t)
        for want in ("takes part in dispatch while SRR = 1, SRE = 1 and TOS = 0",
                     "raised while SRE = 0 stays in SRR and reaches the CPU as soon as SRE is set, as on silicon",
                     "clears it with CLRR before setting SRE"):
            self.assertIn(want, t)
        self.assertNotIn("Interrupt sources", t)
        self.assertIn("SRC_QSPI3RX", text(datasheet.mcu(variants.load_set("aurix-2"))))

    def test_mcu_page_has_the_dma_section(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))
        for want in ("§4 DMA", "§4.1 Lab DMA RAM and its two addresses", "§4.2 Channel registers (lab layout)", "§4.3 Routing a request to a channel",
                     "§4.4 Moves, circular buffers, the end of a job", "§4.5 Bus errors", "§4.6 QSPI register addresses",
                     "not verified against a document in this repo", "lab layout", "TC3xx names",
                     "0xD0000000..0xD000FFFF", "0x70000000..0x7000FFFF", "local address minus 0xD0000000 plus 0x70000000",
                     "TOS = 1", "SRPN is then the number of the DMA channel", "one move", "RROAT", "HTRE", "INTCT",
                     "never the TX channel", "SRC_DMACH0..SRC_DMACH15", "bus error",
                     "BACONENTRY 0xF0001C38", "DATAENTRY 0xF0001C3C", "RXEXIT 0xF0001C40"):
            self.assertIn(want, t)
        self.assertNotIn("Reserved: this section", t)
        self.assertIn("RXEXIT 0xF0001F40", text(datasheet.mcu(variants.load_set("aurix-2"))))   # QSPI3: 0x300 further

    def test_aurix_status_and_frame_length_follow_the_model(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))
        self.assertIn("PT1F (11, end of a LAST frame)", t)
        self.assertIn("DL + 1 bytes (1..4 bytes: the total is limited to 32 bits) when BACON.BYTE = 1", t)
        self.assertNotIn("PT1F (frame finished)", t)

class PinOptions(unittest.TestCase):
    """MCU §3.1 of a real chip: every output option of the board's QSPI module, not a table of the board's own pins"""
    def section(self, vs):
        page = datasheet.mcu(vs)
        return text(page[page.index('id="s3-1"'):page.index('id="s3-2"')])

    def test_the_boards_sclk_pin_appears_with_its_alt(self):
        for spec in ("aurix-1", "aurix-2", "seed:6:aurix", "seed:11:aurix"):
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
        t = self.section(variants.load_set("aurix-1"))   # the board: SCLK P20.11, MTSR P20.14, SLSO0/1 P20.8/9
        for want in ("QSPI0_SCLK P20.13 ALT5 TC36x Table 2-9, page 64", "QSPI0_MTSR P20.12 ALT4",
                     "QSPI0_SLSO7 P33.5 ALT2 TC36x Table 2-14, page 79", "QSPI0_SLSO13 P15.0 ALT3"):
            self.assertIn(want, t)
        t = self.section(variants.load_set("aurix-2"))
        self.assertIn("QSPI3_SCLK P02.7 ALT3", t)
        self.assertIn("QSPI3_SLSO4 P00.2 ALT6", t)

    def test_no_table_of_the_boards_pins(self):
        for spec in ("aurix-1", "aurix-2", "seed:6:aurix"):
            page = datasheet.mcu(variants.load_set(spec))
            with self.subTest(spec):
                self.assertNotIn("<th>Signal</th><th>Pin</th><th>Function</th><th>Direction</th>", page)
                self.assertIn("<th>Function</th><th>Pin</th><th>ALT</th><th>Data sheet</th>", page)
                for gone in ("SPI output pins", "clock out", "chip select 0 out"):
                    self.assertNotIn(gone, page)
                self.assertIn("The board's own pins are on the Board page", text(page))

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
    def test_no_lab_board_without_chips(self):
        for gone in ("lab MCU board", "This board has no other chips", "SPI_CS0_N", "SPI_CS1_N"):
            for spec in ("aurix-1", "aurix-2"):
                self.assertNotIn(gone, text(datasheet.board(variants.load_set(spec))), (spec, gone))
        self.assertFalse(hasattr(datasheet, "SIGNALS"))
        self.assertEqual(sorted(datasheet.UNIT), ["aurix"])

    def test_other_chips_of_a_real_board(self):
        t = text(datasheet.board(variants.load_set("aurix-1")))
        for want in ("L9966_RST_AB P33.0 out L9966 A RST, L9966 B RST 10 kΩ to GND", "L9966_SYNC P33.2 out",
                     "L9966_INT_C P33.6 in L9966 C INT 10 kΩ to VDD", "TCAN_nINT P33.4 in TCAN2451 nINT 10 kΩ to VDD", "TCAN_nRST ESR0 – TCAN2451 nRST none (resets the ECU)",
                     "L9966 A LOW 10b P20.9, shared with L9966 B",
                     "L9966 C OPEN 11b P20.13", "BrakeSw L9966 A IO3 switch to battery (12 V) – open, closed open",
                     "CoolantTemp L9966 B IO4 NTC thermistor to GND R25 10 kΩ, β 3435 K −40 to 150 °C 25 °C",
                     "PedalPos L9966 C IO5 potentiometer (wiper voltage) – 0 to 5000 mV 2500 mV",
                     "the MCU, TCAN2451 and L9966 are real parts"):
            self.assertIn(want, t)
        self.assertNotIn("wired at the switch-over", t)
        t = text(datasheet.board(variants.load_set("aurix-2")))
        for want in ("L9966_RST_A P00.0 out L9966 A RST 10 kΩ to GND", "L9966_RST_C P00.3 out L9966 C RST",
                     "L9966_SYNC P00.4 out L9966 A SYNC, L9966 B SYNC, L9966 C SYNC", "L9966_INT_C P33.7 in L9966 C INT 10 kΩ to VDD",
                     "L9966 B OPEN 11b P02.0, shared with L9966 A", "L9966 C HIGH 11b P22.2",
                     "OilPressSw L9966 C IO6 switch to GND – open, closed open",
                     "IntakeAirTemp L9966 A IO2 NTC thermistor to GND R25 10 kΩ, β 3435 K −40 to 150 °C 40 °C",
                     "ThrottlePos L9966 B IO9 potentiometer (wiper voltage) – 0 to 5000 mV 900 mV"):
            self.assertIn(want, t)

    def test_the_spi_nets_of_a_real_board_go_to_its_three_chips(self):
        t = text(datasheet.board(variants.load_set("aurix-1")))
        for want in ("SPI_CS_TCAN_N P20.8 (SLSO0) TCAN2451 nCS", "SPI_CS_L9966AB_N P20.9 (SLSO1) L9966 A, B CS",
                     "SPI_CS_L9966C_N P20.13 (SLSO2) L9966 C CS", "SPI_SCLK P20.11 (SCLK) TCAN2451 SCK, L9966 A, B SCLK, L9966 C SCLK",
                     "SPI_MISO P20.12 (MISO) TCAN2451 SDO, L9966 A, B MISO, L9966 C MISO",
                     "The TCAN2451 is on CS0 (SLSO0), the L9966 pair (A and B, told apart by their chip address) on CS1 and L9966 C on CS2"):
            self.assertIn(want, t)
        for gone in ("The SBC is on", "SPI_CS0_N", "SBC CSN", "EEPROM CS"):
            self.assertNotIn(gone, t)
        t = text(datasheet.board(variants.load_set("aurix-2")))   # the CS lines need not be 0, 1, 2
        self.assertIn("SPI_CS_L9966C_N P22.2 (SLSO12) L9966 C CS", t)

    def test_the_board_names_the_watchdog_jumper_as_a_lab_aid(self):
        t = text(datasheet.board(variants.load_set("aurix-1")))
        self.assertIn("TCAN2451 watchdog jumper (a lab development-board aid, not a TCAN2451 feature)", t)
        self.assertIn("tcanWatchdogJumper", t)

    def test_pull_resistor_is_drawn_only_when_fitted(self):
        self.assertIn("10 kΩ to VDD", datasheet.board(variants.load_set("aurix-1")))
        self.assertIn("10 kΩ pull-up", text(datasheet.board(variants.load_set("aurix-1"))))
        down = variants.load_set("aurix-1")
        down["mcu"]["board"]["misoPull"] = "DOWN"
        self.assertIn("10 kΩ to GND", datasheet.board(down))


class Requirements(unittest.TestCase):
    def test_no_sbc_or_eeprom_content(self):
        for spec in ("aurix-1",):
            t = text(datasheet.requirements_page(variants.load_set(spec)))
            for gone in ("WD_TRIG", "STATUS", "EEPROM", "SBC watchdog", "SPI bus load", "LSBC"):
                self.assertNotIn(gone, t, (spec, gone))
        self.assertFalse(hasattr(datasheet, "requirements"))

    def test_the_start_up_order(self):   # I4: §6, from tools/timing.py
        t = text(datasheet.requirements_page(variants.load_set("aurix-1")))
        self.assertIn("§6 Start-up (integration lab)", t)
        for want in ("EcuMDriverInitListZero", "EcuMLabDriverInitListTwo", "OsTaskAutostart", "POSTBUILD_PTR",
                     "switching to a PLL that has not locked fails (MCU_E_PLL_NOT_LOCKED)", "a development error reported before Det_Init is lost"):
            self.assertIn(want, t)

    def test_the_modes(self):   # I6: §7, from tools/modes.py
        t = text(datasheet.requirements_page(variants.load_set("aurix-1")))
        self.assertIn("§7 Modes (integration lab)", t)
        for want in ("Post-run: the ECU keeps running for 500 ms", "asleep within 560 ms of KL15 off", "booted within 10 ms",
                     "KL15 is P00.8", "EcuM_GoDownHaltPoll", "Spi_SyncTransmit is refused"):
            self.assertIn(want, t)

    def test_the_tcan_watchdog_service_requirement(self):
        t = text(datasheet.requirements_page(variants.load_set("aurix-1")))
        self.assertIn("§2 TCAN2451 watchdog service", t)
        for want in ("Initial long window after nRST rises", "600 ms at reset (WD_LW_SEL = 10b), selectable as 150, 300, 600 or 1000 ms",
                     "TCAN2451-Q1 data sheet (SLLSFO8C) §8.3.13.8, page 81; §9.1.13 Table 9-15, page 128",
                     "Trigger write FFh to WD_INPUT_TRIG (address 15h)", "§9.1.15 Table 9-17, page 130",
                     "WD_TIMER × WD_PRE, 4 ms to 20240 ms", "internal accuracy of ±15 %", "§8.3.13.8.2 Table 8-16, pages 84 and 85",
                     "a window watchdog is half closed, half open", "46.4 ms ± 11.2 ms", "Figure 8-43, page 87",
                     "exceeds WD_ERR_CNT_SET (16h[7:4], up to 15)", "§8.3.13.8.1, page 84",
                     "WD_CONFIG_1.WD_CONFIG = 00b disables the watchdog",
                     "Lab watchdog jumper with the jumper on", "tcanWatchdogJumper", "A lab development-board aid, not a TCAN2451 feature"):
            self.assertIn(want, t)

    def test_the_trigger_row_says_only_what_the_data_sheet_says(self):
        rows = {need: (value, source) for need, value, source in datasheet.tcan_watchdog_requirements(variants.load_set("aurix-1"))}
        self.assertEqual(rows["Trigger"][0], "write FFh to WD_INPUT_TRIG (address 15h)")
        self.assertNotIn("any other value", rows["Trigger"][0])
        self.assertIn("A missed or wrong trigger", rows)   # row 5 keeps the data sheet's words

    def test_the_switch_off_row_has_the_lock_rule(self):
        value, source = {n: (v, s) for n, v, s in datasheet.tcan_watchdog_requirements(variants.load_set("aurix-1"))}["Switching it off"]
        self.assertIn("one write to each of the four registers before the first trigger", value)
        self.assertIn("13h, 14h, 16h, 2Dh", value)
        self.assertIn("§8.3.13.8.2.1 and Figure 8-41, page 85", source)

    def test_the_esr0_wire_is_a_board_fact_cited_to_the_board(self):
        value, source = {n: (v, s) for n, v, s in datasheet.tcan_watchdog_requirements(variants.load_set("aurix-1"))}["A missed or wrong trigger"]
        self.assertIn("On this board nRST is wired to the MCU reset input ESR0", value)
        self.assertIn("lab board (Board §4", source)
        self.assertIn("§8.3.13.8.1, page 84", source)

    def test_every_watchdog_row_cites_a_page_except_the_lab_jumper(self):
        for need, value, source in datasheet.tcan_watchdog_requirements(variants.load_set("aurix-1")):
            if need == "Lab watchdog jumper":
                self.assertEqual(source, "lab board (Board §4)")
            else:
                self.assertRegex(source, r"SLLSFO8C\).*page", need)

    def test_the_watchdog_figures_agree_with_the_tcan_model(self):
        with open(os.path.join(ROOT, "vmcu", "dev_tcan2451.c"), encoding="utf-8") as f:
            tcan = f.read()
        self.assertIn("static const uint16_t s_longWindowMs[4] = { 150u, 300u, 600u, 1000u };", tcan)
        self.assertIn("{ 4u, 8u, 12u, 16u }", tcan)           # Table 8-16: the shortest period
        self.assertIn("{ 10240u, 20240u, 0u, 0u }", tcan)     # and the longest
        with open(os.path.join(ROOT, "vmcu", "dev_tcan2451.h"), encoding="utf-8") as f:
            self.assertIn("#define TCAN_REG_WD_INPUT_TRIG  0x15u", f.read())


class CanBoard(unittest.TestCase):
    """Board §5 CAN bus: the partner node when the variant has one, a note when it has none"""
    def test_no_partner_is_said_so(self):
        for spec in ("aurix-1", "aurix-2"):
            t = text(datasheet.board(variants.load_set(spec)))
            self.assertIn("§5 CAN bus", t)
            self.assertIn("CANH and CANL pins are on a CAN bus", t)
            self.assertIn("This variant has no partner", t)
            self.assertNotIn("partner node)", t)

    def test_a_partner_is_listed_with_its_wake_time(self):
        vs = variants.load_set("aurix-1")
        vs["mcu"]["partner"] = {"part": "TJA1463", "wupAtMs": 250}
        t = text(datasheet.board(vs))
        self.assertNotIn("This variant has no partner", t)
        self.assertIn("TCAN2451 CANH, CANL", t)
        self.assertIn("TJA1463 (partner node) CANH, CANL (the same two wires)", t)
        self.assertIn("sends one wake-up pattern at 250 ms of simulated time ( wupAtMs in the MCU variant file)", t)


# TJA1463 data sheet Rev. 3.0, 12 Feb 2025, written once here: Table 9 (Dynamic characteristics), PDF page 23: twake(busdom) and
# twake(busrec) 0.5 us min, 1.8 us max (Standby or Sleep mode); Table 9 continued, PDF page 24: tto(wake)bus 0.8 ms min, 9 ms max.
# The page (tools/datasheet.py) and the comment of vmcu/dev_tja1463.h are both checked against these.
TJA_TWAKE_BUS_US = ("0.5", "1.8")
TJA_TTO_WAKE_BUS_MS = ("0.8", "9")


class CanWake(unittest.TestCase):
    """Requirements §3 CAN wake: cited, and the figures are the C constants of the models"""
    def rows(self):
        return {n: (v, s) for n, v, s in datasheet.can_wake_requirements(variants.load_set("aurix-1"))}

    def test_the_section_is_on_the_page_and_cites_each_item(self):
        t = text(datasheet.requirements_page(variants.load_set("aurix-1")))
        self.assertIn("§3 CAN wake", t)
        for need, value, source in datasheet.can_wake_requirements(variants.load_set("aurix-1")):
            if need == "Lab partner (TJA1463) transmit timing":
                self.assertRegex(source, r"^lab choice \(vmcu/dev_tja1463\.h\); limits: TJA1463 data sheet \(Rev\. 3\.0, 12 Feb 2025\) .*page", need)
            else:
                self.assertRegex(source, r"(SLLSFO8C|Rev\. 3\.0, 12 Feb 2025)\) .*page \d+", need)
        v, s = self.rows()["TCAN2451 wake-up pattern (WUP)"]
        self.assertIn("§8.3.12.1, page 52 (Sleep to Standby); Figure 8-16, page 53; Figure 7-14 Sleep to Restart Timing, page 32", s)
        self.assertIn("ends in Standby", v)
        self.assertNotIn("wakes (Restart)", v)
        self.assertIn("§6.8 Timing Requirements, page 21", self.rows()["TCAN2451 t<sub>WK_FILTER</sub>"][1])
        self.assertIn("§6.8 Timing Requirements, page 21", self.rows()["TCAN2451 t<sub>WK_TIMEOUT</sub>"][1])

    def test_the_partner_timing_is_a_lab_choice_with_its_limits_cited(self):
        v, s = self.rows()["Lab partner (TJA1463) transmit timing"]
        self.assertIn("lab choice", v)
        self.assertIn("gives no transmit timing", v)
        self.assertIn("dominant 5 µs, recessive 5 µs, dominant 5 µs (15 µs in all)", v)
        self.assertIn("§7.2.2.2, page 12; Table 9, pages 23 and 24", s)
        v, s = self.rows()["TJA1463 receive limits (for reference)"]
        self.assertIn("%s µs min and %s µs max" % (TJA_TWAKE_BUS_US[0], TJA_TWAKE_BUS_US[1]), v)
        self.assertIn("%s ms min and %s ms max" % (TJA_TTO_WAKE_BUS_MS[0], TJA_TTO_WAKE_BUS_MS[1]), v)

    def test_the_figures_agree_with_the_c_constants(self):
        def define(path, name):
            with open(os.path.join(ROOT, "vmcu", path), encoding="utf-8") as f:
                return int(re.search(r"#define %s\s+(\d+)ull" % name, f.read()).group(1))
        self.assertEqual(define("dev_tcan2451.h", "TCAN_T_WK_FILTER_MIN_NS"), 500)       # 6.8: 0.5 µs
        self.assertEqual(define("dev_tcan2451.h", "TCAN_T_WK_FILTER_MAX_NS"), 950)       # 6.8: 0.95 µs
        self.assertEqual(define("dev_tcan2451.h", "TCAN_T_WK_TIMEOUT_MIN_NS"), 800000)   # 6.8: 0.8 ms
        self.assertEqual(define("dev_tcan2451.h", "TCAN_T_WK_TIMEOUT_MAX_NS"), 2000000)  # 6.8: 2 ms
        self.assertEqual(define("dev_tja1463.h", "TJA_WUP_DOM_NS"), 5000)
        self.assertEqual(define("dev_tja1463.h", "TJA_WUP_REC_NS"), 5000)
        v, _ = self.rows()["TCAN2451 t<sub>WK_FILTER</sub>"]
        self.assertIn("0.5 µs min, 0.95 µs max", v)
        self.assertIn("counts a phase from 0.95 µs", v)
        v, _ = self.rows()["TCAN2451 t<sub>WK_TIMEOUT</sub>"]
        self.assertIn("0.8 ms min, 2 ms max", v)
        self.assertIn("The lab model uses 0.8 ms", v)
        with open(os.path.join(ROOT, "vmcu", "dev_tja1463.h"), encoding="utf-8") as f:   # the TJA1463 limits quoted on the page
            h = f.read()
        for want in ("%s us min, %s us max" % TJA_TWAKE_BUS_US, "tto(wake)bus %s ms min, %s ms max" % TJA_TTO_WAKE_BUS_MS):
            self.assertIn(want, h)
        fmax = TJA_TWAKE_BUS_US[1]       # the lab partner's 1.8 us claim in the timing row names the same figure
        self.assertIn("%s µs for the TJA1463" % fmax, self.rows()["Lab partner (TJA1463) transmit timing"][0])
        self.assertIn("(0.8 ms)", self.rows()["Lab partner (TJA1463) transmit timing"][0])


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
    """Requirements §1 Board chips: on a real board only; every chip figure cited from its data sheet"""
    def test_each_line_is_on_a_real_board(self):
        for spec in ("aurix-1", "aurix-2", "seed:6:aurix"):
            t = text(datasheet.requirements_page(variants.load_set(spec)))
            with self.subTest(spec):
                self.assertIn("§1 Board chips", t)
                for want in CHIP_LINES:
                    self.assertIn(want, t)
            self.assertIn("what the TCAN2451 and the L9966 need, with the TCAN2451 watchdog service", text(datasheet.index(variants.load_set(spec))))

    def test_footer_fits_a_real_board(self):
        for spec in ("aurix-1", "aurix-2"):
            t = text(datasheet.requirements_page(variants.load_set(spec)))
            with self.subTest(spec):
                self.assertNotIn("copies no real chip", t)
                self.assertNotIn("made-up", t)
                self.assertIn("Every chip figure quotes the real TCAN2451 and L9966 data sheets", t)
                self.assertRegex(t, r"from devices/mcu/aurix-\d\.json\.")

    def test_every_chip_figure_cites_a_page(self):
        for chip, need, value, source in datasheet.chip_requirements(variants.load_set("aurix-1")):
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
        vs = variants.load_set("aurix-1")
        vs["name"] = "x<y>&"
        page = datasheet.requirements_page(vs)
        self.assertNotIn("x<y>", page)
        self.assertIn("x&lt;y&gt;&amp;", page)

    def test_footer_names_the_source(self):
        self.assertIn("from devices/mcu/aurix-1.json", datasheet.requirements_page(variants.load_set("aurix-1")))
        self.assertIn("from the random set seed:7:aurix", datasheet.board(variants.load_set("seed:7:aurix")))
        self.assertIn("from devices/mcu/aurix-1.json", datasheet.index(variants.load_set("aurix-1")))

    def test_footer_names_a_fixture_board_file(self):
        self.assertIn("from tests/devices/mcu/aurix-fx-q2.json", datasheet.mcu(variants.load_set("aurix-fx-q2")))

    def test_mcu_page_of_a_qspi2_fixture(self):
        t = text(datasheet.mcu(variants.load_set("aurix-fx-q2")))
        for want in ("QSPI2", "QSPI2_SCLK P15.3 ALT3 TC36x Table 2-8, page 55", "QSPI2_SLSO1 P14.2 ALT3 TC36x Table 2-7, page 49"):
            self.assertIn(want, t)
        self.assertNotIn("QSPI0", t)

    def test_command_line_writes_the_pages(self):
        with tempfile.TemporaryDirectory() as out:
            with contextlib.redirect_stdout(io.StringIO()) as o:
                self.assertEqual(datasheet.main(["aurix-2", "--out", out]), 0)
            self.assertEqual(sorted(os.listdir(out)), ["board.html", "index.html", "mcu.html", "requirements.html"])
            self.assertIn("for aurix-2", o.getvalue())

    def test_pages_of_the_retired_chips_are_removed_from_the_output_folder(self):
        with tempfile.TemporaryDirectory() as out:
            for name in ("lsbc.html", "lee25.html", "mine.html"):
                with open(os.path.join(out, name), "w", encoding="utf-8") as f:
                    f.write("old")
            datasheet.write_pages(variants.load_set("aurix-1"), out)
            self.assertEqual(sorted(os.listdir(out)), ["board.html", "index.html", "mcu.html", "mine.html", "requirements.html"])

    def test_command_line_reports_a_bad_set(self):
        with contextlib.redirect_stdout(io.StringIO()) as o:
            self.assertEqual(datasheet.main(["SBC-A,EE-A,aurix-1", "--out", "unused"]), 1)
        self.assertIn("ERROR a variant set is now one MCU variant name (for example aurix-1 or seed:7:aurix)", o.getvalue())


def build(*args):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py")] + list(args), cwd=ROOT,
                       capture_output=True, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


class ModelWording(unittest.TestCase):
    """sentences that must agree with the C models (final review)"""
    def test_aurix_mcu_wording(self):
        t = text(datasheet.mcu(variants.load_set("aurix-1")))
        self.assertIn("a long CS time needs a larger unit", t)
        self.assertNotIn("force a smaller Q", t)
        self.assertIn("DL + 1 bytes (1..4 bytes: the total is limited to 32 bits)", t)
        self.assertIn("TXF (9), RXF (10), PT1F (11", t)

    def test_floating_miso_needs_the_pin_pull_off(self):
        vs = variants.load_set("aurix-1")
        vs["mcu"]["board"]["misoPull"] = "NONE"
        self.assertIn("unless the MISO pin's own pull is on, the MCU reads noise", text(datasheet.board(vs)))


class BuildCommand(unittest.TestCase):
    def test_sheets_of_a_seed_set(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--flavor", "aurix", "--seed", "7", "--out", d)
            self.assertEqual(code, 0, out)
            self.assertIn("datasheets of seed:7:aurix: ", out)
            with open(os.path.join(d, "mcu.html"), encoding="utf-8") as f:
                self.assertIn("seed:7:aurix", f.read())

    def test_spc58_has_no_sheets(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--flavor", "spc58", "--out", d)
            self.assertEqual(code, 0, out)
            self.assertIn("SPC58 has no SPI board", out)
            self.assertEqual(os.listdir(d), [])
            code, out = build("sheets", "--flavor", "spc58", "--seed", "7", "--out", d)
            self.assertNotEqual(code, 0)
            self.assertIn("SPC58 has no SPI steps and no board variants", out)

    def test_sheets_of_a_shipped_set_without_flavor(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = build("sheets", "--variant", "aurix-2", "--out", d)
            self.assertEqual(code, 0, out)
            self.assertEqual(sorted(os.listdir(d)), ["board.html", "index.html", "mcu.html", "requirements.html"])
            with open(os.path.join(d, "requirements.html"), encoding="utf-8") as f:
                self.assertIn("Variant <b>aurix-2</b>", f.read())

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
        code, out = build("sheets", "--seed", "7", "--variant", "aurix-1")
        self.assertNotEqual(code, 0)
        self.assertIn("give --variant or --seed, not both", out)


class SpiTraffic(unittest.TestCase):
    """Requirements §4 SPI traffic: the table of tools/traffic.py, cited, and the two budgets"""
    def page(self):
        return text(datasheet.requirements_page(variants.load_set("aurix-1")))

    def test_the_section_shows_every_item_with_its_sequence_period_and_deadline(self):
        import traffic
        t = self.page()
        self.assertIn("§4 SPI traffic", t)
        for name, seq, period, deadline, what in traffic.TRAFFIC:
            self.assertIn("%s %s" % (name, what), t)
            self.assertIn("%s %d ms %g ms" % (seq, period, deadline / 1000.0), t)

    def test_each_item_cites_the_chip_data_sheet(self):
        rows = {r[0]: r for r in datasheet.spi_traffic(variants.load_set("aurix-1"))}
        self.assertEqual(sorted(rows), ["l9966_adc", "l9966_c_inputs", "l9966_inputs", "tcan_status"])
        self.assertIn("TCAN2451-Q1 data sheet (SLLSFO8C) §9.1.64 Table 9-66, page 179 (INT_1, 51h); §9.1.65 Table 9-67, page 180 (INT_2, 52h); "
                      "§9.1.66 Table 9-68, page 181 (INT_3, 53h)", rows["tcan_status"][2])
        for k in ("l9966_inputs", "l9966_c_inputs"):
            self.assertEqual(rows[k][2], "L9966 data sheet (DS12459 Rev 10) §16.27 Table 80, page 109 (DIG_IN_STAT, address E0h)")
        self.assertIn("§16.28 Tables 81 and 82, page 110 (SQNCR_RESULT_[1:15], addresses E1h to EFh", rows["l9966_adc"][2])
        self.assertIn("§13.5, page 55", rows["l9966_adc"][2])
        self.assertEqual(rows["tcan_status"][3:], ("<code>TcanSeq</code>", "10 ms", "1 ms"))
        self.assertEqual(rows["l9966_adc"][3:], ("<code>PairBurstSeq</code>", "100 ms", "2 ms"))

    def test_budgets_deadline_and_the_light_traffic_note(self):
        t = self.page()
        for want in ("Bus load 30 % in every 10 ms window", "the idle gap after a frame is not counted",
                     "Interrupt time 5 % in every 10 ms window", "Spi and DMA interrupt handlers",
                     "The time from the 10 ms tick that starts the period to the sequence's end notification", "started from its end notification",
                     "counts as missed",
                     "The traffic is light", "tools/check_config.py"):
            self.assertIn(want, t)

    def test_the_section_is_on_every_aurix_variants_page(self):
        for spec in ("aurix-1", "aurix-2", "aurix-fx-q1", "seed:6:aurix"):
            self.assertIn("§4 SPI traffic", text(datasheet.requirements_page(variants.load_set(spec))), spec)


if __name__ == "__main__":
    unittest.main()
