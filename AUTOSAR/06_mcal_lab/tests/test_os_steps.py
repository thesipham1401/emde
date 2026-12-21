#!/usr/bin/env python3
"""test_os_steps.py - integration lab (I1): steps 19 and 20 on built and run OS applications. The reference passes both; a Diag task
above Ctrl, or a non-preemptive Diag task, fails step 20 on Ctrl's deadline; a configuration without the Spi driver's OsIsr fails
step 19 on the dropped interrupt. Each case builds the application on its own configuration (tools/oscfg.py spec) in build/aurix/
os_try/<case>, so this file is not in build.py's PY_TESTS (steps 19 and 20 of `build.py test --ref` run the reference already):
    python -m unittest discover -s tests -p "test_os_steps.py"
"""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build  # noqa: E402
import oscfg  # noqa: E402
import refcfg  # noqa: E402
import timing  # noqa: E402
from variants import default_set, load_set  # noqa: E402

VSET = default_set("aurix")


def judge(case, change=None):
    """(step 19 problems, step 20 problems) of the reference OS application on the reference Os module changed by change."""
    spec = oscfg.reference_spec()
    if change:
        change(spec)
    out = os.path.join(ROOT, "build", "aurix", "os_try", case)
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "Mcal.arxml")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(refcfg.os_app_arxml(load_set(VSET), spec))
    exe = build.build_os_app(True, VSET, outdir=out, arxml=path, quiet=True)
    lines, why = build.run_os_app(exe, timing.RUN_MS)
    if lines is None:
        raise AssertionError(why)
    res = timing.analyze(lines, timing.RUN_MS)
    return timing.problems(res, 19), timing.problems(res, 20)


class Steps(unittest.TestCase):
    def test_reference_passes(self):
        self.assertEqual(judge("reference"), ([], []))

    def test_diag_above_ctrl_misses_ctrl_deadline(self):
        p19, p20 = judge("diag_high", lambda s: s["tasks"][2].update(OsTaskPriority=40))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_non_preemptive_diag_misses_ctrl_deadline(self):
        p19, p20 = judge("diag_non", lambda s: s["tasks"][2].update(OsTaskSchedule="NON"))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_missing_osisr_fails_step_19(self):
        p19, _ = judge("no_isr", lambda s: s.update(isrs=[]))
        self.assertTrue(any("DMA_CH5 (priority 10) has no OsIsr" in x for x in p19), p19)


if __name__ == "__main__":
    unittest.main()
