"""oscfg.py - the Os module of an ARXML configuration (integration lab, I1): build it, and the reference one.

    os_module(spec) -> ET element ECUC-MODULE-CONFIGURATION-VALUES "Os"
    with_os(text, spec) -> ARXML text with that module added (a module named Os already there is replaced)

spec = {"counter": {...}, "tasks": [...], "alarms": [...], "isrs": [...]} with the parameter values by their short names
(docs/2026-12-22-integration-lab-design.md §7). REFERENCE is the reference application's OS: Ctrl in a 5 ms task, Comms and
DoorLock in a 10 ms task, Diag in a 100 ms task, rate-monotonic priorities, alarms 1, 2 and 3 ticks apart, and an OsIsr for
the Spi driver's end-of-job interrupt (DMA channel 5 in DMA mode, as the reference configuration). Standard library only.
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
}

COUNTER = {"name": "SystemTimer", "OsCounterType": "HARDWARE", "OsSecondsPerTick": "0.001", "OsCounterMaxAllowedValue": 65535,
           "OsCounterTicksPerBase": 1, "OsCounterMinCycle": 1, "OsCounterLabHwChannel": "STM1_CMP0", "OsCounterLabIsrPriority": 50}

REFERENCE = {
    "counter": COUNTER,
    "tasks": [
        {"name": "Task_5ms", "OsTaskPriority": 30, "OsTaskSchedule": "FULL", "OsTaskActivation": 1},
        {"name": "Task_10ms", "OsTaskPriority": 20, "OsTaskSchedule": "FULL", "OsTaskActivation": 1},
        {"name": "Task_100ms", "OsTaskPriority": 10, "OsTaskSchedule": "FULL", "OsTaskActivation": 1},
    ],
    "alarms": [
        {"name": "Alarm_5ms", "task": "Task_5ms", "OsAlarmAlarmTime": 1, "OsAlarmCycleTime": 5},
        {"name": "Alarm_10ms", "task": "Task_10ms", "OsAlarmAlarmTime": 2, "OsAlarmCycleTime": 10},
        {"name": "Alarm_100ms", "task": "Task_100ms", "OsAlarmAlarmTime": 3, "OsAlarmCycleTime": 100},
    ],
    "isrs": [
        {"name": "IsrSpiDmaRx", "OsIsrCategory": "CATEGORY_2", "OsIsrLabSource": "DMA_CH5", "OsIsrLabPriority": 10},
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
    rv = _el(c, "REFERENCE-VALUES")
    r = _el(rv, "ECUC-REFERENCE-VALUE")
    _el(r, "DEFINITION-REF", definition, DEST="ECUC-REFERENCE-DEF")
    _el(r, "VALUE-REF", target, DEST="ECUC-CONTAINER-VALUE")


def os_module(spec):
    ET.register_namespace("", NS)
    m = ET.Element("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS)
    _el(m, "SHORT-NAME", "Os")
    _el(m, "DEFINITION-REF", STD, DEST="ECUC-MODULE-DEF")
    conts = _el(m, "CONTAINERS")
    counter = spec.get("counter")
    if counter is not None:
        c = _container(conts, counter["name"], STD + "/OsCounter")
        _params(c, "OsCounter", counter)
    for t in spec.get("tasks", []):
        c = _container(conts, t["name"], STD + "/OsTask")
        _params(c, "OsTask", t)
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
    return m


def with_os(text, spec):
    """ARXML text with the Os module of spec in the first package that holds modules (replacing an Os module)."""
    ET.register_namespace("", NS)
    root = ET.fromstring(text)
    for elements in root.iter("{%s}ELEMENTS" % NS):
        mods = [e for e in elements if e.tag == "{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS]
        if not mods:
            continue
        for e in mods:
            sn = e.find("{%s}SHORT-NAME" % NS)
            if sn is not None and sn.text.strip() == "Os":
                elements.remove(e)
        elements.append(os_module(spec))
        break
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def reference_spec():
    return copy.deepcopy(REFERENCE)
