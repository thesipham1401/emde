#!/usr/bin/env python3
"""test_chipspec.py - tools/chipspec.py (the SPI facts of the TCAN2451 and the L9966, each with its data-sheet
citation) agrees with the C chip models, the reference configuration and the Requirements page. Run:
    python tests/test_chipspec.py
"""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import chipspec  # noqa: E402
import datasheet  # noqa: E402
import gen_config  # noqa: E402
import refcfg  # noqa: E402
import variants  # noqa: E402

TCAN, L9966 = chipspec.CHIPS["tcan"], chipspec.CHIPS["l9966"]


def source(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


def page_text(vs):
    t = re.sub(r"<[^>]+>", " ", datasheet.requirements_page(vs))
    return re.sub(r"\s+", " ", t)


def num(src, pattern):
    m = re.search(pattern, src)
    assert m, pattern
    return int(m.group(1))


class AgreesWithC(unittest.TestCase):
    def setUp(self):
        self.tcan_c = source("vmcu/dev_tcan2451.c")
        self.l9966_c = source("vmcu/dev_l9966.c")

    def test_tcan_cs_times(self):
        self.assertEqual(TCAN["lead_min_ns"], num(self.tcan_c, r"s_slave\.leadMinNs = (\d+)u"))
        self.assertEqual(TCAN["trail_min_ns"], num(self.tcan_c, r"s_slave\.trailMinNs = (\d+)u"))
        self.assertEqual(TCAN["idle_min_ns"], num(self.tcan_c, r"s_slave\.idleMinNs = (\d+)u"))

    def test_tcan_clock(self):
        m = re.search(r"s_slave\.sclkMaxHz = two_byte\(\) \? (\d+)u : (\d+)u;", self.tcan_c)
        self.assertIsNotNone(m)
        self.assertEqual((TCAN["sclk_max_two_byte_hz"], TCAN["sclk_max_hz"]), (int(m.group(1)), int(m.group(2))))

    def test_tcan_mode_after_reset(self):
        # SPI_CONFIG (09h) resets to 00h; the model takes CPOL = mode >> 1, CPHA = mode & 1
        row = re.search(r"s_resetValue\[128\] = \{\s*(.*?)\};", self.tcan_c, re.S).group(1)
        values = [v.strip() for v in re.sub(r"/\*.*?\*/", "", row).replace("\n", " ").split(",") if v.strip()]
        mode = int(values[9], 0) & 3
        self.assertEqual((TCAN["cpol"], TCAN["cpha"]), (mode >> 1, mode & 1))
        self.assertIn("s_slave.cpol = (uint8_t)(m >> 1);", self.tcan_c)
        self.assertIn("s_slave.cpha = (uint8_t)(m & 1u);", self.tcan_c)

    def test_tcan_frame(self):
        self.assertIn("(two_byte() || crc_on()) ? 24u : 16u;", self.tcan_c)
        self.assertEqual(TCAN["window_bits"], (16, 24))
        self.assertIn("cmd = (uint8_t)(s_in >> (s_inBits - 8u));", self.tcan_c)   # MSB first, byte fields
        self.assertFalse(TCAN["lsb_first"])
        self.assertEqual(TCAN["field_bits"], 8)

    def test_l9966(self):
        c = self.l9966_c
        self.assertEqual(L9966["cpol"], num(c, r"c->slave\.cpol = (\d+)u;"))
        self.assertEqual(L9966["cpha"], num(c, r"c->slave\.cpha = (\d+)u;"))
        self.assertEqual(L9966["sclk_max_hz"], num(c, r"c->slave\.sclkMaxHz = (\d+)u;"))
        self.assertEqual(L9966["lead_min_ns"], num(c, r"c->slave\.leadMinNs = (\d+)u;"))
        self.assertEqual(L9966["trail_min_ns"], num(c, r"c->slave\.trailMinNs = (\d+)u;"))
        self.assertEqual(L9966["idle_min_ns"], num(c, r"c->slave\.idleMinNs = (\d+)u;"))

    def test_l9966_frame(self):
        # one frame is 32 bits; otherwise 16-bit words, 16 + m * 16 bits in a burst
        self.assertIn("int ok = n == 32u || (c->write && n >= 64u && n % 16u == 0u", self.l9966_c)
        self.assertIn("} else if (n % 16u != 0u) {", self.l9966_c)
        self.assertEqual((L9966["window_min_bits"], L9966["window_step_bits"], L9966["field_bits"]), (32, 16, 16))
        self.assertFalse(L9966["lsb_first"])

    def test_cite_of_every_figure(self):
        for spec, doc in ((TCAN, "SLLSFO8C"), (L9966, "DS12459 Rev 10")):
            for key, value in spec.items():
                if key in ("name", "doc", "cite") or key.startswith("window_m") or key == "window_step_bits":
                    continue
                if value is None and key != "window_bits":
                    continue
                self.assertRegex(spec["cite"][key], r"%s.*page[s]? \d+" % doc, "%s %s" % (spec["name"], key))


class Helpers(unittest.TestCase):
    def test_window_ok(self):
        self.assertTrue(all(chipspec.window_ok(TCAN, b) for b in (16, 24)))
        self.assertFalse(any(chipspec.window_ok(TCAN, b) for b in (8, 32, 12)))
        self.assertTrue(all(chipspec.window_ok(L9966, b) for b in (32, 48, 64, 128)))
        self.assertFalse(any(chipspec.window_ok(L9966, b) for b in (16, 24, 40)))

    def test_chips_of_uses_the_cs_roles(self):
        for spec in ("aurix-1", "aurix-2", "aurix-fx-q1", "seed:6:aurix"):
            vs = variants.load_set(spec)
            rows = chipspec.chips_of(vs)
            self.assertEqual([k for k, _, _ in rows], [k for k, _, _ in datasheet.spi_chips(vs)])
            lines = vs["mcu"]["board"]["csLines"]
            self.assertEqual([n for _, _, n in rows], [lines["tcan"], lines["l9966Pair"], lines["l9966C"]])
            self.assertEqual([s["name"] for _, s, _ in rows], ["TCAN2451", "L9966", "L9966"])
            self.assertEqual(set(chipspec.DEVICE_OF_CHIP.values()), set(refcfg.DEVICE_OF_ROLE.values()))
            for k in chipspec.ROLE_OF_CHIP:
                self.assertEqual(refcfg.DEVICE_OF_ROLE[chipspec.ROLE_OF_CHIP[k]], chipspec.DEVICE_OF_CHIP[k])
                self.assertEqual(datasheet.CS_OF_CHIP[k], dict(variants.CS_ROLES)[chipspec.ROLE_OF_CHIP[k]])


class ReferenceIsClean(unittest.TestCase):
    """The reference configuration stays inside every limit of the table (what the checker will require)"""
    def test_refcfg_facts(self):
        for dev, key in (("Tcan", "tcan"), ("L9966Pair", "l9966"), ("L9966C", "l9966")):
            f, s = refcfg.CHIP_FACTS[dev], chipspec.CHIPS[key]
            self.assertEqual(f["mode"], s["cpol"] * 2 + s["cpha"], dev)
            self.assertLessEqual(f["sclkMaxHz"], s["sclk_max_hz"], dev)
            self.assertGreaterEqual(f["csLeadMinNs"], s["lead_min_ns"], dev)
            self.assertGreaterEqual(f["csTrailMinNs"], s["trail_min_ns"], dev)
            self.assertGreaterEqual(f["csIdleMinNs"], s["idle_min_ns"], dev)
        # one TCAN2451 device serves both frame formats, so it takes the two-byte limit
        self.assertEqual(refcfg.CHIP_FACTS["Tcan"]["sclkMaxHz"], TCAN["sclk_max_two_byte_hz"])

    def test_reference_widths_and_windows(self):
        spi = gen_config.read_arxml(os.path.join(ROOT, "config", "aurix", "Mcal.arxml"))["Spi"]
        drv = spi.children("SpiDriver")[0]
        chans = {}
        for c in drv.children("SpiChannel"):
            kind = c.params["SpiChannelType"][0]
            chans[c.name] = (int(c.params["SpiDataWidth"][0]), int(c.params["SpiIbNBuffers" if kind == "IB" else "SpiEbMaxLength"][0]))
            self.assertEqual(c.params["SpiTransferStart"][0] == "LSB", False)
        jobs = drv.children("SpiJob")
        self.assertTrue(jobs)
        for j in jobs:
            dev = j.refs["SpiDeviceAssignment"][0].split("/")[-1]
            spec = chipspec.CHIPS["tcan" if dev == "Tcan" else "l9966"]
            total = 0
            for r in j.refs["SpiChannelAssignment"]:
                width, length = chans[r.split("/")[-1]]
                self.assertEqual(width % spec["field_bits"], 0, "%s %s" % (j.name, r))
                total += width * length
            self.assertTrue(chipspec.window_ok(spec, total), "%s: %d bits" % (j.name, total))


class RequirementsPage(unittest.TestCase):
    def test_every_figure_is_on_the_page(self):
        for name in ("aurix-1", "aurix-2", "seed:6:aurix"):
            t = page_text(variants.load_set(name))
            with self.subTest(name):
                self.assertIn("at most 4 MHz; at most 2 MHz in two-byte mode", t)
                self.assertIn("mode 0 after reset (CPOL = 0, CPHA = 0", t)
                self.assertIn("at least 100 ns before the first SCK edge", t)
                self.assertIn("held at least 100 ns after the last SCK edge", t)
                self.assertIn("high at least 50 ns between two frames", t)
                self.assertIn("up to 10 MHz", t)
                self.assertIn("CPOL = 0, CPHA = 1", t)
                self.assertIn("CS low at least 180 ns before the first SCLK edge", t)
                self.assertIn("held at least 45 ns after the last SCLK edge", t)
                self.assertIn("high at least 400 ns between two accesses", t)
                self.assertIn("16 or 24 bits in one CS-low window", t)
                self.assertIn("32 bits, or more in steps of 16 (burst) in one CS-low window", t)
                for spec in (TCAN, L9966):   # every citation of the table is on the page
                    for key in ("sclk_max_hz", "lead_min_ns", "window_bits"):
                        self.assertIn(re.sub(r"\s+", " ", spec["cite"][key].replace("&", "&amp;")), t, (spec["name"], key))

    def test_rows_come_from_the_table(self):
        rows = datasheet.chip_requirements(variants.load_set("aurix-1"))
        sources = [r[3] for r in rows]
        for spec in (TCAN, L9966):
            for key in ("sclk_max_hz", "cpol", "lead_min_ns", "window_bits"):
                self.assertIn(spec["cite"][key], sources)


if __name__ == "__main__":
    unittest.main()
