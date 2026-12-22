#!/usr/bin/env python3
"""test_os_gen.py - integration lab (I1–I6): the generator's Os, Rte, EcuM and BswM modules. The reference OS configuration (tools/oscfg.py REFERENCE on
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
        self.assertIn('{ "Task_10ms", OsTask_Task_10ms, 20u, TRUE, 1u, 0x0u, 504u, FALSE }', c)   # OsTaskLabStackSize 504
        self.assertIn('{ "Task_5ms", OsTask_Task_5ms, 30u, TRUE, 1u, 0x1u, 424u, FALSE }', c)   # OsTaskResourceRef Res_DiagData
        self.assertIn('{ "Alarm_100ms", 0u, 2u, TRUE, 3u, 100u }', c)
        self.assertIn('{ "IsrSpiDmaRx", IRQ_DMA_CH5, OS_ISR_CATEGORY_1, 60u, 0x0u }', c)   # I3: category 1, above the counter
        self.assertIn("#define IsrSpiDmaRx ((ISRType)0u)   /* DMA_CH5, priority 60, category 1 */", h)
        self.assertIn("Os_Resources, 1u, 304u };", c)   # OsOS/OsLabIsrStackSize
        self.assertIn('{ "IsrGpt10ms", IRQ_STM0_SR0, OS_ISR_CATEGORY_2, 0u, 0x0u }', c)   # the Gpt driver sets SRPN 0
        self.assertIn('{ "Res_DiagData", 30u, 0u }', c)   # ceiling: Task_5ms; no ISR uses it
        self.assertIn("#define Res_DiagData ((ResourceType)0u)", h)
        self.assertIn("1000000u, 100000000u, 100000u, 50u }", c)   # 1 ms tick: 100000 STM ticks at 100 MHz, ISR priority 50

    def test_reference_exclusive_areas(self):
        _, files = generate(oscfg.reference_spec())
        h = files["os/Rte_Ea_Cfg.h"]
        self.assertIn("#define RTE_EA_MECH_EA_DiagData RTE_EA_OS_RESOURCE\n#define RTE_EA_RES_EA_DiagData Res_DiagData", h)
        self.assertIn("#define RTE_EA_MECH_EA_Sample RTE_EA_OS_INTERRUPT_BLOCKING", h)

    def test_missing_exclusive_area_is_no_lock(self):
        _, files = generate(spec_with(lambda s: s.pop("eas")))
        self.assertIn("#define RTE_EA_MECH_EA_Sample RTE_EA_COOPERATIVE_RUNNABLE_PLACEMENT   /* no RteExclusiveAreaImplementation", files["os/Rte_Ea_Cfg.h"])

    def test_isr_resource_masks_below_its_isr(self):
        def change(s):
            s["resources"].append({"name": "Res_Sample", "OsResourceProperty": "STANDARD"})
            s["tasks"][0]["resources"].append("Res_Sample")
            s["isrs"][1]["resources"] = ["Res_Sample"]
            s["isrs"][0].update(OsIsrCategory="CATEGORY_2", OsIsrLabPriority=10, resources=["Res_Sample"])
        errors, files = generate(spec_with(change))
        self.assertEqual(errors, [])
        self.assertIn('{ "Res_Sample", 30u, 11u }', files["os/Os_Cfg.c"])   # IsrSpiDmaRx at 10 is the highest ISR: mask below 11
        self.assertIn('{ "IsrGpt10ms", IRQ_STM0_SR0, OS_ISR_CATEGORY_2, 0u, 0x2u }', files["os/Os_Cfg.c"])

    def test_no_os_module_no_os_files(self):
        errors, files = generate(text=refcfg.app_arxml(VS))
        self.assertEqual(errors, [])
        self.assertNotIn("os/Os_Cfg.c", files)

    def test_os_module_without_tasks_generates_null_tables(self):
        errors, files = generate({"counter": oscfg.COUNTER})
        self.assertEqual(errors, [])
        self.assertIn("{ NULL_PTR, 0u, &Os_Counter, NULL_PTR, 0u, NULL_PTR, 0u, NULL_PTR, 0u, 0u }", files["os/Os_Cfg.c"])

    def test_stack_sizes_are_optional(self):
        def change(s):
            s.pop("os")
            for t in s["tasks"]:
                t.pop("OsTaskLabStackSize")
        errors, files = generate(spec_with(change))
        self.assertEqual(errors, [])
        self.assertIn('{ "Task_5ms", OsTask_Task_5ms, 30u, TRUE, 1u, 0x1u, 0u, FALSE }', files["os/Os_Cfg.c"])   # 0: the OS's default
        self.assertIn("Os_Resources, 1u, 0u };", files["os/Os_Cfg.c"])

    def test_shipped_learner_configuration_generates(self):
        g = gen_config.Gen("aurix", os.path.join(ROOT, "config", "aurix", "Mcal.arxml"), os.path.join(ROOT, "config", "aurix", "board.json"))
        g.run()
        self.assertEqual(g.errors, [])
        self.assertIn("os/Os_Cfg.c", g.files)   # the starter Os module: the counter

    def test_reference_init_lists(self):
        errors, files = generate(oscfg.reference_spec())
        self.assertEqual(errors, [])
        self.assertIn('{ "Task_Init", OsTask_Task_Init, 40u, TRUE, 1u, 0x0u, 128u, TRUE }', files["os/Os_Cfg.c"])   # OsTaskAutostart
        self.assertIn("priority 40, FULL, 1 activation, autostart */", files["os/Os_Cfg.h"])
        c = files["os/EcuM_Cfg.c"]
        self.assertIn('static const EcuM_LabDriverInitItemType EcuM_ListZero[] = {\n    { "Det.Init", EcuM_Lab_Det_Init },\n};', c)
        self.assertIn('    { "Mcu.WaitPllLocked", EcuM_Lab_Mcu_WaitPllLocked },\n    { "Mcu.DistributePllClock", EcuM_Lab_Mcu_DistributePllClock },', c)
        self.assertIn("const EcuM_ConfigType EcuM_Config = { TRUE, { EcuM_ListZero, 1u }, { EcuM_ListOne, 9u }, { EcuM_ListTwo, 1u } };", c)

    def test_without_ecum_module_the_default_order(self):
        errors, files = generate(spec_with(lambda s: s.pop("ecum")))
        self.assertEqual(errors, [])
        c = files["os/EcuM_Cfg.c"]
        self.assertIn("no EcuM module: the lab's default order", c)
        self.assertIn("{ FALSE, { EcuM_ListZero, 1u }, { EcuM_ListOne, 10u }, { NULL_PTR, 0u } };", c)
        self.assertEqual(sorted(n for v in gen_config.ECUM_DEFAULT.values() for n in v), sorted(gen_config.ECUM_ITEMS))

    def test_ecum_needs_an_os_module(self):
        spec = {"ecum": oscfg.reference_spec()["ecum"]}
        import xml.etree.ElementTree as ET
        root = ET.fromstring(refcfg.app_arxml(VS))
        for el in root.iter("{%s}ELEMENTS" % oscfg.NS):
            if any(e.tag.endswith("ECUC-MODULE-CONFIGURATION-VALUES") for e in el):
                el.append(oscfg.ecum_module(spec))
                break
        errors, files = generate(text=ET.tostring(root, encoding="unicode"))
        self.assertTrue(any("the EcuM module starts the OS: it needs an Os module" in e for e in errors), errors)
        self.assertNotIn("os/EcuM_Cfg.c", files)

    def test_reference_modes(self):   # I6
        errors, files = generate(oscfg.reference_spec())
        self.assertEqual(errors, [])
        c = files["os/BswM_Cfg.c"]
        self.assertIn('{ "P_Kl15", BSWM_SRC_GENERIC_REQUEST, 1u, 1u, 0u, BSWM_IMMEDIATE, BSWM_MODE_UNDEFINED },', c)
        self.assertIn('{ "P_PostRun", BSWM_SRC_TIMER, 0u, 0u, 0u, BSWM_DEFERRED, 0u },', c)   # a timer starts STOPPED
        self.assertIn('{ "C_PostRunOver", 2u, TRUE, 2u },', c)                                  # EXPIRED
        self.assertIn('{ "R_Kl15Off", { BSWM_ARG_CONDITION, 0u }, BSWM_FALSE, 0u, 1u },', c)
        self.assertIn('{ "A_StartPostRun", BSWM_ACTION_TIMER_START, NULL_PTR, "", 0u, 500u },', c)
        self.assertIn('{ "A_CommsStop", BSWM_ACTION_USER_CALLOUT, BswM_Lab_Comms_Stop, "Comms_Stop", 0u, 0u },', c)
        self.assertIn("{ TRUE, 10u, BswM_Ports, 3u, BswM_Conditions, 3u, BswM_Expressions, 2u, BswM_Rules, 3u, BswM_Lists, 4u, "
                      "BswM_Actions, 5u, BswM_Timers, 1u };", c)

    def test_without_bswm_module_nothing_is_arbitrated(self):
        errors, files = generate(spec_with(lambda s: s.pop("bswm")))
        self.assertEqual(errors, [])
        self.assertIn("const BswM_ConfigType BswM_Config = { FALSE, 10u,", files["os/BswM_Cfg.c"])

    def test_modes_need_the_kl15_input(self):   # refcfg renames the fixture's Sense input for the application on the OS
        errors, files = generate(oscfg.reference_spec())
        self.assertIn("DioConf_DioChannel_Kl15", files["Dio_Cfg.h"])

    def test_spc58_refuses_an_os_module(self):
        with open(os.path.join(ROOT, "tests", "config", "spc58", "Mcal.arxml"), encoding="utf-8") as f:
            text = oscfg.with_os(f.read(), oscfg.reference_spec())
        errors, _ = generate(text=text, flavor="spc58")
        self.assertTrue(any(gen_config.SPC58_NO_OS in e for e in errors), errors)


class Errors(unittest.TestCase):
    def expect(self, spec, *parts, missing="os/Os_Cfg.c"):
        errors, files = generate(spec)
        self.assertNotIn(missing, files)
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

    def test_unknown_category(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrCategory="CATEGORY_3")), "IsrSpiDmaRx/OsIsrCategory", "CATEGORY_3")

    def test_category_1_below_the_counter(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabPriority=50)), "IsrSpiDmaRx/OsIsrLabPriority",
                    "IsrSpiDmaRx is category 1 at priority 50: it must be above every category 2 ISR and the OS counter's interrupt (the highest is 50)")

    def test_category_1_below_a_category_2_isr(self):
        self.expect(spec_with(lambda s: s["isrs"][1].update(OsIsrLabPriority=70)), "IsrSpiDmaRx/OsIsrLabPriority", "(the highest is 70)")

    def test_category_1_with_a_resource(self):
        def change(s):
            s["resources"].append({"name": "Res_Sample", "OsResourceProperty": "STANDARD"})
            s["isrs"][0]["resources"] = ["Res_Sample"]
        self.expect(spec_with(change), "IsrSpiDmaRx/OsIsrResourceRef", "category 1: it cannot take a resource")

    def test_stack_size_range(self):
        self.expect(spec_with(lambda s: s["tasks"][0].update(OsTaskLabStackSize=64)), "Task_5ms/OsTaskLabStackSize", "64 is outside 128..16384")

    def test_stack_size_alignment(self):
        self.expect(spec_with(lambda s: s["os"].update(OsLabIsrStackSize=300)), "OsOS/OsLabIsrStackSize", "300 is not a multiple of 8")

    def test_unknown_source(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabSource="CAN0_RX")), "OsIsrLabSource", "must be")

    def test_two_isrs_on_one_source(self):
        self.expect(spec_with(lambda s: s["isrs"].append(dict(s["isrs"][0], name="IsrTwice"))), "IsrTwice/OsIsrLabSource", "also the source of")

    def test_isr_on_the_counter_source(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabSource="STM1_SR0")), "OsIsrLabSource", "the OS counter's own interrupt")

    def test_resource_property(self):
        self.expect(spec_with(lambda s: s["resources"][0].update(OsResourceProperty="LINKED")), "OsResourceProperty", "STANDARD")

    def test_task_refers_to_an_unknown_resource(self):
        self.expect(spec_with(lambda s: s["tasks"][1].update(resources=["Res_Nope"])), "OsTaskResourceRef", "not a OsResource")

    def test_unknown_exclusive_area(self):
        self.expect(spec_with(lambda s: s["eas"].append({"name": "EA_Other", "mechanism": "OS_RESOURCE", "resource": "Res_DiagData"})),
                    "EA_Other", "has no exclusive area", missing="os/Rte_Ea_Cfg.h")

    def test_exclusive_area_mechanism(self):
        self.expect(spec_with(lambda s: s["eas"][1].update(mechanism="OS_SPINLOCK")), "RteExclusiveAreaImplMechanism", "must be", missing="os/Rte_Ea_Cfg.h")

    def test_os_resource_area_needs_its_resource(self):
        self.expect(spec_with(lambda s: s["eas"][0].pop("resource")), "RteExclusiveAreaOsResourceRef", "missing reference", missing="os/Rte_Ea_Cfg.h")

    def test_resource_reference_only_for_os_resource(self):
        self.expect(spec_with(lambda s: s["eas"][1].update(resource="Res_DiagData")), "RteExclusiveAreaOsResourceRef", "only an OS_RESOURCE", missing="os/Rte_Ea_Cfg.h")

    # I4: the EcuM init lists
    def ecum(self, change, *parts):
        self.expect(spec_with(lambda s: change(s["ecum"])), *parts, missing="os/EcuM_Cfg.c")

    def test_unknown_init_function(self):
        self.ecum(lambda e: e["One"].append("Can.Init"), "EcuMDriverInitListOne/Can_Init", "Can.Init is not an init function the lab's EcuM knows")

    def test_init_function_twice(self):
        self.ecum(lambda e: e["Two"].append("Gpt.Init"), "EcuMLabDriverInitListTwo/Gpt_Init", "Gpt.Init is already in EcuMDriverInitListOne")

    def test_configuration_pointer_in_list_zero(self):
        def change(e):
            e["One"].remove("Mcu.Init")
            e["Zero"].append("Mcu.Init")
        self.ecum(change, "EcuMDriverInitListZero/Mcu_Init", "Mcu.Init takes its post-build configuration", "move it to EcuMDriverInitListOne")

    def test_parameter_must_match(self):
        def change(e):
            e["One"][e["One"].index("Port.Init")] = {"item": "Port.Init", "param": "VOID"}
        self.ecum(change, "Port_Init/EcuMModuleParameter", "Port.Init takes a configuration pointer (POSTBUILD_PTR), not VOID")

    # I6: the BswM module
    def bswm(self, change, *parts):
        self.expect(spec_with(lambda s: change(s["bswm"])), *parts, missing="os/BswM_Cfg.c")

    def test_bswm_unknown_callout(self):
        self.bswm(lambda b: b["actions"][2].update(callout="Nvm_WriteAll"), "BswMUserCalloutFunction",
                  "Nvm_WriteAll is not a callout of the lab (Comms_Start, Comms_Stop)")

    def test_bswm_reference_to_nothing(self):
        self.bswm(lambda b: b["rules"][0].update(expr="C_Nothing"), "R_Kl15Off/BswMRuleExpressionRef", "C_Nothing")

    def test_bswm_expression_cycle(self):
        def change(b):
            b["expressions"][0]["args"].append("E_ReadyToSleep")
            b["expressions"][1]["args"].append("E_PostRunOver")
        self.bswm(change, "E_PostRunOver refers back to itself")

    def test_bswm_condition_value_out_of_range(self):
        self.bswm(lambda b: b["conditions"][0].update(value="2"), "BswMBswRequestedMode",
                  "P_Kl15 is a generic request: the mode is a number from 0 to BswMRequestedModeMax 1, got '2'")

    def test_bswm_timer_value_names(self):
        self.bswm(lambda b: b["conditions"][1].update(value="ELAPSED"), "P_PostRun is a timer: the mode is STOPPED or STARTED or EXPIRED")

    def test_bswm_timer_port_is_deferred(self):
        self.bswm(lambda b: b["ports"][2].update(processing="BSWM_IMMEDIATE"), "a timer counts in BswM_MainFunction: its port is BSWM_DEFERRED")

    def test_bswm_requester_ids_are_unique(self):
        self.bswm(lambda b: b["ports"][1].update(id=1), "BswMModeRequesterId", "requester 1 already has a port (P_Kl15)")

    def test_bswm_list_calls_itself(self):
        self.bswm(lambda b: b["lists"][0]["items"].append("AL_PostRun"), "AL_PostRun calls itself through its items")

    def test_bswm_main_period(self):
        self.bswm(lambda b: b.update(period=0.0005), "BswMMainFunctionPeriod", "a whole number of ms")

    def test_isr_priority_range(self):
        self.expect(spec_with(lambda s: s["isrs"][0].update(OsIsrLabPriority=256)), "OsIsrLabPriority", "outside 0..255")


if __name__ == "__main__":
    unittest.main()
