#!/usr/bin/env python3
"""refcfg.py - the reference configuration of a variant set, and the proof that the set can be solved.

    python tools/refcfg.py aurix-2 [--out FILE]     check the set; --out also writes its ARXML

fixture_arxml(vs) is the test fixture moved onto the board of vs (its SPI module, pins, MISO select and
module clock, and on a real board every L9966 RST, SYNC and INT line), everything else kept: build.py test --test-mcu runs the whole suite on a fixture board with it.

The reference configuration is the test fixture tests/config/<flavor>/Mcal.arxml with what the set's
datasheets decide written into it: the SPI pins and their alternate functions, the MISO select, the
SPI module clock, the chip select of each chip, its SPI mode, the fastest SCLK it allows and its shortest
CS times (the fixed facts of the TCAN2451 and the L9966). The fixture's Dio test bus is left out, so its pins are free. A set is solvable when the generator accepts that configuration
and the step 8 wiring check finds nothing. Standard library only.
"""
import copy
import os
import sys
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_config import Gen, read_arxml, spi_wiring_problems, strip_ns  # noqa: E402
from variants import CS_ROLES, VariantError, chip_nets, load_set, pin_by_name, spi_module  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NS = "http://autosar.org/schema/r4.0"
PIN_CONTAINERS = {"sclk": "SpiSclk", "mosi": "SpiMosi", "miso": "SpiMiso",
                  "csTcan": "SpiCsTcan", "csPair": "SpiCsPair", "csC": "SpiCsC"}   # one chip select per chip
# the fixed facts of the chips on a real board (data sheets, see the Requirements page): SPI mode (CPOL << 1 | CPHA),
# the fastest SCLK, the shortest CS-to-SCLK, SCLK-to-CS and CS-high times in ns. The TCAN2451's one SpiExternalDevice
# serves both frame formats, so it takes the two-byte limit (2 MHz; one-byte mode allows 4 MHz).
CHIP_FACTS = {
    "Tcan": {"mode": 0, "sclkMaxHz": 2000000, "csLeadMinNs": 100, "csTrailMinNs": 100, "csIdleMinNs": 50},
    "L9966Pair": {"mode": 1, "sclkMaxHz": 10000000, "csLeadMinNs": 180, "csTrailMinNs": 45, "csIdleMinNs": 400},
    "L9966C": {"mode": 1, "sclkMaxHz": 10000000, "csLeadMinNs": 180, "csTrailMinNs": 45, "csIdleMinNs": 400},
}
# the SpiExternalDevice container of each chip-select role of a board (board.cs key)
DEVICE_OF_ROLE = {"tcan": "Tcan", "l9966Pair": "L9966Pair", "l9966C": "L9966C"}


def fixture_dir(flavor):
    return os.path.join(ROOT, "tests", "config", flavor)


def _short_name(el):
    for c in el:
        if strip_ns(c.tag) == "SHORT-NAME":
            return c.text.strip()
    return None


def _module(root, name):
    for el in root.iter("{%s}ECUC-MODULE-CONFIGURATION-VALUES" % NS):
        if _short_name(el) == name:
            return el
    raise KeyError("module %s" % name)


def _container(module, name):
    for el in module.iter("{%s}ECUC-CONTAINER-VALUE" % NS):
        if _short_name(el) == name:
            return el
    raise KeyError("container %s" % name)


def _remove(module, name):
    """Removes the container called name (any depth) from module."""
    for parent in module.iter():
        for el in list(parent):
            if strip_ns(el.tag) == "ECUC-CONTAINER-VALUE" and _short_name(el) == name:
                parent.remove(el)
                return
    raise KeyError("container %s" % name)


def _set(container, param, value):
    """Sets the VALUE of the parameter whose DEFINITION-REF ends in /param (directly in this container)."""
    for pv in container:
        if strip_ns(pv.tag) != "PARAMETER-VALUES":
            continue
        for p in pv:
            ref = p.find("{%s}DEFINITION-REF" % NS)
            if ref is not None and ref.text.strip().endswith("/" + param):
                p.find("{%s}VALUE" % NS).text = str(value)
                return
    raise KeyError("%s/%s" % (_short_name(container), param))


def device_values(chip, cs):
    """ARXML values of one SpiExternalDevice for a chip (a dict of CHIP_FACTS) on chip select cs."""
    mode = chip.get("mode", 0)
    return {
        "SpiBaudrate": chip["sclkMaxHz"],
        "SpiCsIdentifier": "CS%d" % cs,
        "SpiCsPolarity": "LOW",
        "SpiDataShiftEdge": "LEADING" if mode & 1 else "TRAILING",
        "SpiShiftClockIdleLevel": "HIGH" if mode >> 1 else "LOW",
        "SpiEnableCs": "true",
        "SpiTimeClk2Cs": "%dE-9" % chip["csTrailMinNs"],
        "SpiLabTimeCs2ClkNs": chip["csLeadMinNs"],
        "SpiLabTimeCsIdleNs": chip["csIdleMinNs"],
    }


def _fit_mcu(root, vs):
    """Moves the fixture configuration root onto the MCU board of vs: the SPI pins and their alternate functions,
    the SPI module (SpiLabModule and each device's SpiHwUnit), the MISO select and the module clock."""
    mcu, fl = vs["mcu"], vs["flavor"]
    port = _module(root, "Port")
    for sig, cname in PIN_CONTAINERS.items():
        c = _container(port, cname)
        _set(c, "PortPinId", pin_by_name(fl, mcu["pins"][sig]["pin"]))
        if sig != "miso":
            for param in ("PortPinMode", "PortPinInitialMode"):
                _set(c, param, "PORT_PIN_MODE_ALT%d" % mcu["pins"][sig]["alt"])
    spi = _module(root, "Spi")
    drv = _container(spi, "SpiDriver")
    _set(drv, "SpiLabModule", spi_module(mcu))
    _set(drv, "SpiLabMisoSelect", mcu["pins"]["miso"]["select"])
    _set(drv, "SpiLabModuleClockHz", mcu["spiClockHz"])
    _set(drv, "SpiLabIrqPriority", 10)
    _set(drv, "SpiLabDmaEnable", "true")
    _set(drv, "SpiLabDmaTxChannel", 4)
    _set(drv, "SpiLabDmaRxChannel", 5)
    for cname in DEVICE_OF_ROLE.values():
        _set(_container(spi, cname), "SpiHwUnit", mcu["spiUnit"])
    for role, _ in CS_ROLES:   # each chip's device on the wire line of its CS output
        _set(_container(spi, DEVICE_OF_ROLE[role]), "SpiCsIdentifier", "CS%d" % mcu["board"]["csLines"][role])
    _fit_side_pins(root, vs)


def _fit_side_pins(root, vs):
    """Gives every side line of the board a PortPin and a DioChannel, built from the fixture's L9966RstAB (an output
    starting low: RST and SYNC) and L9966IntA (an input without a pull: INT). One PortPin per distinct pin, so chips
    sharing a RST pin share it. Each channel goes to the DioPort of its pin's port: one the fixture already has (such as
    the LED's P00), else a new one made from the fixture's L9966Port."""
    fl = vs["flavor"]
    port, dio = _module(root, "Port"), _module(root, "Dio")
    out_pin, in_pin = _container(port, "L9966RstAB"), _container(port, "L9966IntA")
    pins_parent = next(p for p in port.iter() if out_pin in list(p))
    for c in (out_pin, in_pin):
        pins_parent.remove(c)
    for c in list(pins_parent):   # the other L9966 pins of the fixture (a board with more chips than the first)
        if strip_ns(c.tag) == "ECUC-CONTAINER-VALUE" and (_short_name(c) or "").startswith(("L9966", "TcanNint")):
            pins_parent.remove(c)
    dport = _container(dio, "L9966Port")
    parent = next(p for p in dio.iter() if dport in list(p))
    at = list(parent).index(dport)
    parent.remove(dport)
    subs = _subs(dport)
    chans = {_short_name(c): c for c in list(subs)}
    out_chan, in_chan = chans["L9966RstAB"], chans["L9966IntA"]
    for c in list(subs):
        subs.remove(c)
    made, done = 0, set()
    for net, pin, kind, _ in chip_nets(vs["mcu"]):
        if pin in done or pin == "ESR0":   # ESR0 is no pin of the Port driver
            continue   # chips sharing a pin share its PortPin and its channel
        done.add(pin)
        pid = pin_by_name(fl, pin)
        name = "TcanNint" if net == "TCAN_nINT" else "L9966" + {
            "RST": "Rst" + net[len("L9966_RST_"):], "SYNC": "Sync", "INT": "Int" + net[len("L9966_INT_"):]}[kind]
        for tmpl, target in ((out_pin if kind != "INT" else in_pin, pins_parent), (out_chan if kind != "INT" else in_chan, None)):
            c = copy.deepcopy(tmpl)
            next(e for e in c if strip_ns(e.tag) == "SHORT-NAME").text = name
            if target is not None:
                _set(c, "PortPinId", pid)
                target.append(c)
                continue
            _set(c, "DioChannelId", pid % 16)
            home = next((h for h in parent if strip_ns(h.tag) == "ECUC-CONTAINER-VALUE" and _get(h, "DioPortId") == str(pid // 16)), None)
            if home is None:
                home = copy.deepcopy(dport)
                for e in list(_subs(home)):
                    _subs(home).remove(e)
                next(e for e in home if strip_ns(e.tag) == "SHORT-NAME").text = "L9966Port%d" % (pid // 16)
                _set(home, "DioPortId", pid // 16)
                parent.insert(at + made, home)
                made += 1
            _subs(home).append(c)


def _subs(container):
    """The SUB-CONTAINERS element of container."""
    return next(c for c in container if strip_ns(c.tag) == "SUB-CONTAINERS")


def _get(container, param):
    """The VALUE text of the parameter whose DEFINITION-REF ends in /param (directly in this container), or None."""
    for pv in container:
        if strip_ns(pv.tag) != "PARAMETER-VALUES":
            continue
        for p in pv:
            ref = p.find("{%s}DEFINITION-REF" % NS)
            if ref is not None and ref.text.strip().endswith("/" + param):
                return p.find("{%s}VALUE" % NS).text.strip()
    return None


def _xml(root):
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def fixture_arxml(vs):
    """ARXML text of the test fixture moved onto the MCU board of vs; the chips stay those of the fixture."""
    ET.register_namespace("", NS)
    root = ET.parse(os.path.join(fixture_dir(vs["flavor"]), "Mcal.arxml")).getroot()
    _fit_mcu(root, vs)
    return _xml(root)


COMMS_SEQUENCES = ("TcanSeq", "PairSeq", "CSeq", "PairBurstSeq")   # the sequences of tools/traffic.py: app/Comms.c ends each in Comms_End_<name>


def with_comms_notifications(text):
    """ARXML text with SpiSeqEndNotification = Comms_End_<name> on each traffic sequence (app/Comms.h): the configuration the
    application runs on. The test fixture names its own notifications on some of them, so they are replaced."""
    ET.register_namespace("", NS)
    root = ET.fromstring(text)
    spi = _module(root, "Spi")
    for name in COMMS_SEQUENCES:
        seq = _container(spi, name)
        try:
            _set(seq, "SpiSeqEndNotification", "Comms_End_" + name)
            continue
        except KeyError:
            pass
        params = next(c for c in seq if strip_ns(c.tag) == "PARAMETER-VALUES")
        p = ET.SubElement(params, "{%s}ECUC-TEXTUAL-PARAM-VALUE" % NS)
        d = ET.SubElement(p, "{%s}DEFINITION-REF" % NS)
        d.set("DEST", "ECUC-FUNCTION-NAME-DEF")
        d.text = "/AUTOSAR/EcucDefs/Spi/SpiDriver/SpiSequence/SpiSeqEndNotification"
        ET.SubElement(p, "{%s}VALUE" % NS).text = "Comms_End_" + name
    return _xml(root)


def app_arxml(vs):
    """ARXML text of the configuration the reference application runs on: the test fixture moved onto the board of vs, with the
    traffic sequences' end notifications of app/Comms.c (build.py run --ref, step 18 --ref)."""
    return with_comms_notifications(fixture_arxml(vs))


OS_APP_GPT_KEEP = "Task10ms"   # the fixture's other Gpt channels are the tests' (Test_* notifications), and STM1_CMP0 is the OS counter's


def os_app_arxml(vs, spec=None):
    """ARXML text of the configuration the reference application on the OS runs on (integration lab, I1: build.py --os --ref, steps 19
    and 20 --ref): the reference application's configuration without the tests' Gpt channels, plus the Os module of spec (default:
    tools/oscfg.py REFERENCE)."""
    from oscfg import reference_spec, with_os
    ET.register_namespace("", NS)
    root = ET.fromstring(app_arxml(vs))
    gpt = _module(root, "Gpt")
    for c in [c for c in gpt.iter("{%s}ECUC-CONTAINER-VALUE" % NS) if _get(c, "GptChannelId") is not None]:
        if _short_name(c) != OS_APP_GPT_KEEP:
            _remove(gpt, _short_name(c))
    # I6: the fixture's Sense input (P00.8, pull-down) is the ignition, KL15, of the application on the OS (app/os/Modes.h)
    for mod in ("Port", "Dio"):
        for c in _module(root, mod).iter("{%s}ECUC-CONTAINER-VALUE" % NS):
            if _short_name(c) == "Sense":
                c.find("{%s}SHORT-NAME" % NS).text = "Kl15"
    return with_os(_xml(root), spec or reference_spec())


def reference_arxml(vs):
    """ARXML text of the reference configuration of variant set vs (from variants.load_set)."""
    ET.register_namespace("", NS)
    tree = ET.parse(os.path.join(fixture_dir(vs["flavor"]), "Mcal.arxml"))
    root = tree.getroot()
    mcu = vs["mcu"]
    port = _module(root, "Port")
    # the fixture's Dio test bus is not part of an application configuration: its pins are free for SPI
    _remove(port, "PortContainer_Bus")
    _remove(_module(root, "Dio"), "BusPort")
    _fit_mcu(root, vs)
    spi = _module(root, "Spi")
    for role, _ in CS_ROLES:   # the chips come from their fixed facts, not from variant files
        cname = DEVICE_OF_ROLE[role]
        for param, value in device_values(CHIP_FACTS[cname], mcu["board"]["csLines"][role]).items():
            _set(_container(spi, cname), param, value)
    return _xml(root)


def solve(vs):
    """Problems of the reference configuration of vs: generator errors and step 8 wiring problems.
    An empty list means the set is solvable."""
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "Mcal.arxml")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(reference_arxml(vs))
        g = Gen(vs["flavor"], path, os.path.join(fixture_dir(vs["flavor"]), "board.json"), None, vs)
        g.run()
        if g.errors:
            return list(g.errors)
        return spi_wiring_problems(read_arxml(path), vs)


def main(argv):
    if not argv or argv[0].startswith("-"):
        print(__doc__.strip())
        return 2
    try:
        vs = load_set(argv[0])
    except VariantError as e:
        print("ERROR " + str(e).replace("\n", "\nERROR "))
        return 1
    if "--out" in argv[1:]:
        out = argv[argv.index("--out") + 1]
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write(reference_arxml(vs))
        print("wrote %s" % out)
    problems = solve(vs)
    for p in problems:
        print("PROBLEM " + p)
    print("%s: %s" % (vs["name"], "not solvable" if problems else "solvable"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
