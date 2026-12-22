#!/usr/bin/env python3
"""test_scenario_runs.py - M4: every scenario builds, runs and shows its symptom; the reference build without faults shows none of
them; the checker gives each scenario the verdict its hints rely on (I5: an OS scenario fails the integration step its fault breaks
instead; the checker and the snapshot are for the MCAL scenarios; I6: a modes scenario plays step 24's script and fails §7). Builds 27 scenarios (a few minutes), so it is not in build.py's
PY_TESTS:
    python -m unittest discover -s tests -p "test_scenario_runs.py"
"""
import os
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build  # noqa: E402
import scenario as S  # noqa: E402
import modes  # noqa: E402
import timing  # noqa: E402

# the checker's error findings (rule names) per scenario; None: the checker is clean, the fault shows only when the program runs
CHECKER = {1: ["Timing"], 2: ["Timing"], 3: ["Timing"], 4: ["Frame"], 5: ["Pins"], 6: ["Timing"], 7: ["Timing"], 8: ["Wiring"],
           9: None, 10: None, 11: ["Frame", "Sources", "Frame", "Sources", "Frame", "Sources"], 12: None, 13: ["Interrupts"], 14: None}
# I5: the integration step (19..23) each OS scenario's fault breaks (22..24: the start-up, I4)
OS_STEP = {15: 20, 16: 20, 17: 21, 18: 21, 19: 19, 20: 22, 21: 19, 22: 23, 23: 23, 24: 23, 25: 24, 26: 24, 27: 24}   # 24: §7 Modes, I6


def checker_rules(s, out):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "check_config.py"), "--variant", s["variant"],
                        "--arxml", os.path.join(out, "Mcal.arxml"), "--snapshot", os.path.join(out, "snapshot.json"),
                        "--image", os.path.join(out, "image", "config.elf")], cwd=ROOT, capture_output=True, encoding="utf-8")
    # "ERROR <subject>  <rule>  <what>": the subject may hold one space (L9966 A/B), fields are two spaces apart
    return [line.split("  ")[1].strip() for line in r.stdout.splitlines() if line.startswith("ERROR ")]


class Runs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.clean = {}
        kinds = sorted({(S.load_file(f)["variant"], bool(S.load_file(f).get("os")), bool(S.load_file(f).get("modes"))) for f in S.files()})
        for v, os_, modes_ in kinds:   # per board, app or OS, with step 24's script or not
            s = {"id": 98 if os_ else 99, "variant": v, "faults": [], "runMs": 2500 if modes_ else 2000, "os": os_, "modes": modes_}
            out, exe = S.build_scenario(s)
            cls.clean[(v, os_, modes_)] = S.run(s, out, exe)
        res = modes.analyze([__import__("json").dumps(e) for e in cls.clean[("aurix-1", True, True)]], modes.RUN_MS)
        assert modes.problems(res) == [], modes.problems(res)   # the reference passes §7 with the script

    def test_each_scenario_shows_its_symptom_and_the_checker_verdict(self):
        for f in S.files():
            s = S.load_file(f)
            with self.subTest(scenario=s["id"]):
                out, exe = S.build_scenario(s)
                events = S.run(s, out, exe)
                self.assertEqual(S.symptom_problems(s, events), [])
                if s.get("modes"):
                    res = modes.analyze([__import__("json").dumps(e) for e in events], s["runMs"])
                    self.assertTrue(modes.problems(res), "step 24 passes")
                    continue
                if s.get("os"):
                    res = timing.analyze([__import__("json").dumps(e) for e in events], s["runMs"])
                    self.assertTrue(timing.problems(res, OS_STEP[s["id"]]), "step %d passes" % OS_STEP[s["id"]])
                    continue
                self.assertIsNone(S.snapshot(s, out))
                self.assertEqual(checker_rules(s, out), CHECKER[s["id"]] or [])

    def test_the_reference_build_shows_no_scenario_symptom(self):
        for f in S.files():
            s = S.load_file(f)
            with self.subTest(scenario=s["id"]):
                clean = self.clean[(s["variant"], bool(s.get("os")), bool(s.get("modes")))]
                self.assertTrue(S.symptom_problems(s, clean), "the reference build already shows the symptom")
                self.assertEqual(build.comms_problems(*build.comms_events("\n".join(map(__import__("json").dumps, clean)))), [])


if __name__ == "__main__":
    unittest.main()
