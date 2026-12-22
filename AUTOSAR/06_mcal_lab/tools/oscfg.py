"""oscfg.py - the Os and Rte modules of an ARXML configuration (integration lab, I1 and I2): build them, and the reference ones.

    os_module(spec) -> ET element ECUC-MODULE-CONFIGURATION-VALUES "Os"
    rte_module(spec) -> ET element "Rte" (the exclusive areas), or None when spec has no "eas"
    ecum_module(spec) -> ET element "EcuM" (the init lists, I4), or None when spec has no "ecum"
    bswm_module(spec) -> ET element "BswM" (the modes, I6), or None when spec has no "bswm"
    with_os(text, spec) -> ARXML text with those modules added (modules named Os, Rte, EcuM or BswM already there are replaced)

spec = {"counter": {...}, "tasks": [...], "alarms": [...], "isrs": [...], "resources": [...], "eas": [...]} with the parameter
values by their short names (docs/2026-12-22-integration-lab-design.md §7, §12); a task or ISR may carry "resources": [names]
(OsTaskResourceRef, OsIsrResourceRef); an exclusive area is {"name", "mechanism", "resource"}. REFERENCE is the reference
application's OS: Ctrl in a 5 ms task, Comms and DoorLock in a 10 ms task, Diag in a 100 ms task, rate-monotonic priorities,
alarms 1, 2 and 3 ticks apart, OsIsrs for the Spi driver's end-of-job interrupt (DMA channel 5 in DMA mode, as the reference
configuration) and for the Gpt 10 ms channel (STM0 compare 0, priority 0 as the Gpt driver sets it), a resource for DiagData and
the two exclusive areas (I2); I4: an init task (Task_Init, autostart: EcuM_StartupTwo) and the init lists, spec["ecum"] =
{"Zero": [...], "One": [...], "Two": [...]} of "<EcuMModuleID>.<EcuMModuleService>" (or {"item", "param"} for an explicit
EcuMModuleParameter). Standard library only.
"""
import copy
import xml.etree.ElementTree as ET

NS = "http://autosar.org/schema/r4.0"
STD = "/AUTOSAR/EcucDefs/Os"
LAB = "/Lab/EcucDefs/Os"
PKG = "/EcucConfig/Os"

# parameter -> (definition kind, lab parameter?)
INT, FLOAT, ENUM, TEXT = "ECUC-INTEGER-PARAM-DEF", "ECUC-FLOAT-PARAM-DEF", "ECUC-ENUMERATION-PARAM-DEF", "ECUC-STRING-PARAM-DEF"
PARAMS = {
    "OsCounterType": (ENUM, False), "OsSecondsPerTick": (FLOAT, False), "OsCounterMaxAllowedValue": (INT, False),
    "OsCounterTicksPerBase": (INT, False), "OsCounterMinCycle": (INT, False),
    "OsCounterLabHwChannel": (ENUM, True), "OsCounterLabIsrPriority": (INT, True),
    "OsTaskPriority": (INT, False), "OsTaskSchedule": (ENUM, False), "OsTaskActivation": (INT, False),
    "OsAlarmAlarmTime": (INT, False), "OsAlarmCycleTime": (INT, False), "OsAlarmAutostartType": (ENUM, False),
    "OsIsrCategory": (ENUM, False), "OsIsrLabSource": (ENUM, True), "OsIsrLabPriority": (INT, True),
    "OsResourceProperty": (ENUM, False),
    "OsTaskLabStackSize": (INT, True), "OsLabIsrStackSize": (INT, True),
}
RTE = "/AUTOSAR/EcucDefs/Rte"
ECUM, ECUM_LAB = "/AUTOSAR/EcucDefs/EcuM", "/Lab/EcucDefs/EcuM"
BSWM, BSWM_LAB = "/AUTOSAR/EcucDefs/BswM", "/Lab/EcucDefs/BswM"
BSWM_PKG = "/EcucConfig/BswM"

# I6: the reference modes (Requirements §7). KL15 off starts a 500 ms post-run; KL15 on stops it and lets Comms run again; at the
# end of the post-run Comms stops; once Comms reports STOPPED (no SPI sequence in flight) EcuM shuts the ECU down: the TCAN2451
# cuts VCC1 until a CAN wake-up. Two phases, because BoardUp_Sleep needs the SPI that Comms' items use.
BSWM_REFERENCE = {
    "period": 0.01,
    "timers": ["T_PostRun"],
    "ports": [
        {"name": "P_Kl15", "source": "generic", "id": 1, "max": 1, "processing": "BSWM_IMMEDIATE"},
        {"name": "P_Comms", "source": "generic", "id": 2, "max": 1, "processing": "BSWM_IMMEDIATE"},
        {"name": "P_PostRun", "source": "timer", "timer": "T_PostRun", "processing": "BSWM_DEFERRED"},
    ],
    "conditions": [
        {"name": "C_Kl15Off", "port": "P_Kl15", "value": "0"},
        {"name": "C_PostRunOver", "port": "P_PostRun", "value": "EXPIRED"},
        {"name": "C_CommsStopped", "port": "P_Comms", "value": "1"},
    ],
    "expressions": [
        {"name": "E_PostRunOver", "op": "BSWM_AND", "args": ["C_Kl15Off", "C_PostRunOver"]},
        {"name": "E_ReadyToSleep", "op": "BSWM_AND", "args": ["C_Kl15Off", "C_CommsStopped"]},
    ],
    "rules": [
        {"name": "R_Kl15Off", "expr": "C_Kl15Off", "init": "BSWM_FALSE", "true": "AL_PostRun", "false": "AL_Run"},
        {"name": "R_PostRunOver", "expr": "E_PostRunOver", "init": "BSWM_FALSE", "true": "AL_StopComms"},
        {"name": "R_GoDown", "expr": "E_ReadyToSleep", "init": "BSWM_FALSE", "true": "AL_GoDown"},
    ],
    "lists": [
        {"name": "AL_PostRun", "exec": "BSWM_TRIGGER", "items": ["A_StartPostRun"]},
        {"name": "AL_Run", "exec": "BSWM_TRIGGER", "items": ["A_StopPostRun", "A_CommsStart"]},
        {"name": "AL_StopComms", "exec": "BSWM_TRIGGER", "items": ["A_CommsStop"]},
        {"name": "AL_GoDown", "exec": "BSWM_TRIGGER", "items": ["A_GoDown"]},
    ],
    "actions": [
        {"name": "A_StartPostRun", "timer": "T_PostRun", "start": 0.5},
        {"name": "A_StopPostRun", "timer": "T_PostRun", "stop": True},
        {"name": "A_CommsStart", "callout": "Comms_Start"},
        {"name": "A_CommsStop", "callout": "Comms_Stop"},
        {"name": "A_GoDown", "godown": True},
    ],
}

COUNTER = {"name": "SystemTimer", "OsCounterType": "HARDWARE", "OsSecondsPerTick": "0.001", "OsCounterMaxAllowedValue": 65535,
           "OsCounterTicksPerBase": 1, "OsCounterMinCycle": 1, "OsCounterLabHwChannel": "STM1_CMP0", "OsCounterLabIsrPriority": 50}

REFERENCE = {
    "counter": COUNTER,
    "tasks": [
        # I3 stacks: the peak (96 + the runnable's) is at most 80 % of the size, a multiple of 8
        {"name": "Task_5ms", "OsTaskPriority": 30, "OsTaskSchedule": "FULL", "OsTaskActivation": 1, "resources": ["Res_DiagData"],
         "OsTaskLabStackSize": 424},    # 336
        {"name": "Task_10ms", "OsTaskPriority": 20, "OsTaskSchedule": "FULL", "OsTaskActivation": 1, "OsTaskLabStackSize": 504},   # 400
        {"name": "Task_100ms", "OsTaskPriority": 10, "OsTaskSchedule": "FULL", "OsTaskActivation": 1, "resources": ["Res_DiagData"],
         "OsTaskLabStackSize": 680},    # 544
        # I4 (last, so the other tasks keep their ids): the init task runs EcuM_StartupTwo once at StartOS, before every other task (the most urgent): 96 bytes of frame
        {"name": "Task_Init", "OsTaskPriority": 40, "OsTaskSchedule": "FULL", "OsTaskActivation": 1, "autostart": True,
         "OsTaskLabStackSize": 128},
    ],
    "os": {"OsLabIsrStackSize": 304},   # every ISR nested: 64 (counter) + 64 (DMA) + 112 (Gpt) = 240
    "alarms": [
        {"name": "Alarm_5ms", "task": "Task_5ms", "OsAlarmAlarmTime": 1, "OsAlarmCycleTime": 5},
        {"name": "Alarm_10ms", "task": "Task_10ms", "OsAlarmAlarmTime": 2, "OsAlarmCycleTime": 10},
        {"name": "Alarm_100ms", "task": "Task_100ms", "OsAlarmAlarmTime": 3, "OsAlarmCycleTime": 100},
    ],
    "isrs": [
        # I3: category 1, so SuspendOSInterrupts (EA_Sample, 8 us) does not delay it past its 5 us; above the counter (50)
        {"name": "IsrSpiDmaRx", "OsIsrCategory": "CATEGORY_1", "OsIsrLabSource": "DMA_CH5", "OsIsrLabPriority": 60},
        {"name": "IsrGpt10ms", "OsIsrCategory": "CATEGORY_2", "OsIsrLabSource": "STM0_SR0", "OsIsrLabPriority": 0},
    ],
    "resources": [
        {"name": "Res_DiagData", "OsResourceProperty": "STANDARD"},
    ],
    "spi_irq_priority": 60,   # SpiDriver/SpiLabIrqPriority: the SRPN the Spi driver gives DMA_CH5 must match
    # I4: Det first; the MCU's clock before the drivers that count on it; the pins before the drivers that use them; the chips
    # (Comms) after the Spi driver; the RTE after StartOS
    "ecum": {
        "Zero": ["Det.Init"],
        "One": ["Mcu.Init", "Mcu.InitClock", "Mcu.WaitPllLocked", "Mcu.DistributePllClock", "Port.Init", "Gpt.Init", "Spi.Init",
                "DoorLock.Init", "Comms.Init"],
        "Two": ["Rte.Start"],
    },
    "bswm": BSWM_REFERENCE,   # I6
    "eas": [
        {"name": "EA_DiagData", "mechanism": "OS_RESOURCE", "resource": "Res_DiagData"},   # task-task, 80 us: too long for a lock
        {"name": "EA_Sample", "mechanism": "OS_INTERRUPT_BLOCKING"},                       # task-ISR, 8 us
    ],
}


def _el(parent, tag, text=None, **attrs):
    e = ET.SubElement(parent, "{%s}%s" % (NS, tag))
    for k, v in attrs.items():
        e.set(k, v)
    if text is not None:
        e.text = str(text)
    return e


def _container(parent, name, definition):
    c = _el(parent, "ECUC-CONTAINER-VALUE")
    _el(c, "SHORT-NAME", name)
    _el(c, "DEFINITION-REF", definition, DEST="ECUC-PARAM-CONF-CONTAINER-DEF")
    return c


def _params(c, path, values):
    """The parameters of values (short name -> value) that PARAMS knows, in PARAMS order."""
    names = [p for p in PARAMS if p in values]
    if not names:
        return
    pv = _el(c, "PARAMETER-VALUES")
    for p in names:
        kind, lab = PARAMS[p]
        v = _el(pv, "ECUC-NUMERICAL-PARAM-VALUE" if kind in (INT, FLOAT) else "ECUC-TEXTUAL-PARAM-VALUE")
        _el(v, "DEFINITION-REF", "%s/%s/%s" % (LAB if lab else STD, path, p), DEST=kind)
        _el(v, "VALUE", values[p])


def _ref(c, definition, target):
    _refs(c, definition, [target])


def _refs(c, definition, targets):
    if not targets:
        return
    rv = c.find("{%s}REFERENCE-VALUES" % NS)
    if rv is None:
        rv = _el(c, "REFERENCE-VALUES")
    for target in targets:
        r = _el(rv, "ECUC-REFERENCE-VALUE")
        _el(r, "DEFINITION-REF", definition, DEST="ECUC-REFERENCE-DEF")
        _el(r, "VALUE-REF", target, DEST="ECUC-CONTAINER-VALUE")


def os_module(spec):
    ET.register_namespace("", NS)
    m = ET.Element("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS)
    _el(m, "SHORT-NAME", "Os")
    _el(m, "DEFINITION-REF", STD, DEST="ECUC-MODULE-DEF")
    conts = _el(m, "CONTAINERS")
    if spec.get("os"):
        c = _container(conts, "OsOS", STD + "/OsOS")
        _params(c, "OsOS", spec["os"])
    counter = spec.get("counter")
    if counter is not None:
        c = _container(conts, counter["name"], STD + "/OsCounter")
        _params(c, "OsCounter", counter)
    for r in spec.get("resources", []):
        c = _container(conts, r["name"], STD + "/OsResource")
        _params(c, "OsResource", r)
    for t in spec.get("tasks", []):
        c = _container(conts, t["name"], STD + "/OsTask")
        _params(c, "OsTask", t)
        _refs(c, STD + "/OsTask/OsTaskResourceRef", ["%s/%s" % (PKG, r) for r in t.get("resources", [])])
        if t.get("autostart"):   # I4: OsTaskAutostart (the lab ignores OsTaskAppModeRef: one application mode)
            _container(_el(c, "SUB-CONTAINERS"), "Autostart", STD + "/OsTask/OsTaskAutostart")
    cname = counter["name"] if counter else "SystemTimer"
    for a in spec.get("alarms", []):
        c = _container(conts, a["name"], STD + "/OsAlarm")
        _ref(c, STD + "/OsAlarm/OsAlarmCounterRef", "%s/%s" % (PKG, a.get("counter", cname)))
        subs = _el(c, "SUB-CONTAINERS")
        act = _container(subs, "Action", STD + "/OsAlarm/OsAlarmAction")
        if a.get("task") is not None:
            at = _el(act, "SUB-CONTAINERS")
            t = _container(at, "ActivateTask", STD + "/OsAlarm/OsAlarmAction/OsAlarmActivateTask")
            _ref(t, STD + "/OsAlarm/OsAlarmAction/OsAlarmActivateTask/OsAlarmActivateTaskRef", "%s/%s" % (PKG, a["task"]))
        if "OsAlarmAlarmTime" in a:
            au = _container(subs, "Autostart", STD + "/OsAlarm/OsAlarmAutostart")
            vals = dict(a)
            vals.setdefault("OsAlarmAutostartType", "RELATIVE")
            _params(au, "OsAlarm/OsAlarmAutostart", vals)
    for i in spec.get("isrs", []):
        c = _container(conts, i["name"], STD + "/OsIsr")
        _params(c, "OsIsr", i)
        _refs(c, STD + "/OsIsr/OsIsrResourceRef", ["%s/%s" % (PKG, r) for r in i.get("resources", [])])
    return m


def rte_module(spec):
    """The Rte module: one RteExclusiveAreaImplementation per exclusive area of spec["eas"] (the lab keeps them flat under the
    module; AUTOSAR nests them in RteSwComponentInstance). None when spec has no "eas"."""
    if not spec.get("eas"):
        return None
    ET.register_namespace("", NS)
    m = ET.Element("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS)
    _el(m, "SHORT-NAME", "Rte")
    _el(m, "DEFINITION-REF", RTE, DEST="ECUC-MODULE-DEF")
    conts = _el(m, "CONTAINERS")
    for ea in spec["eas"]:
        c = _container(conts, ea["name"], RTE + "/RteExclusiveAreaImplementation")
        pv = _el(c, "PARAMETER-VALUES")
        v = _el(pv, "ECUC-TEXTUAL-PARAM-VALUE")
        _el(v, "DEFINITION-REF", RTE + "/RteExclusiveAreaImplementation/RteExclusiveAreaImplMechanism", DEST=ENUM)
        _el(v, "VALUE", ea["mechanism"])
        if ea.get("resource"):
            _ref(c, RTE + "/RteExclusiveAreaImplementation/RteExclusiveAreaOsResourceRef", "%s/%s" % (PKG, ea["resource"]))
    return m


def ecum_module(spec):
    """The EcuM module: EcuMConfiguration/EcuMCommonConfiguration with EcuMDriverInitListZero, EcuMDriverInitListOne and the lab's
    EcuMLabDriverInitListTwo, one EcuMDriverInitItem per entry (named <Module>_<Service>). None when spec has no "ecum"."""
    if not spec.get("ecum"):
        return None
    ET.register_namespace("", NS)
    m = ET.Element("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS)
    _el(m, "SHORT-NAME", "EcuM")
    _el(m, "DEFINITION-REF", ECUM, DEST="ECUC-MODULE-DEF")
    conf = _container(_el(m, "CONTAINERS"), "EcuMConfiguration", ECUM + "/EcuMConfiguration")
    common = _container(_el(conf, "SUB-CONTAINERS"), "EcuMCommonConfiguration", ECUM + "/EcuMConfiguration/EcuMCommonConfiguration")
    lists = _el(common, "SUB-CONTAINERS")
    base = "/EcuMConfiguration/EcuMCommonConfiguration/"
    for key, name in (("Zero", "EcuMDriverInitListZero"), ("One", "EcuMDriverInitListOne"), ("Two", "EcuMLabDriverInitListTwo")):
        if key not in spec["ecum"]:
            continue
        ldef = (ECUM_LAB if key == "Two" else ECUM) + base + name
        lc = _container(lists, name, ldef)
        items = _el(lc, "SUB-CONTAINERS")
        for e in spec["ecum"][key]:
            e = e if isinstance(e, dict) else {"item": e}
            mid, svc = e["item"].split(".", 1)
            ic = _container(items, "%s_%s" % (mid, svc), ldef + "/EcuMDriverInitItem")
            pv = _el(ic, "PARAMETER-VALUES")
            for p, v in (("EcuMModuleID", mid), ("EcuMModuleService", svc), ("EcuMModuleParameter", e.get("param"))):
                if v is None:
                    continue
                x = _el(pv, "ECUC-TEXTUAL-PARAM-VALUE")
                _el(x, "DEFINITION-REF", "%s/EcuMDriverInitItem/%s" % (ldef, p), DEST=ENUM if p == "EcuMModuleParameter" else TEXT)
                _el(x, "VALUE", v)
    return m


def _text(pv, definition, value, kind=None):
    x = _el(pv, "ECUC-NUMERICAL-PARAM-VALUE" if kind in (INT, FLOAT) else "ECUC-TEXTUAL-PARAM-VALUE")
    _el(x, "DEFINITION-REF", definition, DEST=kind or TEXT)
    _el(x, "VALUE", value)


def bswm_module(spec):
    """The BswM module of spec["bswm"] (I6): BswMGeneral, then BswMConfig with BswMArbitration (ports, conditions, expressions,
    rules, timers) and BswMModeControl (actions, action lists). A port's source: "ecum", "generic" (id, max) or "timer" (timer).
    None when spec has no "bswm"."""
    b = spec.get("bswm")
    if not b:
        return None
    ET.register_namespace("", NS)
    m = ET.Element("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS)
    _el(m, "SHORT-NAME", "BswM")
    _el(m, "DEFINITION-REF", BSWM, DEST="ECUC-MODULE-DEF")
    conts = _el(m, "CONTAINERS")
    g = _container(conts, "BswMGeneral", BSWM + "/BswMGeneral")
    if b.get("period") is not None:
        _text(_el(g, "PARAMETER-VALUES"), BSWM + "/BswMGeneral/BswMMainFunctionPeriod", b["period"], FLOAT)
    conf = _container(conts, "BswMConfig", BSWM + "/BswMConfig")
    subs = _el(conf, "SUB-CONTAINERS")
    arb = _container(subs, "BswMArbitration", BSWM + "/BswMConfig/BswMArbitration")
    ctl = _container(subs, "BswMModeControl", BSWM + "/BswMConfig/BswMModeControl")
    asubs, csubs = _el(arb, "SUB-CONTAINERS"), _el(ctl, "SUB-CONTAINERS")
    A, C = BSWM + "/BswMConfig/BswMArbitration/", BSWM + "/BswMConfig/BswMModeControl/"
    ref = lambda n: "%s/%s" % (BSWM_PKG, n)   # noqa: E731
    for p in b.get("ports", []):
        c = _container(asubs, p["name"], A + "BswMModeRequestPort")
        pv = _el(c, "PARAMETER-VALUES")
        if p.get("processing"):
            _text(pv, A + "BswMModeRequestPort/BswMRequestProcessing", p["processing"], ENUM)
        if p.get("init") is not None:
            _text(pv, BSWM_LAB + "/BswMConfig/BswMArbitration/BswMModeRequestPort/BswMModeInitValue", p["init"])
        # sub-containers are named after their parent: a short name found once in the file (tools/scenario.py edits by name)
        src = _container(_el(c, "SUB-CONTAINERS"), p["name"] + "_Source", A + "BswMModeRequestPort/BswMModeRequestSource")
        ss = _el(src, "SUB-CONTAINERS")
        base = A + "BswMModeRequestPort/BswMModeRequestSource/"
        if p["source"] == "ecum":
            _container(ss, p["name"] + "_EcuM", base + "BswMEcuMIndication")
        elif p["source"] == "generic":
            gr = _container(ss, p["name"] + "_Generic", base + "BswMGenericRequest")
            gpv = _el(gr, "PARAMETER-VALUES")
            _text(gpv, base + "BswMGenericRequest/BswMModeRequesterId", p["id"], INT)
            _text(gpv, base + "BswMGenericRequest/BswMRequestedModeMax", p["max"], INT)
        else:
            lb = BSWM_LAB + "/BswMConfig/BswMArbitration/BswMModeRequestPort/BswMModeRequestSource/BswMLabTimerSource"
            ts = _container(ss, p["name"] + "_Timer", lb)
            _ref(ts, lb + "/BswMTimerRef", ref(p["timer"]))
    for t in b.get("timers", []):
        _container(asubs, t, A + "BswMTimer")
    for cd in b.get("conditions", []):
        c = _container(asubs, cd["name"], A + "BswMModeCondition")
        _text(_el(c, "PARAMETER-VALUES"), A + "BswMModeCondition/BswMConditionType", cd.get("type", "BSWM_EQUALS"), ENUM)
        _ref(c, A + "BswMModeCondition/BswMConditionMode", ref(cd["port"]))
        v = _container(_el(c, "SUB-CONTAINERS"), cd["name"] + "_Value", A + "BswMModeCondition/BswMConditionValue")
        bm = _container(_el(v, "SUB-CONTAINERS"), cd["name"] + "_Mode", A + "BswMModeCondition/BswMConditionValue/BswMBswMode")
        _text(_el(bm, "PARAMETER-VALUES"), A + "BswMModeCondition/BswMConditionValue/BswMBswMode/BswMBswRequestedMode", cd["value"])
    for e in b.get("expressions", []):
        c = _container(asubs, e["name"], A + "BswMLogicalExpression")
        _text(_el(c, "PARAMETER-VALUES"), A + "BswMLogicalExpression/BswMLogicalOperator", e["op"], ENUM)
        _refs(c, A + "BswMLogicalExpression/BswMArgumentRef", [ref(x) for x in e["args"]])
    for r in b.get("rules", []):
        c = _container(asubs, r["name"], A + "BswMRule")
        _text(_el(c, "PARAMETER-VALUES"), A + "BswMRule/BswMRuleInitState", r.get("init", "BSWM_UNDEFINED"), ENUM)
        _ref(c, A + "BswMRule/BswMRuleExpressionRef", ref(r["expr"]))
        for k, param in (("true", "BswMRuleTrueActionList"), ("false", "BswMRuleFalseActionList")):
            if r.get(k):
                _ref(c, A + "BswMRule/" + param, ref(r[k]))
    for a in b.get("actions", []):
        c = _container(csubs, a["name"], C + "BswMAction")
        av = _container(_el(c, "SUB-CONTAINERS"), a["name"] + "_Available", C + "BswMAction/BswMAvailableActions")
        avs = _el(av, "SUB-CONTAINERS")
        base = C + "BswMAction/BswMAvailableActions/"
        if a.get("callout"):
            u = _container(avs, a["name"] + "_Callout", base + "BswMUserCallout")
            _text(_el(u, "PARAMETER-VALUES"), base + "BswMUserCallout/BswMUserCalloutFunction", a["callout"])
        elif a.get("timer"):
            t = _container(avs, a["name"] + "_TimerControl", base + "BswMTimerControl")
            tpv = _el(t, "PARAMETER-VALUES")
            _text(tpv, base + "BswMTimerControl/BswMTimerAction", "STOP" if a.get("stop") else "START", ENUM)
            if not a.get("stop"):
                _text(tpv, base + "BswMTimerControl/BswMTimerValue", a["start"], FLOAT)
            _ref(t, base + "BswMTimerControl/BswMTimerRef", ref(a["timer"]))
        else:
            _container(avs, a["name"] + "_GoDown", base + "BswMEcuMGoDownHaltPoll")
    for lst in b.get("lists", []):
        c = _container(csubs, lst["name"], C + "BswMActionList")
        _text(_el(c, "PARAMETER-VALUES"), C + "BswMActionList/BswMActionListExecution", lst["exec"], ENUM)
        its = _el(c, "SUB-CONTAINERS")
        for i, x in enumerate(lst["items"]):
            x = x if isinstance(x, dict) else {"ref": x}
            it = _container(its, "%s_Item%d" % (lst["name"], i), C + "BswMActionList/BswMActionListItem")
            ipv = _el(it, "PARAMETER-VALUES")
            _text(ipv, C + "BswMActionList/BswMActionListItem/BswMActionListItemIndex", x.get("index", i), INT)
            if x.get("abort") is not None:
                _text(ipv, C + "BswMActionList/BswMActionListItem/BswMAbortOnFail", "true" if x["abort"] else "false",
                      "ECUC-BOOLEAN-PARAM-DEF")
            _ref(it, C + "BswMActionList/BswMActionListItem/BswMActionListItemRef", ref(x["ref"]))
    return m


def with_os(text, spec):
    """ARXML text with the Os module of spec in the first package that holds modules (replacing an Os module). With
    spec["spi_irq_priority"], SpiDriver/SpiLabIrqPriority gets that value too (I3: a category 1 IsrSpiDmaRx needs a higher SRPN)."""
    ET.register_namespace("", NS)
    root = ET.fromstring(text)
    if spec.get("spi_irq_priority") is not None:
        for v in root.iter("{%s}ECUC-NUMERICAL-PARAM-VALUE" % NS):
            d = v.find("{%s}DEFINITION-REF" % NS)
            if d is not None and d.text.strip().endswith("/SpiLabIrqPriority"):
                v.find("{%s}VALUE" % NS).text = str(spec["spi_irq_priority"])
    for elements in root.iter("{%s}ELEMENTS" % NS):
        mods = [e for e in elements if e.tag == "{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS]
        if not mods:
            continue
        for e in mods:
            sn = e.find("{%s}SHORT-NAME" % NS)
            if sn is not None and sn.text.strip() in ("Os", "Rte", "EcuM", "BswM"):
                elements.remove(e)
        elements.append(os_module(spec))
        for extra in (rte_module(spec), ecum_module(spec), bswm_module(spec)):
            if extra is not None:
                elements.append(extra)
        break
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def reference_spec():
    return copy.deepcopy(REFERENCE)
