#!/usr/bin/env python3
"""test_os_gen.py - integration lab (I1): the generator's Os module. The reference OS configuration (tools/oscfg.py REFERENCE on
tools/refcfg.py os_app_arxml) generates os/Os_Cfg.c|h; every invalid Os value is refused with `ERROR <ARXML path>: <message>`;
the shipped learner configuration's Os module (the counter only) generates. Run:
    python tests/test_os_gen.py
"""
import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402
import oscfg  # noqa: E402
import refcfg  # noqa: E402
from variants import default_set, load_set  # noqa: E402

VS = load_set(default_set("aurix"))


def generate(spec=None, text=None, flavor="aurix"):
    """The generator's errors and files for the reference OS application's configuration with Os module spec (or the ARXML text)."""
    if text is None:
        text = refcfg.os_app_arxml(VS, spec)
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "Mcal.arxml")
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        g = gen_config.Gen(flavor, path, os.path.join(ROOT, "tests", "config", flavor, "board.json"))
        g.run()
        return g.errors, g.files


def spec_with(change):
    s = oscfg.reference_spec()
    change(s)
    return s


class Reference(unittest.TestCase):
    def test_reference_generates_the_os_files(self):
        errors, files = generate(oscfg.reference_spec())
        self.assertEqual(errors, [])
        h, c = files["os/Os_Cfg.h"], files["os/Os_Cfg.c"]
        self.assertIn("#define Task_5ms ((TaskType)0u)", h)
        self.assertIn("DeclareTask(Task_100ms);", h)
        self.assertIn("#define IsrSpiDmaRx ((ISRType)0u)", h)
        self.assertIn('{ "Task_10ms", OsTask_Task_10ms, 20u, TRUE, 1u }', c)
        self.assertIn('{ "Alarm_100ms", 0u, 2u, TRUE, 3u, 100u }', c)
        self.assertIn('{ "IsrSpiDmaRx", IRQ_DMA_CH5, OS_ISR_CATEGORY_2, 10u }', c)
        self.assertIn("1000000u, 100000000u, 100000u, 50u }", c)   # 1 ms tick: 100000 STM ticks at 100 MHz, ISR priority 50

    def test_no_os_module_no_os_files(self):
        errors, files = generate(text=refcfg.app_arxml(VS))
        self.assertEqual(errors, [])
        self.assertNotIn("os/Os_Cfg.c", files)

    def test_os_module_without_tasks_generates_null_tables(self):
        errors, files = generate({"counter": oscfg.COUNTER})
        self.assertEqual(errors, [])
        self.assertIn("{ NULL_PTR, 0u, &Os_Counter, NULL_PTR, 0u, NULL_PTR, 0u }", files["os/Os_Cfg.c"])

    def test_shipped_learner_configuration_generates(self):
        g = gen_config.Gen("aurix", os.path.join(ROOT, "config", "aurix", "Mcal.arxml"), os.path.join(ROOT, "config", "aurix", "board.json"))
        g.run()
        self.assertEqual(g.errors, [])
        self.assertIn("os/Os_Cfg.c", g.files)   # the starter Os module: the counter

    def test_spc58_refuses_an_os_module(self):
        with open(os.path.join(ROOT, "tests", "config", "spc58", "Mcal.arxml"), encoding="utf-8") as f:
            text = oscfg.with_os(f.read(), oscfg.reference_spec())
        errors, _ = generate(text=text, flavor="spc58")
        self.assertTrue(any(gen_config.SPC58_NO_OS in e for e in errors), errors)


class Errors(unittest.TestCase):
    def expect(self, spec, *parts):
        errors, files = generate(spec)
        self.assertNotIn("os/Os_Cfg.c", files)
        self.assertTrue(any(all(p in e for p in parts) for e in errors), "no error with %s in %s" % (parts, errors))

    def test_counter_channel_used_by_gpt(self):
        self.expect(spec_with(lambda s: s["counter"].update(OsCounterLabHwChannel="STM0_CMP0")),
                    "SystemTimer/OsCounterLabHwChannel", "STM0_CMP0 is also GptHwChannel")

    def test_one_counter_only(self):
        self.expect(spec_with(lambda s: s.pop("counter")), "0 OsCounter containers")

    def test_tick_outside_the_range(self):
        self.expect(spec_with(lambda s: s["counter"].update(OsSecondsPerTick="0.05")), "OsSecondsPerTick", "outside 0.0001..0.01")

    def test_tick_not_a_whole_number_of_stm_ticks(self):
        self.expect(spec_with(lambda s: s["counter"].update(OsSecondsPerTick="0.000123456789")), "OsSecondsPerTick", "whole number")

    def test_software_counter(self):
        self.expect(spec_with(lambda s: s["counter"].update(OsCounterType="SOFTWARE")), "OsCounterType", "HARDWARE")

    def test_task_priority_range(self):
        self.expect(spec_with(lambda s: s["tasks"][0].update(OsTaskPriority=300)), "Task_5ms/OsTaskPriority", "outside 0..255")

    def test_task_schedule(self):
        self.expect(spec_with(lambda s: s["tasks"][1].update(OsTaskSchedule="MIXED")), "Task_10ms/OsTaskSchedule", "FULL or NON")

    def test_task_activations(self):
        self.expect(spec_with(lambda s: s["tasks"][2].update(OsTaskActivation=9)), "Task_100ms/OsTaskActivation", "outside 1..8")

    def test_alarm_to_an_unknown_task(self):
        self.expect(spec_with(lambda s: s["alarms"][0].update(task="Task_1ms")), "OsAlarmActivateTaskRef", "not a OsTask")

    def test_alarm_without_action(self):
        self.expect(spec_with(lambda s: s["alarms"][0].update(task=None)), "Alarm_5ms/Action", "OsAlarmActivateTask")

    def test_alarm_time_zero(self):
        self.expect(spec_with(lambda s: s["alarms"][1].update(OsAlarmAlarmTime=0)), "Alarm_10ms/Autostart/OsAlarmAlarmTime", "outside 1..")

    def test_alarm_cycle_below_the_minimum(self):
        def change(s):
            s["counter"]["OsCounterMinCycle"] = 8
        self.expect(spec_with(change), "Alarm_5ms/Autostart/OsAlarmCycleTime", "OsCounterMinCycle")

    def test_category_1(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrCategory="CATEGORY_1")), "IsrSpiDmaRx/OsIsrCategory", "CATEGORY_2")

    def test_unknown_source(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabSource="CAN0_RX")), "OsIsrLabSource", "must be")

    def test_two_isrs_on_one_source(self):
        self.expect(spec_with(lambda s: s["isrs"].append(dict(s["isrs"][0], name="IsrTwice"))), "IsrTwice/OsIsrLabSource", "also the source of")

    def test_isr_on_the_counter_source(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabSource="STM1_SR0")), "OsIsrLabSource", "the OS counter's own interrupt")

    def test_isr_priority_range(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabPriority=0)), "OsIsrLabPriority", "outside 1..255")


if __name__ == "__main__":
    unittest.main()
