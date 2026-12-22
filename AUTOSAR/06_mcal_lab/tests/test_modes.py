#!/usr/bin/env python3
"""test_modes.py - integration lab (I6): tools/modes.py (§7 Modes of the Requirements page, step 24's script and report) judges runs
right, on synthetic events (no build: the build-based cases are in test_os_steps.py), and its values agree with the code. Run:
    python tests/test_modes.py
"""
import json
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import modes  # noqa: E402
import oscfg  # noqa: E402

MS = 1000000


def ev(t_ms, **kw):
    return json.dumps(dict(kw, t=int(t_ms * MS)))


def kl15(t, on):
    return ev(t, type="switch", pin=modes.KL15_PIN, closed=on)


def boot(t, n):
    return [ev(t, type="boot", n=n), ev(t + 0.5, type="bswmMeta", configured=1, mainPeriodMs=10, ports=[], rules=3),
            ev(t + 2.5, type="bswm", ev="main")]


def sleep(t):
    return [ev(t, type="ecumDown", caller=0, target="OFF"), ev(t, type="osDown"), ev(t + 0.06, type="power", state="off", text="x")]


def wake(t):
    return [ev(t, type="partner", dom1=5000, rec=5000, dom2=5000), ev(t + 0.01, type="power", state="on", text="x")]


def reference():
    """The reference's run of the script: the times build.py modes --ref shows."""
    return (boot(0, 1)[1:] + [kl15(200, False), kl15(400, True), kl15(600, False)] + sleep(1132.43) + wake(1400) + boot(1402.01, 2)
            + sleep(1914.44) + [kl15(2100, True)] + wake(2150) + boot(2152.01, 3) + [ev(2500, type="end")])


def judge(lines):
    return modes.problems(modes.analyze(lines))


class Requirements(unittest.TestCase):
    def test_post_run_agrees_with_the_reference_bswm(self):
        start = [a for a in oscfg.reference_spec()["bswm"]["actions"] if a["name"] == "A_StartPostRun"][0]
        self.assertEqual(start["start"] * 1000, modes.POST_RUN_MS)

    def test_debounce_agrees_with_modes_c(self):
        with open(os.path.join(ROOT, "app", "os", "Modes.c"), encoding="utf-8") as f:
            n = int(re.search(r"#define KL15_DEBOUNCE_SAMPLES\s+(\d+)u", f.read()).group(1))
        self.assertEqual((n - 1) * 10, modes.KL15_DEBOUNCE_MS)   # the first sample counts
        self.assertLess(modes.KL15_DEBOUNCE_MS + 10 + 10, modes.SLEEP_MARGIN_MS)   # debounce, Comms stopping, a period of slack

    def test_script_args(self):
        a = modes.script_args()
        self.assertEqual(a[:3], ["--at", "200", modes.SCRIPT[0][1]])
        self.assertTrue(all(len(c) < 160 for _m, c, _w in modes.SCRIPT))   # vmcu's --at limit
        self.assertLessEqual(len(modes.SCRIPT), 32)


class Judge(unittest.TestCase):
    def test_reference_passes(self):
        res = modes.analyze(reference())
        self.assertEqual(modes.problems(res), [])
        self.assertEqual([round((e["end"] - e["start"]) / MS, 1) for e in res["episodes"]], [200.0, 532.5, 512.5])
        self.assertEqual([e["cause"] for e in res["episodes"]], ["on", "off", "off"])

    def test_report(self):
        lines = modes.report(modes.analyze(reference()))
        self.assertIn("  modes against §7: PASS", lines)
        self.assertIn("       600.0 ms   asleep at 1132.5 ms          532.5  PASS", lines)

    def test_never_sleeps(self):
        lines = boot(0, 1)[1:] + [kl15(600, False), ev(2500, type="end")]
        p = judge(lines)
        self.assertTrue(any("KL15 off at 600.0 ms: the ECU was still awake at 1160.0 ms" in x for x in p), p)

    def test_sleeps_before_the_post_run(self):
        p = judge(boot(0, 1)[1:] + [kl15(600, False)] + sleep(622.4) + [ev(1000, type="end")])
        self.assertTrue(any("the ECU slept at 622.5 ms, 22 ms later; §7 keeps it running for the 500 ms post-run" in x for x in p), p)

    def test_sleeps_late(self):
        p = judge(boot(0, 1)[1:] + [kl15(600, False)] + sleep(1300) + [ev(1500, type="end")])
        self.assertTrue(any("slept at 1300.1 ms, 700 ms later; §7: within 560 ms" in x for x in p), p)

    def test_sleeps_with_kl15_on(self):
        p = judge(boot(0, 1)[1:] + sleep(300) + [ev(1000, type="end")])
        self.assertTrue(any("the ECU slept at 300.1 ms with KL15 on" in x for x in p), p)

    def test_zombie_go_down(self):
        warn = ev(1132.5, type="warn", text="EcuM: the TCAN2451 did not go to Sleep (BoardUp_Sleep E_NOT_OK)")
        det = ev(1132.5, type="det", api="Spi_SyncTransmit", error="SPI_E_SEQ_IN_PROCESS")
        lines = boot(0, 1)[1:] + [kl15(600, False), ev(1132.4, type="ecumDown", caller=0, target="OFF"), det, warn, ev(2000, type="end")]
        p = judge(lines)
        self.assertTrue(any("EcuM_GoDownHaltPoll at 1132.4 ms: the ECU did not power off" in x for x in p), p)
        self.assertTrue(any("EcuM_GoDownHaltPoll ran at 1132.4 ms but VCC1 stayed on" in x for x in p), p)
        self.assertTrue(any("Det error at 1132.500 ms: Spi_SyncTransmit SPI_E_SEQ_IN_PROCESS" in x for x in p), p)

    def test_boot_with_kl15_off_counts_from_the_boot(self):
        lines = (boot(0, 1)[1:] + [kl15(100, False)] + sleep(632) + wake(700) + boot(702, 2) + sleep(1214) + [ev(1500, type="end")])
        res = modes.analyze(lines)
        self.assertEqual(modes.problems(res), [])
        self.assertEqual(res["episodes"][1]["start"], 702 * MS)

    def test_main_function_missing(self):
        lines = [ev(0.5, type="bswmMeta", configured=1, mainPeriodMs=10, ports=[], rules=3), kl15(600, False), ev(2500, type="end")]
        p = judge(lines)
        self.assertTrue(any("BswM_MainFunction never ran" in x for x in p), p)

    def test_unconfigured_bswm(self):
        lines = [ev(0.5, type="bswmMeta", configured=0, mainPeriodMs=10, ports=[], rules=0), ev(2500, type="end")]
        self.assertTrue(any("BswM has no configuration" in x for x in judge(lines)))

    def test_no_bswm(self):
        self.assertTrue(any("BswM never started" in x for x in judge([ev(2500, type="end")])))

    def test_wake_up_that_does_not_boot(self):
        lines = boot(0, 1)[1:] + [kl15(600, False)] + sleep(1132) + wake(1400) + [ev(1600, type="end")]
        self.assertTrue(any("the CAN wake-up at 1400.0 ms did not boot the ECU within 10 ms" in x for x in judge(lines)))


if __name__ == "__main__":
    unittest.main()
