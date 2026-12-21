#!/usr/bin/env python3
"""test_timing.py - integration lab (I1): tools/timing.py (§5 Timing of the Requirements page, the report, steps 19 and 20) agrees with
app/os/Runnables.h, and judges runs right, on synthetic events (no build: the build-based cases are in test_os_steps.py). Run:
    python tests/test_timing.py
"""
import json
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import timing  # noqa: E402

MS = 1000000


def runnables_h():
    with open(os.path.join(ROOT, "app", "os", "Runnables.h"), encoding="utf-8") as f:
        return f.read()


def run(stats_runs=None, tasks=None, load_max=4850, oserrs=(), t_end=1000 * MS):
    """The event lines of a synthetic 1000 ms run of the reference tasks and runnables."""
    meta = {"type": "osMeta", "t": 0, "tickNs": MS, "windowNs": 10 * MS,
            "tasks": [{"name": "Task_5ms", "prio": 30, "sched": "FULL", "act": 1}, {"name": "Task_10ms", "prio": 20, "sched": "FULL", "act": 1},
                      {"name": "Task_100ms", "prio": 10, "sched": "FULL", "act": 1}],
            "isrs": [{"name": "Os_SystemTimer", "source": "STM1_SR0", "prio": 50}],
            "runnables": [{"name": n, "periodUs": p, "deadlineUs": d} for n, p, d, _, _ in timing.RUNNABLES]}
    runs = stats_runs or [{"runs": 200, "miss": 0, "respMax": 400000}, {"runs": 100, "miss": 0, "respMax": 100},
                          {"runs": 100, "miss": 0, "respMax": 50000}, {"runs": 10, "miss": 0, "respMax": 4400000}]
    tasks = tasks or [{"act": 200, "lost": 0, "pre": 0, "jobs": 200, "execMax": 400000, "respMax": 400000, "exec": 80 * MS},
                      {"act": 100, "lost": 0, "pre": 0, "jobs": 100, "execMax": 50000, "respMax": 50000, "exec": 5 * MS},
                      {"act": 10, "lost": 0, "pre": 10, "jobs": 10, "execMax": 4 * MS, "respMax": 4400000, "exec": 40 * MS}]
    stats = {"type": "osStats", "t": t_end, "final": 1, "tasks": tasks, "isrs": [{"n": 999, "execMax": 50, "exec": 50000}],
             "runs": runs, "load": {"windows": 100, "max": load_max, "avg": 1250}, "errors": len(oserrs)}
    return [json.dumps(meta)] + [json.dumps(e) for e in oserrs] + [json.dumps(stats)]


class Table(unittest.TestCase):
    def test_timing_py_agrees_with_runnables_h(self):
        rows = re.findall(r"X\((\w+),\s*(\d+)u,\s*(\d+)u,\s*(\d+)u\)", runnables_h())
        self.assertEqual([(n, int(p), int(d), int(c)) for n, p, d, c in rows], [(n, p, d, c) for n, p, d, c, _ in timing.RUNNABLES])

    def test_load_budget_agrees_with_runnables_h(self):
        m = re.search(r"#define OS_APP_LOAD_BUDGET_PCT_X100 (\d+)u", runnables_h())
        self.assertEqual(int(m.group(1)), round(timing.LOAD_BUDGET_PCT * 100))


class Judge(unittest.TestCase):
    def test_a_good_run_passes_both_steps(self):
        res = timing.analyze(run(), 1000)
        self.assertEqual(timing.problems(res, 19), [])
        self.assertEqual(timing.problems(res, 20), [])
        text = "\n".join(timing.report(res))
        self.assertIn("RE_Diag_100ms", text)
        self.assertIn("max 48.5 %", text)
        self.assertNotIn("FAIL", text)

    def test_a_runnable_that_never_ran_fails_step_19(self):
        runs = [{"runs": 200, "miss": 0, "respMax": 1}, {"runs": 0, "miss": 0, "respMax": 0}, {"runs": 100, "miss": 0, "respMax": 1},
                {"runs": 10, "miss": 0, "respMax": 1}]
        p = timing.problems(timing.analyze(run(stats_runs=runs), 1000), 19)
        self.assertTrue(any("RE_Comms_10ms never ran" in x for x in p), p)

    def test_a_runnable_that_runs_too_often_fails_step_19(self):
        runs = [{"runs": 200, "miss": 0, "respMax": 1}, {"runs": 100, "miss": 0, "respMax": 1}, {"runs": 100, "miss": 0, "respMax": 1},
                {"runs": 100, "miss": 0, "respMax": 1}]
        p = timing.problems(timing.analyze(run(stats_runs=runs), 1000), 19)
        self.assertTrue(any("RE_Diag_100ms ran 100 times" in x for x in p), p)

    def test_an_os_error_fails_step_19(self):
        err = {"type": "oserr", "t": 2 * MS, "service": "interrupt", "error": "E_OS_ID", "text": "interrupt DMA_CH5 (priority 10) has no OsIsr"}
        p = timing.problems(timing.analyze(run(oserrs=[err]), 1000), 19)
        self.assertTrue(any("no OsIsr" in x for x in p), p)

    def test_a_missed_deadline_fails_step_20(self):
        runs = [{"runs": 200, "miss": 10, "respMax": 1400000}, {"runs": 100, "miss": 0, "respMax": 1}, {"runs": 100, "miss": 0, "respMax": 1},
                {"runs": 10, "miss": 0, "respMax": 1}]
        res = timing.analyze(run(stats_runs=runs), 1000)
        self.assertEqual(timing.problems(res, 19), [])
        p = timing.problems(res, 20)
        self.assertTrue(any("RE_Ctrl_5ms missed its deadline 10 time(s): response up to 1.400 ms" in x for x in p), p)
        self.assertIn("FAIL", "\n".join(timing.report(res)))

    def test_a_lost_activation_fails_step_20(self):
        tasks = [{"act": 200, "lost": 3, "pre": 0, "jobs": 197, "execMax": 1, "respMax": 1, "exec": 1},
                 {"act": 100, "lost": 0, "pre": 0, "jobs": 100, "execMax": 1, "respMax": 1, "exec": 1},
                 {"act": 10, "lost": 0, "pre": 0, "jobs": 10, "execMax": 1, "respMax": 1, "exec": 1}]
        p = timing.problems(timing.analyze(run(tasks=tasks), 1000), 20)
        self.assertTrue(any("Task_5ms lost 3 activation(s)" in x for x in p), p)

    def test_a_load_over_the_budget_fails_step_20(self):
        p = timing.problems(timing.analyze(run(load_max=7210), 1000), 20)
        self.assertTrue(any("CPU load reached 72.1 %" in x for x in p), p)

    def test_no_os_start_is_reported(self):
        self.assertIn("never started", timing.problems(timing.analyze([], 1000), 19)[0])

    def test_a_reboot_starts_the_statistics_again(self):
        lines = run(load_max=9000) + run()   # the second StartOS (after a reset) is what counts
        self.assertEqual(timing.problems(timing.analyze(lines, 1000), 20), [])


if __name__ == "__main__":
    unittest.main()
