#!/usr/bin/env python3
"""test_timing.py - integration lab (I1–I4): tools/timing.py (§5 Timing and §6 Start-up of the Requirements page, the report, steps 19 to
23) agrees with app/os/Runnables.h and the generator's EcuM catalog, and judges runs right, on synthetic events (no build: the build-based cases are in test_os_steps.py). Run:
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


LOCKS = [{"name": "Res_DiagData", "kind": "res", "mask": 0}, {"name": "RES_SCHEDULER", "kind": "res", "mask": 0},
         {"name": "AllInterrupts", "kind": "int", "mask": 0}, {"name": "OSInterrupts", "kind": "int", "mask": 0}]


STACK_NAMES = ["Task_5ms", "Task_10ms", "Task_100ms", "Interrupt stack"]


def run(stats_runs=None, tasks=None, load_max=4850, oserrs=(), t_end=1000 * MS, locks=None, data=None, races=(), dma_cat=1,
        sizes=(424, 504, 680, 304), peaks=(336, 400, 544, 112)):
    """The event lines of a synthetic 1000 ms run of the reference tasks and runnables."""
    meta = {"type": "osMeta", "t": 0, "tickNs": MS, "windowNs": 10 * MS,
            "tasks": [{"name": "Task_5ms", "prio": 30, "sched": "FULL", "act": 1}, {"name": "Task_10ms", "prio": 20, "sched": "FULL", "act": 1},
                      {"name": "Task_100ms", "prio": 10, "sched": "FULL", "act": 1}],
            "isrs": [{"name": "Os_SystemTimer", "source": "STM1_SR0", "prio": 50, "cat": 2},
                     {"name": "IsrSpiDmaRx", "source": "DMA_CH5", "prio": 60, "cat": dma_cat},
                     {"name": "IsrGpt10ms", "source": "STM0_SR0", "prio": 0, "cat": 2}],
            "stacks": [{"name": n, "size": z} for n, z in zip(STACK_NAMES, sizes)],
            "runnables": [{"name": n, "periodUs": p, "deadlineUs": d} for n, p, d, _, _ in timing.RUNNABLES],
            "locks": LOCKS, "data": [d[0] for d in timing.SHARED_DATA]}
    runs = stats_runs or [{"runs": 200, "miss": 0, "respMax": 400000}, {"runs": 100, "miss": 0, "respMax": 100},
                          {"runs": 100, "miss": 0, "respMax": 50000}, {"runs": 10, "miss": 0, "respMax": 4400000}]
    tasks = tasks or [{"act": 200, "lost": 0, "pre": 0, "jobs": 200, "execMax": 400000, "respMax": 400000, "exec": 80 * MS},
                      {"act": 100, "lost": 0, "pre": 0, "jobs": 100, "execMax": 50000, "respMax": 50000, "exec": 5 * MS},
                      {"act": 10, "lost": 0, "pre": 10, "jobs": 10, "execMax": 4 * MS, "respMax": 4400000, "exec": 40 * MS}]
    stats = {"type": "osStats", "t": t_end, "final": 1, "tasks": tasks,
             "isrs": [{"n": 999, "execMax": 40, "exec": 40000, "stack": 64}, {"n": 310, "execMax": 160, "exec": 50000, "stack": 64},
                      {"n": 99, "execMax": 8020, "exec": 800000, "stack": 112}],
             "stacks": [{"peak": k} for k in peaks],
             "runs": runs, "load": {"windows": 100, "max": load_max, "avg": 1250}, "errors": len(oserrs),
             "locks": locks or [{"n": 10, "holdMax": 80000}, {"n": 0, "holdMax": 0}, {"n": 0, "holdMax": 0}, {"n": 300, "holdMax": 8000}],
             "data": data or [{"acc": 210, "races": 0, "torn": 0}, {"acc": 300, "races": 0, "torn": 0}]}
    return [json.dumps(meta)] + [json.dumps(e) for e in list(oserrs) + list(races)] + [json.dumps(stats)]


class Table(unittest.TestCase):
    def test_timing_py_agrees_with_runnables_h(self):
        rows = re.findall(r"X\((\w+),\s*(\d+)u,\s*(\d+)u,\s*(\d+)u\)", runnables_h())
        self.assertEqual([(n, int(p), int(d), int(c)) for n, p, d, c in rows], [(n, p, d, c) for n, p, d, c, _ in timing.RUNNABLES])

    def test_load_budget_agrees_with_runnables_h(self):
        m = re.search(r"#define OS_APP_LOAD_BUDGET_PCT_X100 (\d+)u", runnables_h())
        self.assertEqual(int(m.group(1)), round(timing.LOAD_BUDGET_PCT * 100))

    def test_shared_data_and_lock_budgets_agree_with_runnables_h(self):
        h = runnables_h()
        self.assertEqual(re.findall(r"X\((\w+)\)", re.search(r"#define OS_APP_DATA\(X\) (.*)", h).group(1)), [d[0] for d in timing.SHARED_DATA])
        self.assertEqual(int(re.search(r"#define OS_APP_INT_LOCK_BUDGET_US (\d+)u", h).group(1)), timing.INT_LOCK_BUDGET_US)
        self.assertEqual(int(re.search(r"#define OS_APP_RESOURCE_BUDGET_US (\d+)u", h).group(1)), timing.RESOURCE_BUDGET_US)


    def test_isr_and_stack_requirements_agree_with_runnables_h(self):
        h = runnables_h()
        self.assertEqual(int(re.search(r"#define OS_APP_DMA_LATENCY_US +(\d+)u", h).group(1)), timing.ISR_LATENCY_US["IsrSpiDmaRx"])
        use = dict(re.findall(r"#define OS_APP_STACK_(RE_\w+|SAMPLE_ISR) +(\d+)u", h))
        self.assertEqual([int(use[n if n.startswith("RE_") else "SAMPLE_ISR"]) for n, _ in timing.STACK_USE], [b for _, b in timing.STACK_USE])
        self.assertEqual(int(re.search(r"#define OS_APP_STACK_MARGIN_PCT +(\d+)u", h).group(1)), timing.STACK_MARGIN_PCT)
        self.assertEqual(int(re.search(r"#define OS_APP_STACK_BUDGET_BYTES +(\d+)u", h).group(1)), timing.STACK_BUDGET_BYTES)

    def test_os_frames_agree_with_os_h(self):
        with open(os.path.join(ROOT, "os", "Os.h"), encoding="utf-8") as f:
            h = f.read()
        self.assertEqual(int(re.search(r"#define OS_LAB_TASK_FRAME_BYTES +(\d+)u", h).group(1)), timing.TASK_FRAME_BYTES)
        self.assertEqual(int(re.search(r"#define OS_LAB_ISR_FRAME_BYTES +(\d+)u", h).group(1)), timing.ISR_FRAME_BYTES)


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

    def test_a_good_run_passes_step_21(self):
        res = timing.analyze(run(), 1000)
        self.assertEqual(timing.problems(res, 21), [])
        text = "\n".join(timing.report(res))
        self.assertIn("Res_DiagData", text)
        self.assertIn("Shared data (I2)", text)

    def test_an_unprotected_access_fails_step_21(self):
        race = {"type": "race", "t": 7750000, "data": 0, "kind": "possible", "ctx": "Task_100ms", "other": "Task_5ms",
                "text": "Task_100ms writes DiagData while Task_5ms, which reads it, could preempt it: the access is not protected"}
        res = timing.analyze(run(data=[{"acc": 210, "races": 10, "torn": 0}, {"acc": 300, "races": 0, "torn": 0}], races=[race]), 1000)
        p = timing.problems(res, 21)
        self.assertEqual(p[0], "DiagData: 10 unprotected access(es)")
        self.assertIn("first at 7.750 ms: Task_100ms writes DiagData", p[1])
        self.assertIn("FAIL", "\n".join(timing.report(res)))

    def test_a_torn_access_fails_step_21(self):
        p = timing.problems(timing.analyze(run(data=[{"acc": 210, "races": 0, "torn": 0}, {"acc": 300, "races": 3, "torn": 1}]), 1000), 21)
        self.assertEqual(p[0], "Sample: 3 unprotected access(es), 1 torn")

    def test_a_long_interrupt_lock_fails_step_21(self):
        locks = [{"n": 0, "holdMax": 0}, {"n": 0, "holdMax": 0}, {"n": 10, "holdMax": 80000}, {"n": 300, "holdMax": 8000}]
        p = timing.problems(timing.analyze(run(locks=locks), 1000), 21)
        self.assertEqual(p, ["AllInterrupts was held up to 80.0 us, the budget of an interrupt lock is 20 us"])

    def test_a_long_resource_fails_step_21(self):
        locks = [{"n": 10, "holdMax": 250000}, {"n": 0, "holdMax": 0}, {"n": 0, "holdMax": 0}, {"n": 300, "holdMax": 8000}]
        p = timing.problems(timing.analyze(run(locks=locks), 1000), 21)
        self.assertEqual(p, ["Res_DiagData was held up to 250.0 us, the budget of a resource is 200 us"])

    def test_a_good_run_passes_step_22(self):
        res = timing.analyze(run(), 1000)
        self.assertEqual(timing.problems(res, 22), [])
        text = "\n".join(timing.report(res))
        self.assertIn("Os_SystemTimer 64 + IsrSpiDmaRx 64 + IsrGpt10ms 112 = 240", text)
        self.assertIn("total 1912 bytes, budget 2048: PASS", text)

    def test_a_category_2_dma_waits_behind_suspend_os(self):
        p = timing.problems(timing.analyze(run(dma_cat=2), 1000), 22)
        self.assertEqual(p, ["IsrSpiDmaRx can start up to 8.0 us after its request (OSInterrupts held 8.0 us), the requirement is 5 us"])

    def test_more_urgent_isrs_and_the_longest_lock_add_up(self):
        res = timing.analyze(run(), 1000)
        gpt = res["isrs"][2]   # priority 0, category 2: SuspendOS 8 us, then the counter and the DMA once each
        self.assertEqual(timing.latency(res, gpt), (8200, [("OSInterrupts held", 8000), ("Os_SystemTimer", 40), ("IsrSpiDmaRx", 160)]))

    def test_a_resource_with_an_isr_mask_delays_the_isrs_below_it(self):
        locks = [dict(LOCKS[0], mask=61)] + LOCKS[1:]
        res = timing.analyze(run(), 1000)
        res["locks"] = [dict(lk, **st) for lk, st in zip(locks, [{"n": 10, "holdMax": 80000}, {"n": 0, "holdMax": 0},
                                                               {"n": 0, "holdMax": 0}, {"n": 0, "holdMax": 0}])]
        self.assertTrue(timing.problems(res, 22)[0].startswith("IsrSpiDmaRx can start up to 80.0 us after its request (Res_DiagData held"))

    def test_the_real_priority_counts_not_the_configured_one(self):
        res = timing.analyze(run(), 1000)
        res["isrs"][1]["hw"] = 10   # the Spi driver set SRPN 10, the OsIsr says 60: below the counter, SuspendOS masks it
        self.assertEqual(timing.problems(res, 22), ["IsrSpiDmaRx can start up to 8.0 us after its request (OSInterrupts held 8.0 us + "
                                                    "Os_SystemTimer 0.0 us), the requirement is 5 us"])
        self.assertIn("60!10", "\n".join(timing.report(res)))

    def test_a_stack_without_margin_fails_step_22(self):
        p = timing.problems(timing.analyze(run(sizes=(400, 504, 680, 304)), 1000), 22)
        self.assertEqual(p, ["Task_5ms uses 336 of its 400 stack bytes (84 %): keep at least 20 % free"])

    def test_an_overflow_fails_step_22(self):
        p = timing.problems(timing.analyze(run(sizes=(424, 504, 512, 304), peaks=(336, 400, 544, 112)), 1000), 22)
        self.assertEqual(p, ["Task_100ms overflowed: it needs 544 bytes, its stack has 512 (E_OS_STACKFAULT)"])

    def test_the_interrupt_stack_must_hold_every_isr_nested(self):
        p = timing.problems(timing.analyze(run(sizes=(424, 504, 680, 160)), 1000), 22)
        self.assertEqual(p, ["the interrupt stack must hold every ISR nested: 240 bytes (Os_SystemTimer 64, IsrSpiDmaRx 64, IsrGpt10ms 112) "
                             "is more than 80 % of its 160 bytes"])

    def test_stacks_over_the_ram_budget_fail_step_22(self):
        p = timing.problems(timing.analyze(run(sizes=(1024, 1024, 1024, 1024)), 1000), 22)
        self.assertEqual(p, ["the stacks take 4096 bytes of RAM, the budget is 2048 (Task_5ms 1024, Task_10ms 1024, Task_100ms 1024, "
                             "Interrupt stack 1024)"])

    def test_no_os_start_is_reported(self):
        self.assertIn("never started", timing.problems(timing.analyze([], 1000), 19)[0])

    def test_a_reboot_starts_the_statistics_again(self):
        lines = run(load_max=9000) + run()   # the second StartOS (after a reset) is what counts
        self.assertEqual(timing.problems(timing.analyze(lines, 1000), 20), [])


# ---------------------------------------------------------------- I4: the start-up (step 23)
REF_LISTS = {"Zero": ["Det.Init"], "One": ["Mcu.Init", "Mcu.InitClock", "Mcu.WaitPllLocked", "Mcu.DistributePllClock", "Port.Init",
                                          "Gpt.Init", "Spi.Init", "DoorLock.Init", "Comms.Init"], "Two": ["Rte.Start"]}


def startup(lists=None, configured=1, ran=None, fail=(), two_before_os=False):
    """Event lines of a start-up: ecumMeta, the items that ran (default: the lists in order, ListTwo after StartOS), then a run."""
    lists = lists or REF_LISTS
    lines = [json.dumps({"type": "ecumMeta", "t": 0, "configured": configured, "lists": lists})]
    order = ran if ran is not None else [(k, n) for k in ("Zero", "One", "Two") for n in lists[k]]
    body = run()
    started = False
    for k, (lst, name) in enumerate(order):
        if lst == "Two" and not started and not two_before_os:
            lines.append(body[0])   # osMeta: StartOS
            started = True
        lines.append(json.dumps({"type": "ecum", "t": k * 1000, "list": lst, "item": name, "ns": 10, "ok": 0 if name in fail else 1}))
    return lines + (body[1:] if started else body)


def p23(lines):
    return timing.problems(timing.analyze(lines, 1000), 23)


class Startup(unittest.TestCase):
    def test_the_catalog_is_the_generators(self):
        import gen_config
        self.assertEqual(sorted(gen_config.ECUM_ITEMS), timing.ECUM_ITEMS)
        self.assertEqual(sorted(n for k in REF_LISTS for n in REF_LISTS[k]), timing.ECUM_ITEMS)

    def test_the_reference_order_passes(self):
        lines = startup()
        self.assertEqual(p23(lines), [])
        res = timing.analyze(lines, 1000)
        self.assertEqual([e["afterStartOS"] for e in res["ecum"]], [False] * 10 + [True])
        self.assertEqual(timing.problems(res, 20), [])   # the ecum events do not disturb the other steps

    def test_without_an_ecum_module(self):
        self.assertTrue(p23(startup(configured=0))[0].startswith("no EcuM module in config/aurix/Mcal.arxml"))

    def test_without_ecum_init(self):
        self.assertEqual(p23(run()), ["EcuM_Init never ran (no ecumMeta event): app/os/main_os.c must call it"])

    def test_a_driver_before_its_pins(self):
        one = ["Mcu.Init", "Mcu.InitClock", "Mcu.WaitPllLocked", "Mcu.DistributePllClock", "Gpt.Init", "Spi.Init", "Comms.Init",
               "Port.Init", "DoorLock.Init"]
        p = p23(startup(dict(REF_LISTS, One=one), fail=("Comms.Init",)))
        self.assertEqual(p, ["Spi.Init ran before Port.Init: the SPI pins are Port's: until Port_Init they are plain GPIOs",
                             "Comms.Init ran before Port.Init: it drives the chips' RST and SYNC lines and reads nINT on the pins "
                             "Port_Init sets up",
                             "Comms.Init returned E_NOT_OK at 0.007 ms (the warnings say why)"])

    def test_distribute_before_the_pll_locks(self):
        one = ["Mcu.Init", "Mcu.InitClock", "Mcu.DistributePllClock", "Mcu.WaitPllLocked"] + REF_LISTS["One"][4:]
        self.assertIn("Mcu.DistributePllClock ran before Mcu.WaitPllLocked: switching to a PLL that has not locked fails "
                      "(MCU_E_PLL_NOT_LOCKED)", p23(startup(dict(REF_LISTS, One=one))))

    def test_det_first(self):
        lists = dict(REF_LISTS, Zero=[], One=["Mcu.Init", "Det.Init"] + REF_LISTS["One"][1:])
        self.assertEqual(p23(startup(lists)), ["Det.Init ran after Mcu.Init: it runs first (EcuMDriverInitListZero), or the development "
                                               "errors before it are lost"])

    def test_rte_before_start_os(self):
        lists = dict(REF_LISTS, One=REF_LISTS["One"] + ["Rte.Start"], Two=[])
        self.assertEqual(p23(startup(lists)), ["Rte.Start ran before StartOS (EcuMDriverInitListOne): the RTE starts once the OS runs, "
                                               "from EcuMLabDriverInitListTwo"])

    def test_list_two_never_ran(self):
        order = [(k, n) for k in ("Zero", "One") for n in REF_LISTS[k]]
        self.assertEqual(p23(startup(ran=order)), ["Rte.Start never ran: it is in EcuMLabDriverInitListTwo, which EcuM_StartupTwo runs: "
                                                   "call that from an autostart task (OsTaskAutostart) in app/os/Tasks.c"])

    def test_list_two_from_main(self):
        lists = dict(REF_LISTS, One=REF_LISTS["One"][:-1], Two=["Comms.Init", "Rte.Start"])
        self.assertEqual(p23(startup(lists, two_before_os=True)), ["EcuM_StartupTwo ran before StartOS: call it from an autostart task, "
                                                                   "not from main"])

    def test_a_driver_after_start_os(self):
        lists = dict(REF_LISTS, One=REF_LISTS["One"][:-1], Two=["Comms.Init", "Rte.Start"])
        self.assertEqual(p23(startup(lists)), ["Comms.Init ran after StartOS: the tasks may already use the driver; it belongs in "
                                               "EcuMDriverInitListOne"])

    def test_a_missing_item(self):
        lists = dict(REF_LISTS, Zero=[])
        self.assertEqual(p23(startup(lists)), ["Det.Init is in no init list: every init function runs once"])

    def test_the_report_shows_the_start_up(self):
        out = timing.report(timing.analyze(startup(), 1000))
        i = out.index("Start-up (I4; EcuM configuration; times in us from reset)")
        self.assertEqual(out[i + 12].split()[0], "StartOS")   # between ListOne and ListTwo
        self.assertEqual(out[i + 13].split()[:2], ["Rte.Start", "Two"])
        self.assertEqual(out[i + 14], "  order against §6 Start-up: PASS")


if __name__ == "__main__":
    unittest.main()
