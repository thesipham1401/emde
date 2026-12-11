#!/usr/bin/env python3
"""test_snapshot.py - R5-1: the reference snapshot of aurix-1 (tools/snapshot, `build.py snapshot --ref`) has every field
of the format described in tools/snapshot/main.c, with sane values: for each device of the generated configuration the
wire measured the SCLK the generator computed, a lead, trail and idle time at least the configured ones, the device's
SPI mode, and the registers decode to what the raw values say. Needs clang (it builds and runs the snapshot program).
    python tests/test_snapshot.py
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def generated_config():
    """The devices and channels of the generated test configuration (build/aurix/gen/test/Spi_PBcfg.c), read from the value
    tables (not from the generator's comments): per device CsId, Cpol, Cpha, BaudrateHz, HwTiming, HwDelays; and the LsbFirst
    of every channel."""
    with open(os.path.join(ROOT, "build", "aurix", "gen", "test", "Spi_PBcfg.c"), encoding="utf-8") as f:
        text = f.read()
    devs = []
    body = re.search(r"Spi_Devices\[\] = \{(.*?)\n\};", text, re.S)
    assert body, "Spi_PBcfg.c has no Spi_Devices table"
    for m in re.finditer(r"\{ (\d+)u, \w+, \w+, (\d+)u, (\d+)u, (\d+)u, 0x([0-9A-F]+)u, 0x([0-9A-F]+)u \}", body.group(1)):
        g = m.groups()
        devs.append({"cs": int(g[0]), "cpol": int(g[1]), "cpha": int(g[2]), "hz": int(g[3]),
                     "timing": int(g[4], 16), "delays": int(g[5], 16)})
    chans = re.search(r"Spi_Channels\[\] = \{(.*?)\n\};", text, re.S)
    assert chans, "Spi_PBcfg.c has no Spi_Channels table"
    lsb = {m.group(1) == "TRUE" for m in re.finditer(r"\{ SPI_\w+, \d+u, (TRUE|FALSE),", chans.group(1))}
    return devs, lsb


class SnapshotRef(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.path = os.path.join(tempfile.mkdtemp(), "snapshot.json")
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py"), "snapshot", "--ref", "--out", cls.path],
                           cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
        if r.returncode != 0:
            raise AssertionError("build.py snapshot --ref failed:\n" + r.stdout + r.stderr)
        with open(cls.path, encoding="utf-8") as f:
            cls.snap = json.load(f)
        cls.devs, cls.lsb = generated_config()

    def test_header(self):
        s = self.snap
        self.assertEqual((s["format"], s["variant"], s["build"]), (1, "aurix-1", "ref"))
        self.assertIn(s["module"], range(4))
        self.assertGreater(s["fQspiHz"], 0)
        self.assertTrue(s["sequences"])
        self.assertTrue(all(q["result"] == 0 for q in s["sequences"]), s["sequences"])

    def test_registers_are_there_raw_and_decoded(self):
        regs = self.snap["regs"]
        self.assertEqual(sorted(regs), sorted(["GLOBALCON", "GLOBALCON1", "PISEL", "SSOC"] + ["ECON%d" % n for n in range(8)]))
        for name, r in regs.items():
            self.assertIsInstance(r["raw"], int, name)
            self.assertTrue(r["fields"], name)
        for n in range(8):
            e = regs["ECON%d" % n]
            self.assertEqual(sorted(e["fields"]), ["A", "B", "BE", "C", "CPH", "CPOL", "Q"])
            self.assertEqual((e["fields"]["Q"], e["fields"]["A"], e["fields"]["CPH"], e["fields"]["CPOL"]),
                             (e["raw"] & 63, (e["raw"] >> 6) & 3, (e["raw"] >> 12) & 1, (e["raw"] >> 13) & 1))
        g = regs["GLOBALCON"]
        self.assertEqual((g["fields"]["EN"], g["fields"]["MS"]), (1, 0))   # enabled, master
        self.assertEqual(g["fields"]["TQ"], g["raw"] & 255)

    def test_interrupt_mode_is_on_and_the_routing_is_in_the_snapshot(self):
        s = self.snap
        self.assertEqual((s["asyncMode"], s["asyncModeResult"]), ("interrupt", 0))
        src = s["src"]
        self.assertEqual(sorted(src), sorted(["QSPI%d%s" % (m, k) for m in range(4) for k in ("TX", "RX", "PT", "ERR")] +
                                             ["DMACH%d" % c for c in range(16)]))
        for name, node in src.items():
            self.assertEqual(sorted(node["fields"]), ["SRE", "SRPN", "SRR", "TOS"], name)
            self.assertEqual((node["fields"]["SRPN"], node["fields"]["SRE"], node["fields"]["TOS"]),
                             (node["raw"] & 255, node["raw"] >> 10 & 1, node["raw"] >> 11 & 3), name)
        m = s["module"]
        g = s["regs"]["GLOBALCON1"]["fields"]
        self.assertEqual(sorted(g), ["ERREN", "PT1EN", "RXEN", "TXEN"])
        self.assertEqual(g["RXEN"], 1)
        rx, tx = src["QSPI%dRX" % m]["fields"], src["QSPI%dTX" % m]["fields"]
        self.assertEqual((rx["SRE"], tx["SRE"] == 1, g["TXEN"]), (1, g["TXEN"] == 1, g["TXEN"]))
        if g["TXEN"]:   # DMA mode (the reference configuration): TX and RX go to DMA channels, the RX channel's end interrupt to CPU0
            self.assertEqual((tx["TOS"], rx["TOS"]), (1, 1))
            end = src["DMACH%d" % rx["SRPN"]]["fields"]
            self.assertEqual((end["SRE"], end["TOS"]), (1, 0))
        else:
            self.assertEqual(rx["TOS"], 0)
        others = [n for n, v in src.items() if v["raw"] and n not in ("QSPI%dRX" % m, "QSPI%dTX" % m) and not n.startswith("DMACH")]
        self.assertEqual(others, [])

    def test_the_driver_picked_the_boards_module_and_miso_select(self):
        s = self.snap
        self.assertEqual(s["moduleOk"], 1)
        self.assertEqual(s["module"], s["benchModule"])
        self.assertEqual(s["regs"]["PISEL"]["fields"]["MRIS"], s["benchMisoSelect"])

    def test_every_device_has_a_line_with_the_configured_values(self):
        s = self.snap
        lines = {l["cs"]: l for l in s["lines"]}
        unit_ns = lambda econ: (s["regs"]["GLOBALCON"]["fields"]["TQ"] + 1) * ((econ & 63) + 1) * 1e9 / s["fQspiHz"]
        self.assertGreaterEqual(len(self.devs), 1)
        for d in self.devs:
            l = lines.get(d["cs"])
            self.assertIsNotNone(l, "CS%d has no entry" % d["cs"])
            b, fr = l["bacon"], l["frame"]
            self.assertIsNotNone(b, d["cs"])
            self.assertIsNotNone(fr, d["cs"])
            self.assertEqual(b["fields"]["CS"], d["cs"])
            self.assertEqual(sorted(b["fields"]), sorted(["LAST", "IDLE", "LEAD", "TRAIL", "MSB", "BYTE", "DL", "CS"]))
            econ = s["regs"]["ECON%d" % (d["cs"] & 7)]   # CS 8..15 share ECON[cs & 7]
            self.assertEqual(econ["raw"] & 0xFFF, d["timing"] & 0xFFF, "ECON%d timing fields" % (d["cs"] & 7))
            self.assertEqual(fr["csInFunction"], 1)
            # SCLK: the wire rounds the half period to whole ns, so it may differ by that rounding (0.5 ns of the half period)
            tol = d["hz"] * d["hz"] / 1e9 + 1
            self.assertLessEqual(abs(fr["sclkHz"] - d["hz"]), tol, "CS%d SCLK %d, generated %d" % (d["cs"], fr["sclkHz"], d["hz"]))
            # lead and trail: the BACON the driver wrote, in units of TQ x (Q + 1) module clocks, rounded to ns
            u = unit_ns(econ["raw"])
            self.assertEqual(fr["leadNs"], round((b["fields"]["LEAD"] + 1) * u), "CS%d lead" % d["cs"])
            self.assertEqual(fr["trailNs"], round((b["fields"]["TRAIL"] + 1) * u), "CS%d trail" % d["cs"])
            self.assertEqual(b["raw"] & 0x71C70, d["delays"] & 0x71C70, "CS%d delays" % d["cs"])
            # idle: other lines' traffic is in it, so it is at least the unit's idle time, not equal to it
            self.assertIsNotNone(fr["idleNs"], d["cs"])
            self.assertGreaterEqual(fr["idleNs"], round((b["fields"]["IDLE"] + 1) * u))
            self.assertEqual((fr["cpol"], fr["cpha"]), (d["cpol"], d["cpha"]), d["cs"])
            self.assertEqual((fr["cpol"], fr["cpha"]), (econ["fields"]["CPOL"], 1 - econ["fields"]["CPH"]))   # CPH = 1 is CPHA 0
            self.assertEqual(fr["lsbFirst"], 1 - b["fields"]["MSB"])
            if len(self.lsb) == 1:   # every channel has the same bit order
                self.assertEqual(fr["lsbFirst"], 1 if True in self.lsb else 0)
            self.assertEqual(fr["bits"], b["fields"]["DL"] + 1 if not b["fields"]["BYTE"] else 8 * (b["fields"]["DL"] + 1))
            self.assertGreaterEqual(fr["windowBits"], fr["bits"])
            self.assertGreaterEqual(fr["windows"], 2)


if __name__ == "__main__":
    unittest.main()
