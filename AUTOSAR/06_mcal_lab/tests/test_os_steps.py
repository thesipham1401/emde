#!/usr/bin/env python3
"""test_os_steps.py - integration lab (I1, I2): steps 19 to 21 on built and run OS applications. The reference passes all three; a
Diag task above Ctrl, or a non-preemptive Diag task, fails step 20 on Ctrl's deadline; a configuration without the Spi driver's
OsIsr fails step 19 on the dropped interrupt. I2: without exclusive areas both shared data are races (step 21); an interrupt lock
around DiagData's 80 us write breaks the 20 us budget; a resource for Sample must also be referenced by the Gpt ISR (else the ISR's
GetResource is refused and the access stays unprotected); with that reference it is a correct alternative. Each case builds the application on its own configuration (tools/oscfg.py spec) in build/aurix/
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
    """(step 19, step 20, step 21 problems) of the reference OS application on the reference Os module changed by change."""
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
    return timing.problems(res, 19), timing.problems(res, 20), timing.problems(res, 21)


class Steps(unittest.TestCase):
    def test_reference_passes(self):
        self.assertEqual(judge("reference"), ([], [], []))

    def test_diag_above_ctrl_misses_ctrl_deadline(self):
        p19, p20, _ = judge("diag_high", lambda s: s["tasks"][2].update(OsTaskPriority=40))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_non_preemptive_diag_misses_ctrl_deadline(self):
        p19, p20, _ = judge("diag_non", lambda s: s["tasks"][2].update(OsTaskSchedule="NON"))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_without_exclusive_areas_both_data_are_races(self):
        _, _, p21 = judge("no_eas", lambda s: s.pop("eas"))
        self.assertTrue(any(x.startswith("DiagData: ") and "unprotected" in x for x in p21), p21)
        self.assertTrue(any(x.startswith("Sample: ") and "unprotected" in x for x in p21), p21)
        self.assertTrue(any("RE_Diag_100ms" not in x and "Task_100ms writes DiagData while Task_5ms" in x for x in p21), p21)

    def test_non_preemptive_diag_needs_no_lock_for_diag_data(self):
        def change(s):
            s["tasks"][2]["OsTaskSchedule"] = "NON"
            s["eas"] = [e for e in s["eas"] if e["name"] != "EA_DiagData"]
        _, _, p21 = judge("diag_non_coop", change)
        self.assertEqual(p21, [])   # cooperative placement is right here; step 20 fails instead (Ctrl's deadline)

    def test_interrupt_lock_on_diag_data_breaks_the_budget(self):
        _, _, p21 = judge("diag_all_int", lambda s: s["eas"][0].update(mechanism="ALL_INTERRUPT_BLOCKING", resource=None))
        self.assertTrue(any(x.startswith("AllInterrupts was held up to 80.0 us") for x in p21), p21)

    def test_sample_resource_needs_the_isr_reference(self):
        def change(s, isr_ref):
            s["resources"].append({"name": "Res_Sample", "OsResourceProperty": "STANDARD"})
            s["tasks"][0]["resources"].append("Res_Sample")
            if isr_ref:
                s["isrs"][1]["resources"] = ["Res_Sample"]
            s["eas"][1] = {"name": "EA_Sample", "mechanism": "OS_RESOURCE", "resource": "Res_Sample"}
        p19, _, p21 = judge("sample_res_no_isr", lambda s: change(s, False))
        self.assertTrue(any("IsrGpt10ms does not reference Res_Sample" in x for x in p19), p19)
        self.assertTrue(any(x.startswith("Sample: ") for x in p21), p21)
        self.assertEqual(judge("sample_res", lambda s: change(s, True)), ([], [], []))

    def test_missing_osisr_fails_step_19(self):
        p19, _, _ = judge("no_isr", lambda s: s.update(isrs=[]))
        self.assertTrue(any("DMA_CH5 (priority 10) has no OsIsr" in x for x in p19), p19)


if __name__ == "__main__":
    unittest.main()
