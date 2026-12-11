#!/usr/bin/env python3
"""test_traffic.py - M3c: tools/traffic.py (the Requirements page, the checker) and app/Comms.h (the application) hold the same traffic
table, and the application configurations carry the end notifications of the four traffic sequences. No build needed (the step 18
builds are in test_comms.py)."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import refcfg  # noqa: E402
import traffic  # noqa: E402
from variants import default_set, load_set  # noqa: E402


def comms_h_table():
    """[(item, sequence, period_ms, deadline_us)] of the COMMS_ITEMS macro of app/Comms.h."""
    with open(os.path.join(ROOT, "app", "Comms.h"), encoding="utf-8") as f:
        text = f.read()
    body = text[text.index("#define COMMS_ITEMS(X)"):]
    body = body[:body.index("\n\n")]
    return [(n, s, int(p), int(d)) for n, s, p, d in re.findall(r"X\(\s*(\w+),\s*(\w+),\s*(\d+)u,\s*(\d+)u\s*\)", body)]


class Table(unittest.TestCase):
    def test_traffic_py_agrees_with_comms_h(self):
        self.assertEqual(comms_h_table(), [(n, s, p, d) for n, s, p, d, _ in traffic.TRAFFIC])

    def test_budgets_and_window_agree_with_comms_h(self):
        with open(os.path.join(ROOT, "app", "Comms.h"), encoding="utf-8") as f:
            text = f.read()
        val = lambda name: int(re.search(r"#define %s\s+(\d+)u" % name, text).group(1))
        self.assertEqual(val("COMMS_WINDOW_MS"), traffic.WINDOW_MS)
        self.assertEqual(val("COMMS_BUS_BUDGET_PCT_X100"), round(traffic.BUS_BUDGET_PCT * 100))
        self.assertEqual(val("COMMS_SPI_ISR_BUDGET_PCT_X100"), round(traffic.SPI_ISR_BUDGET_PCT * 100))

    def test_every_traffic_sequence_gets_an_end_notification_in_the_application_configuration(self):
        self.assertEqual(list(refcfg.COMMS_SEQUENCES), [s for _, s, _, _, _ in traffic.TRAFFIC])
        text = refcfg.app_arxml(load_set(default_set("aurix")))
        for seq in refcfg.COMMS_SEQUENCES:
            self.assertIn("<VALUE>Comms_End_%s</VALUE>" % seq, text)
        with open(os.path.join(ROOT, "config", "aurix", "Mcal.arxml"), encoding="utf-8") as f:   # and the shipped one
            shipped = f.read()
        for seq in refcfg.COMMS_SEQUENCES:
            self.assertIn("<VALUE>Comms_End_%s</VALUE>" % seq, shipped)


if __name__ == "__main__":
    unittest.main()
