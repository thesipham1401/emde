#!/usr/bin/env python3
"""test_scenarios.py - M4: the scenario files and tools/scenario.py without building anything: the format of every scenario, that
each fault still finds its target in the reference configuration, drivers and application, the symptom matcher, the answer check and
the hint / answer / give-up flow; I5: the scenarios of the application on the OS (15..21; 22..24 the start-up, I4; 25..27 the modes, I6). The builds and runs are in
test_scenario_runs.py."""
import io
import json
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import refcfg  # noqa: E402
import scenario as S  # noqa: E402
from variants import load_set  # noqa: E402


class Files(unittest.TestCase):
    def test_every_scenario_is_valid_and_numbered_by_its_file(self):
        fs = S.files()
        self.assertEqual(len(fs), 27)
        ids = [S.load_file(f)["id"] for f in fs]
        self.assertEqual(ids, list(range(1, 28)))
        self.assertEqual([S.load_file(f)["id"] for f in fs if S.load_file(f).get("os")], list(range(15, 28)))
        self.assertEqual([S.load_file(f)["id"] for f in fs if S.load_file(f).get("modes")], [25, 26, 27])
        for f in fs:
            self.assertEqual(int(os.path.basename(f)[:2]), S.load_file(f)["id"])

    def test_every_fault_finds_its_target(self):
        for f in S.files():
            s = S.load_file(f)
            text = S.base_arxml(s)
            for fault in s["faults"]:
                with self.subTest(scenario=s["id"], fault=fault):
                    if fault["kind"] == "arxml":
                        S.edit_arxml(text, fault["container"], fault["param"], fault["value"])   # raises when not exactly one
                    elif fault["kind"] in ("driver", "app"):
                        base = os.path.join(ROOT, "mcal", "reference") if fault["kind"] == "driver" else os.path.join(ROOT, "app")
                        with open(os.path.join(base, fault["file"]), encoding="utf-8") as fh:
                            self.assertEqual(fh.read().count(fault["find"]), 1)
                    else:
                        self.assertEqual(fault["key"], "tcanWatchdogJumper")

    def test_the_symptom_never_names_the_fault(self):
        for f in S.files():
            s = S.load_file(f)
            for fault in s["faults"]:
                for word in (fault.get("param"), fault.get("file")):
                    if word:
                        self.assertNotIn(word, s["symptom"], "scenario %d gives the answer away" % s["id"])

    def test_the_os_key_is_optional_and_known(self):
        good = S.load_file(S.files()[0])
        self.assertEqual(S.validate(dict(good, os=True)), [])
        self.assertIn("unknown key oss", S.validate(dict(good, oss=True)))

    def test_greater_than_matches_numbers_only(self):
        self.assertTrue(S.field_ok({"hold": 80000}, "hold", {"gt": 20000}))
        self.assertFalse(S.field_ok({"hold": 8000}, "hold", {"gt": 20000}))
        self.assertFalse(S.field_ok({"hold": "80000"}, "hold", {"gt": 20000}))

    def test_validate_reports_format_problems(self):
        good = S.load_file(S.files()[0])
        self.assertEqual(S.validate(good), [])
        bad = dict(good, hints=["one"], faults=[{"kind": "magic"}], variant="spc58-1")
        p = S.validate(bad)
        self.assertTrue(any("three hints" in x for x in p) and any("magic" in x for x in p) and any("AURIX" in x for x in p), p)
        self.assertIn("missing expect", S.validate({k: v for k, v in good.items() if k != "expect"}))


class Arxml(unittest.TestCase):
    def setUp(self):
        self.text = refcfg.app_arxml(load_set("aurix-1"))

    def test_sets_a_parameter_of_the_named_container_only(self):
        t = S.edit_arxml(self.text, "L9966C", "SpiBaudrate", "1.0E5")
        self.assertIn("1.0E5", t)
        self.assertEqual(t.count("1.0E5"), 1)   # not L9966Pair's, not the driver's

    def test_removes_a_parameter_with_none(self):
        t = S.edit_arxml(self.text, "PairSeq", "SpiSeqEndNotification", None)
        self.assertNotIn("Comms_End_PairSeq", t)
        self.assertIn("Comms_End_CSeq", t)

    def test_unknown_container_or_parameter_is_an_error(self):
        with self.assertRaises(S.ScenarioError):
            S.edit_arxml(self.text, "NoSuch", "SpiBaudrate", "1")
        with self.assertRaises(S.ScenarioError):
            S.edit_arxml(self.text, "Tcan", "SpiNoSuch", "1")


class Matcher(unittest.TestCase):
    EV = [{"type": "warn", "t": 1, "text": "Comms: BoardUp_Init failed (x)"},
          {"type": "spi", "t": 2, "cs": 0, "viol": 6, "miso": 0x1080},
          {"type": "job", "t": 3, "item": "a", "result": "ok", "latencyNs": 2000, "deadlineNs": 1000},
          {"type": "job", "t": 4, "item": "a", "result": "ok", "latencyNs": 10, "deadlineNs": 1000}]

    def test_where_regex_mask_and_late(self):
        m = lambda e: S.matches(e, self.EV)   # noqa: E731
        self.assertTrue(m({"type": "warn", "where": {"text": "~BoardUp_Init failed"}}))
        self.assertTrue(m({"type": "spi", "where": {"viol": {"and": 4}, "miso": {"and": 0x1000}}}))
        self.assertFalse(m({"type": "spi", "where": {"viol": {"and": 16}}}))
        self.assertTrue(m({"type": "job", "where": {"item": "a", "late": True}}))
        self.assertFalse(m({"type": "job", "where": {"item": "a", "late": True}, "min": 2}))
        self.assertTrue(m({"type": "spi", "where": {"cs": 2}, "absent": True}))
        self.assertFalse(m({"type": "spi", "where": {"cs": 0}, "absent": True}))

    def test_symptom_problems_name_what_is_missing(self):
        s = {"expect": [{"type": "dma", "where": {"kind": "error"}}, {"type": "warn"}]}
        self.assertEqual(S.symptom_problems(s, self.EV), ["dma event with kind error (at least 1)"])


class Flow(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.p = mock.patch.object(S, "PROGRESS", os.path.join(self.tmp.name, "progress.json"))
        self.p.start()

    def tearDown(self):
        self.p.stop()
        self.tmp.cleanup()

    def cli(self, *argv):
        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = S.main(list(argv))
        return rc, buf.getvalue()

    def test_answers_ignore_case_and_punctuation(self):
        s = S.load(1)
        for t in ("Tcan.SpiBaudrate", "tcan spibaudrate", "SPIBAUDRATE", "spi_baudrate"):
            self.assertTrue(S.accepts(s, t), t)
        for t in ("", "SpiDataShiftEdge", "Tcan"):
            self.assertFalse(S.accepts(s, t), t)

    def test_hints_one_at_a_time_then_answer_then_list(self):
        rc, out = self.cli("3", "--hint")
        self.assertEqual(rc, 0)
        self.assertIn("Hint 1:", out)
        self.assertNotIn("Hint 2:", out)
        _, out = self.cli("3", "--hint")
        self.assertIn("Hint 2:", out)
        self.cli("3", "--hint")
        _, out = self.cli("3", "--hint")
        self.assertIn("no more hints", out)
        rc, out = self.cli("3", "--answer", "SpiBaudrate")
        self.assertEqual(rc, 1)
        self.assertNotIn("Correct", out)
        rc, out = self.cli("3", "--answer", "lead time")
        self.assertEqual(rc, 0)
        self.assertIn("Correct", out)
        self.assertIn("tlead 180 ns", out)   # the explanation
        _, out = self.cli("--list")
        self.assertRegex(out, r" 3  .*solved")
        with open(S.PROGRESS, encoding="utf-8") as f:
            self.assertEqual(json.load(f)["3"], {"hints": 3, "solved": True, "gaveUp": False})

    def test_give_up_shows_the_answer_and_marks_it(self):
        rc, out = self.cli("12", "--give-up")
        self.assertEqual(rc, 0)
        self.assertIn("Answer: dma_addr", out)
        _, out = self.cli("--list")
        self.assertRegex(out, r"12  .*gave up")

    def test_unknown_scenario(self):
        rc, out = self.cli("42", "--hint")
        self.assertEqual(rc, 2)
        self.assertIn("no scenario 42", out)


if __name__ == "__main__":
    unittest.main()
