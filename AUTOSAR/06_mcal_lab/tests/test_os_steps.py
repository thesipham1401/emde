#!/usr/bin/env python3
"""test_os_steps.py - integration lab (I1–I6): steps 19 to 24 on built and run OS applications. The reference passes all four; a
Diag task above Ctrl, or a non-preemptive Diag task, fails step 20 on Ctrl's deadline; a configuration without the Spi driver's
OsIsr fails step 19 on the dropped interrupt. I2: without exclusive areas both shared data are races (step 21); an interrupt lock
around DiagData's 80 us write breaks the 20 us budget; a resource for Sample must also be referenced by the Gpt ISR (else the ISR's
GetResource is refused and the access stays unprotected); with that reference it is a correct alternative. I3: a category 2
IsrSpiDmaRx waits behind SuspendOSInterrupts (8 us, its requirement is 5 us), and so does a category 1 one behind an
all-interrupt lock; the default stacks break the RAM budget; a stack too small overflows; an interrupt stack sized for one ISR
cannot hold them nested. I4: the reference start-up passes step 23; without an EcuM module it fails; the pins after the chips
break Comms' start; a ListTwo nobody runs leaves the Gpt sampling off, and only step 23 sees it. I6: the reference sleeps and wakes
as §7 asks on step 24's script; without a BswM module it never sleeps; a GoDown that does not wait for Comms leaves it powered. Each case builds the application on its own configuration (tools/oscfg.py spec) in build/aurix/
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
import modes  # noqa: E402
import timing  # noqa: E402
from variants import default_set, load_set  # noqa: E402

VSET = default_set("aurix")


def build_case(case, change):
    spec = oscfg.reference_spec()
    if change:
        change(spec)
    out = os.path.join(ROOT, "build", "aurix", "os_try", case)
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "Mcal.arxml")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(refcfg.os_app_arxml(load_set(VSET), spec))
    return build.build_os_app(True, VSET, outdir=out, arxml=path, quiet=True)


def judge_modes(case, change=None):
    """Step 24's problems (§7 Modes) of the reference OS application, its BswM module changed by change, on step 24's script."""
    lines, why = build.run_os_app(build_case(case, change), modes.RUN_MS, modes.script_args())
    if lines is None:
        raise AssertionError(why)
    return modes.problems(modes.analyze(lines, modes.RUN_MS))


def judge(case, change=None, steps=(19, 20, 21, 22)):
    """(step 19, ..., step 22 problems; or those of steps) of the reference OS application on the reference Os module changed by
    change."""
    lines, why = build.run_os_app(build_case(case, change), timing.RUN_MS)
    if lines is None:
        raise AssertionError(why)
    res = timing.analyze(lines, timing.RUN_MS)
    return tuple(timing.problems(res, s) for s in steps)


class Steps(unittest.TestCase):
    def test_reference_modes_pass(self):   # I6
        self.assertEqual(judge_modes("modes_reference"), [])

    def test_without_a_bswm_module_the_ecu_never_sleeps(self):
        p = judge_modes("modes_no_bswm", lambda s: s.pop("bswm"))
        self.assertTrue(any("BswM has no configuration" in x for x in p), p)
        self.assertTrue(any("KL15 off at 600.0 ms: the ECU was still awake" in x for x in p), p)

    def test_go_down_without_waiting_for_comms_stays_powered(self):
        def change(s):
            for c in s["bswm"]["conditions"]:
                if c["name"] == "C_CommsStopped":
                    c["value"] = "0"   # RUNNING: R_GoDown is TRUE as soon as KL15 is off
        p = judge_modes("modes_go_down_early", change)
        self.assertTrue(any("did not power off" in x for x in p), p)
        self.assertTrue(any("Spi_SyncTransmit SPI_E_SEQ_IN_PROCESS" in x for x in p), p)

    def test_reference_passes(self):
        self.assertEqual(judge("reference", steps=timing.OS_STEPS), ([], [], [], [], []))

    def test_diag_above_ctrl_misses_ctrl_deadline(self):
        p19, p20, _, _ = judge("diag_high", lambda s: s["tasks"][2].update(OsTaskPriority=40))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_non_preemptive_diag_misses_ctrl_deadline(self):
        p19, p20, _, _ = judge("diag_non", lambda s: s["tasks"][2].update(OsTaskSchedule="NON"))
        self.assertEqual(p19, [])
        self.assertTrue(any(x.startswith("RE_Ctrl_5ms missed its deadline") for x in p20), p20)

    def test_without_exclusive_areas_both_data_are_races(self):
        _, _, p21, _ = judge("no_eas", lambda s: s.pop("eas"))
        self.assertTrue(any(x.startswith("DiagData: ") and "unprotected" in x for x in p21), p21)
        self.assertTrue(any(x.startswith("Sample: ") and "unprotected" in x for x in p21), p21)
        self.assertTrue(any("RE_Diag_100ms" not in x and "Task_100ms writes DiagData while Task_5ms" in x for x in p21), p21)

    def test_non_preemptive_diag_needs_no_lock_for_diag_data(self):
        def change(s):
            s["tasks"][2]["OsTaskSchedule"] = "NON"
            s["eas"] = [e for e in s["eas"] if e["name"] != "EA_DiagData"]
        _, _, p21, _ = judge("diag_non_coop", change)
        self.assertEqual(p21, [])   # cooperative placement is right here; step 20 fails instead (Ctrl's deadline)

    def test_interrupt_lock_on_diag_data_breaks_the_budget(self):
        _, _, p21, _ = judge("diag_all_int", lambda s: s["eas"][0].update(mechanism="ALL_INTERRUPT_BLOCKING", resource=None))
        self.assertTrue(any(x.startswith("AllInterrupts was held up to 80.0 us") for x in p21), p21)

    def test_sample_resource_needs_the_isr_reference(self):
        def change(s, isr_ref):
            s["resources"].append({"name": "Res_Sample", "OsResourceProperty": "STANDARD"})
            s["tasks"][0]["resources"].append("Res_Sample")
            if isr_ref:
                s["isrs"][1]["resources"] = ["Res_Sample"]
            s["eas"][1] = {"name": "EA_Sample", "mechanism": "OS_RESOURCE", "resource": "Res_Sample"}
        p19, _, p21, _ = judge("sample_res_no_isr", lambda s: change(s, False))
        self.assertTrue(any("IsrGpt10ms does not reference Res_Sample" in x for x in p19), p19)
        self.assertTrue(any(x.startswith("Sample: ") for x in p21), p21)
        self.assertEqual(judge("sample_res", lambda s: change(s, True)), ([], [], [], []))

    def test_missing_osisr_fails_step_19(self):
        p19, _, _, _ = judge("no_isr", lambda s: s.update(isrs=[]))
        self.assertTrue(any("DMA_CH5 (priority 60) has no OsIsr" in x for x in p19), p19)

    def test_category_2_dma_waits_behind_suspend_os(self):
        p19, _, _, p22 = judge("dma_cat2", lambda s: s["isrs"][0].update(OsIsrCategory="CATEGORY_2"))
        self.assertEqual(p19, [])
        self.assertIn("IsrSpiDmaRx can start up to 8.0 us after its request (OSInterrupts held 8.0 us), the requirement is 5 us", p22)

    def test_all_interrupt_lock_delays_the_category_1_dma(self):
        _, _, p21, p22 = judge("sample_all_int", lambda s: s["eas"][1].update(mechanism="ALL_INTERRUPT_BLOCKING"))
        self.assertEqual(p21, [])
        self.assertTrue(any(x.startswith("IsrSpiDmaRx can start up to 8.0 us after its request (AllInterrupts held 8.0 us") for x in p22), p22)

    def test_default_stacks_break_the_ram_budget(self):
        def change(s):
            s.pop("os")
            for t in s["tasks"]:
                t.pop("OsTaskLabStackSize")
        p22 = judge("stacks_default", change)[3]
        self.assertEqual(p22, ["the stacks take 5120 bytes of RAM, the budget is 2048 (Task_5ms 1024, Task_10ms 1024, Task_100ms 1024, "
                               "Task_Init 1024, Interrupt stack 1024)"])

    def test_too_small_stack_overflows(self):
        p19, p20, _, p22 = judge("stack_small", lambda s: s["tasks"][2].update(OsTaskLabStackSize=512))
        self.assertTrue(any("stack E_OS_STACKFAULT: Task_100ms needs 544 bytes of its stack of 512 bytes" in x for x in p19), p19)
        self.assertTrue(any(x.startswith("RE_Diag_100ms") for x in p20), p20)   # its job ends at the push: it never completes
        self.assertIn("Task_100ms overflowed: it needs 544 bytes, its stack has 512 (E_OS_STACKFAULT)", p22)

    def test_interrupt_stack_for_one_isr_is_not_nested(self):
        p22 = judge("isr_stack_one", lambda s: s["os"].update(OsLabIsrStackSize=160))[3]
        self.assertEqual(p22, ["the interrupt stack must hold every ISR nested: 240 bytes (Os_SystemTimer 64, IsrSpiDmaRx 64, "
                               "IsrGpt10ms 112) is more than 80 % of its 160 bytes"])


    # ---------------------------------------------------------------- I4
    def test_without_an_ecum_module_step_23_fails(self):
        p = judge("ecum_none", lambda s: s.pop("ecum"), steps=timing.OS_STEPS)
        self.assertEqual(p[:4], ([], [], [], []))   # the default order still runs the application
        self.assertTrue(p[4][0].startswith("no EcuM module"), p[4])

    def test_pins_after_the_chips_break_comms(self):
        def change(s):
            one = s["ecum"]["One"]
            one.remove("Port.Init")
            one.append("Port.Init")
        p23 = judge("ecum_port_late", change, steps=(23,))[0]
        self.assertIn("Comms.Init ran before Port.Init: it drives the chips' RST and SYNC lines and reads nINT on the pins Port_Init "
                      "sets up", p23)
        self.assertTrue(any(x.startswith("Comms.Init returned E_NOT_OK") for x in p23), p23)

    def test_list_two_without_an_init_task(self):
        p = judge("ecum_no_init_task", lambda s: s["tasks"][3].pop("autostart"), steps=timing.OS_STEPS)
        self.assertEqual(p[:4], ([], [], [], []))   # RE_Ctrl_5ms still reads Sample: the same stale value, the Gpt never started
        self.assertEqual(p[4], ["Rte.Start never ran: it is in EcuMLabDriverInitListTwo, which EcuM_StartupTwo runs: call that from an "
                               "autostart task (OsTaskAutostart) in app/os/Tasks.c"])


if __name__ == "__main__":
    unittest.main()
