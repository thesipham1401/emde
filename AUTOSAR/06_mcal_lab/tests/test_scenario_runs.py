#!/usr/bin/env python3
"""test_scenario_runs.py - M4: every scenario builds, runs and shows its symptom; the reference build without faults shows none of
them; the checker gives each scenario the verdict its hints rely on. Builds 14 scenarios (a few minutes), so it is not in build.py's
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

# the checker's error findings (rule names) per scenario; None: the checker is clean, the fault shows only when the program runs
CHECKER = {1: ["Timing"], 2: ["Timing"], 3: ["Timing"], 4: ["Frame"], 5: ["Pins"], 6: ["Timing"], 7: ["Timing"], 8: ["Wiring"],
           9: None, 10: None, 11: ["Frame", "Sources", "Frame", "Sources", "Frame", "Sources"], 12: None, 13: ["Interrupts"], 14: None}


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
        for v in sorted({S.load_file(f)["variant"] for f in S.files()}):   # the reference app without faults, per board
            s = {"id": 99, "variant": v, "faults": [], "runMs": 2000}
            out, exe = S.build_scenario(s)
            cls.clean[v] = S.run(s, out, exe)

    def test_each_scenario_shows_its_symptom_and_the_checker_verdict(self):
        for f in S.files():
            s = S.load_file(f)
            with self.subTest(scenario=s["id"]):
                out, exe = S.build_scenario(s)
                events = S.run(s, out, exe)
                self.assertEqual(S.symptom_problems(s, events), [])
                self.assertIsNone(S.snapshot(s, out))
                self.assertEqual(checker_rules(s, out), CHECKER[s["id"]] or [])

    def test_the_reference_build_shows_no_scenario_symptom(self):
        for f in S.files():
            s = S.load_file(f)
            with self.subTest(scenario=s["id"]):
                self.assertTrue(S.symptom_problems(s, self.clean[s["variant"]]), "the reference build already shows the symptom")
                self.assertEqual(build.comms_problems(*build.comms_events("\n".join(map(__import__("json").dumps, self.clean[s["variant"]])))), [])


if __name__ == "__main__":
    unittest.main()
