#!/usr/bin/env python3
"""test_comms.py - M3c: step 18 on the Comms app. It passes on the reference build and fails with late items on a configuration whose
SPI clocks are the slowest the generator accepts (built here in a temporary folder, the shared fixtures are not touched). The step builds
the application, so this file is not in build.py's PY_TESTS (step 18 of `build.py test` runs the first case already; the table and
notification checks are in test_traffic.py):
    python -m unittest discover -s tests -p "test_comms.py"
"""
import os
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build  # noqa: E402
import refcfg  # noqa: E402
import traffic  # noqa: E402
from variants import default_set, load_set  # noqa: E402


# the slowest SCLK the generator accepts for each device with the shipped CS times (the CS times and the baud rate share the time
# quantum): 2 MHz / 12 for the TCAN2451, 10 MHz / 60 for the L9966 pair and chip C. Slower values are rejected (SCLK / 20 is out of
# reach for the TCAN2451: 100 kHz), and on the L9966 side alone SCLK / 20 (500 kHz) is still fast enough for every deadline.
SLOWEST = {"Tcan": 12, "L9966Pair": 60, "L9966C": 60}


def slow_arxml(text, divisors):
    """The ARXML text with the SpiBaudrate of each SpiExternalDevice in divisors divided by its divisor."""
    ET.register_namespace("", refcfg.NS)
    root = ET.fromstring(text)
    n = 0
    for c in root.iter("{%s}ECUC-CONTAINER-VALUE" % refcfg.NS):
        name = c.find("{%s}SHORT-NAME" % refcfg.NS).text
        if name not in divisors:
            continue
        for p in c.iter("{%s}ECUC-NUMERICAL-PARAM-VALUE" % refcfg.NS):
            ref = p.find("{%s}DEFINITION-REF" % refcfg.NS)
            if ref is not None and ref.text.strip().endswith("/SpiBaudrate"):
                v = p.find("{%s}VALUE" % refcfg.NS)
                v.text = repr(float(v.text) / divisors[name])
                n += 1
    assert n == len(divisors), "every SpiExternalDevice has one SpiBaudrate"
    return refcfg._xml(root)


class Step18(unittest.TestCase):
    def test_passes_on_the_reference_build(self):
        problems = build.comms_step(True, default_set("aurix"), None)
        self.assertEqual(list(problems), [])

    def test_fails_with_late_items_at_the_slowest_spi_clocks(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(slow_arxml(refcfg.app_arxml(load_set(default_set("aurix"))), SLOWEST))
            problems = build.comms_step(True, default_set("aurix"), None, arxml=path)
        text = "\n".join(problems)
        self.assertTrue(problems, "the slow clocks must fail step 18")
        self.assertRegex(text, r"l9966_c_inputs \(CSeq\): \d+ of \d+ sequences late, the slowest took \d+ us against the 1000 us deadline")
        self.assertIn("check_config.py", text)   # the way to the estimate

    def test_the_problem_lines_name_the_item_and_the_deadline(self):
        jobs = [{"item": "tcan_status", "result": "ok", "latencyNs": 1500000, "t": 1},
                {"item": "l9966_inputs", "result": "ok", "latencyNs": 1000, "t": 1},
                {"item": "l9966_c_inputs", "result": "failed", "latencyNs": 0, "t": 2},
                {"item": "l9966_adc", "result": "missed", "latencyNs": 5, "t": 3}]
        loads = [{"t": 20000000, "busPct": 31.5, "spiIsrPct": 6.0}]
        problems = build.comms_problems(jobs, loads, [])
        text = "\n".join(problems)
        self.assertIn("tcan_status (TcanSeq): 1 of 1 sequences late, the slowest took 1500 us against the 1000 us deadline", text)
        self.assertIn("l9966_c_inputs (CSeq): 1 sequences failed", text)
        self.assertIn("l9966_adc (PairBurstSeq): no sequence ended ok", text)
        self.assertIn("l9966_adc (PairBurstSeq): 1 periods missed", text)
        self.assertIn("bus load 31.50 % in the 10 ms window ending at 20.0 ms, budget 30 %", text)
        self.assertIn("interrupt time 6.00 %", text)

    def test_a_hung_configuration_is_reported_as_failed_sequences_with_the_comms_warning_only(self):
        # an unrouted RX node or DMA end interrupt: the supervision (Spi_MainFunction_Handling) fails the sequences with the DET 0x5A
        jobs = [{"item": "tcan_status", "result": "failed", "latencyNs": 10000000, "t": 10000000},
                {"item": "tcan_status", "result": "failed", "latencyNs": 10000000, "t": 20000000}]
        warns = [{"type": "warn", "text": "Port: pin P00.1 is routed twice"}, {"type": "warn", "text": "Comms: BoardUp_Init failed"}]
        text = "\n".join(build.comms_problems(jobs, [], warns))
        self.assertIn("tcan_status (TcanSeq): 2 sequences failed (first at 10.000 ms)", text)
        self.assertNotIn("missed", text)
        self.assertIn("no sequence ended ok in", text)
        self.assertIn("; Comms: BoardUp_Init failed", text)   # the app's own warning, not the first warning of any kind
        self.assertNotIn("routed twice", text)

    def test_a_clean_run_has_no_problems(self):
        jobs = [{"item": n, "result": "ok", "latencyNs": 1000, "t": 1} for n, _, _, _, _ in traffic.TRAFFIC]
        loads = [{"t": 10000000, "busPct": 0.3, "spiIsrPct": 0.0}]
        self.assertEqual(build.comms_problems(jobs, loads, []), [])


if __name__ == "__main__":
    unittest.main()
