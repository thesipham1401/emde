#!/usr/bin/env python3
"""test_detlog_run.py - the DET log end to end: the reference application with faults, its memory dump, tools/detlog.py. Builds two
programs, so it is not part of build.py test. Run:
    python tests/test_detlog_run.py
"""
import glob
import json
import os
import subprocess
import sys
import unittest
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build  # noqa: E402
import detlog  # noqa: E402
import modes  # noqa: E402
import scenario  # noqa: E402

OUT = os.path.join(ROOT, "build", "detlog")


def load(number):
    with open(glob.glob(os.path.join(ROOT, "scenarios", "%02d_*.json" % number))[0], encoding="utf-8") as f:
        return json.load(f)


def run(exe, ms, name, extra=()):
    """The events of the run, and its decoded log."""
    dump = os.path.join(OUT, name + ".bin")
    if os.path.exists(dump):
        os.remove(dump)
    r = subprocess.run([exe, "--events", "--max-ms", str(ms), "--detlog", dump] + list(extra), capture_output=True, encoding="utf-8",
                       errors="replace", timeout=60)
    assert r.returncode == 0, r.stderr
    with open(dump, "rb") as f:
        logs = list(detlog.find(f.read()))
    assert len(logs) == 1
    return [json.loads(line) for line in r.stdout.splitlines() if line.startswith("{")], detlog.decode(*logs[0][1:])


def reset_app():
    """Scenario 7 (the watchdog resets the ECU again and again), and the application reads a DIO channel that does not exist in every
    10 ms call: the same DET error again and again, with resets in between."""
    s = load(7)
    s["faults"] = s["faults"] + [{"kind": "app", "file": "DoorLock.c",
                                  "find": "level = Dio_ReadChannel(DioConf_DioChannel_DoorSwitch);",
                                  "replace": "(void)Dio_ReadChannel(999u); level = Dio_ReadChannel(DioConf_DioChannel_DoorSwitch);"}]
    scenario.OUT_DIR = OUT
    return scenario.build_scenario(s)[1]


class DetLogRun(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with ThreadPoolExecutor(2) as pool:
            a = pool.submit(reset_app)
            b = pool.submit(build.build_os_app, True, "aurix-1", outdir=os.path.join(OUT, "os"), quiet=True)
            cls.reset_exe, cls.os_exe = a.result(), b.result()

    def test_errors_before_a_reset_are_still_there(self):
        events, log = run(self.reset_exe, 2000, "reset")
        boots = 1 + sum(e["type"] == "boot" for e in events)
        self.assertGreaterEqual(boots, 3)
        self.assertEqual(log["boot"], boots)
        self.assertEqual([b["reason"] for b in log["boots"]], [0x10000] + [1] * (boots - 1))   # PORST, then ESR0
        # the log has every report of the event stream, counted per boot
        names = detlog.load_names([os.path.join(ROOT, "tools", "detlog_names.csv")])
        seen, boot = {}, 1
        for e in events:
            if e["type"] == "boot":
                boot = e["n"]
            elif e["type"] == "det":
                key = (boot, e["moduleId"], e["api"], e["error"])
                seen[key] = seen.get(key, 0) + 1
        self.assertTrue(any(k[0] < boots for k in seen), "no DET error before a reset: the test shows nothing")
        self.assertEqual(log["overwritten"], 0)
        self.assertEqual({(x["boot"], x["module"], names["api", x["module"], x["api"]], names["error", x["module"], x["error"]]): x["count"]
                          for x in log["errors"]}, seen)
        print("\n" + "\n".join(detlog.report(log, names)))

    def test_a_power_off_empties_the_log(self):
        events, log = run(self.os_exe, modes.RUN_MS, "power", modes.script_args())
        self.assertTrue([e for e in events if e["type"] == "power" and e["state"] == "off"])
        self.assertEqual([(b["boot"], b["reason"]) for b in log["boots"]], [(1, 0x10000)])
        self.assertEqual(log["errors"], [])


if __name__ == "__main__":
    unittest.main()
