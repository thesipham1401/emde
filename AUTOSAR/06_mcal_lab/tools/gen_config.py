#!/usr/bin/env python3
"""gen_config.py - EcuC ARXML (Mcu, Port, Dio, Gpt, Spi) + board.json -> C configuration files.

Usage:
    python tools/gen_config.py --flavor aurix --arxml config/aurix/Mcal.arxml \
        --board config/aurix/board.json --out build/aurix/gen/app [--variant aurix-1]

--variant also writes Bench_Cfg.c|h: the SPI chips and board wiring of that variant set (devices/*.json; board.json's tcanWatchdogJumper, default true, is
the lab board's TCAN2451 watchdog jumper), and
on AURIX Chip_Cfg.c: the pins and alternate functions of the MCU on the board. With a real MCU (an MCU
variant with a chip), the Port configuration is checked against the chip's pin table.

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
and no file is written. Standard library only.
"""
import argparse
import json
import os
import re
import sys
import xml.etree.ElementTree as ET

import pintable  # noqa: E402
from variants import AURIX_PORTS, VariantError, bench_c, bench_h, chip_nets, cs_keys, load_set, max_alt, pin_by_name, spi_module

# ----------------------------------------------------------------------------- flavour data
GPT_HW = {
    "aurix": ["STM0_CMP0", "STM0_CMP1", "STM1_CMP0", "STM1_CMP1"],
    "spc58": ["PIT_CH0", "PIT_CH1", "PIT_CH2", "PIT_CH3"],
}
TOLERANCE = 0.005   # PLL target frequency must be reached within +/- 0.5 %
SPI_IB_POOL = 64    # IB buffer elements in the driver (SPI_LAB_IB_POOL in Spi.h)
SPI_LAB_DMA_MAX_FRAMES = 64   # frames one job may have in DMA mode (the staging tables of Mcal_Hw.h SPI_LAB_DMA_MAX_FRAMES)
SPI_MAX_TABLE = 16  # SpiChannel / SpiJob / SpiSequence containers the driver's tables hold (SPI_LAB_MAX_* in reference/Spi.c)
SPC58_NO_SPI = "SPC58 has no SPI steps"
SPC58_NO_OS = "SPC58 has no OS: the integration lab (steps 19 and up) is AURIX only"
# the interrupt sources of the AURIX model, by their lab names (OsIsrLabSource): the order of Irq_SourceType in vmcu/aurix/regs.h
IRQ_NAMES = (["STM%d_SR%d" % (i // 2, i % 2) for i in range(4)] +
             ["QSPI%d_%s" % (m, k) for m in range(4) for k in ("TX", "RX", "PT", "ERR")] + ["DMA_CH%d" % n for n in range(16)])
OS_MAX = {"OsTask": 32, "OsAlarm": 32, "OsIsr": 32, "OsResource": 30}
# the exclusive areas of the application on the OS (app/os/Runnables.c, integration lab I2) and the RTE mechanisms the lab implements
RTE_EXCLUSIVE_AREAS = ("EA_DiagData", "EA_Sample")
RTE_EA_MECHANISMS = ("ALL_INTERRUPT_BLOCKING", "OS_INTERRUPT_BLOCKING", "OS_RESOURCE", "COOPERATIVE_RUNNABLE_PLACEMENT")
# I4: the init functions the lab's EcuM can call (ecum/EcuM.h): EcuMModuleID.EcuMModuleService -> EcuMModuleParameter
ECUM_ITEMS = {
    "Det.Init": "VOID", "Mcu.Init": "POSTBUILD_PTR", "Mcu.InitClock": "VOID", "Mcu.WaitPllLocked": "VOID",
    "Mcu.DistributePllClock": "VOID", "Port.Init": "POSTBUILD_PTR", "Gpt.Init": "POSTBUILD_PTR", "Spi.Init": "POSTBUILD_PTR",
    "DoorLock.Init": "VOID", "Comms.Init": "VOID", "Rte.Start": "VOID",
}
ECUM_PARAMETERS = ("VOID", "NULL_PTR", "POSTBUILD_PTR")
# I6: the reduced BswM (bswm/BswM.h)
BSWM_CALLOUTS = {"Comms_Start": "BswM_Lab_Comms_Start", "Comms_Stop": "BswM_Lab_Comms_Stop"}   # BswMUserCalloutFunction -> C
BSWM_ECUM_STATES = ("STARTUP", "RUN", "POST_RUN", "SHUTDOWN")
BSWM_TIMER_MODES = ("STOPPED", "STARTED", "EXPIRED")
BSWM_SOURCES = ("BswMEcuMIndication", "BswMGenericRequest", "BswMLabTimerSource")
BSWM_ACTIONS = ("BswMUserCallout", "BswMTimerControl", "BswMEcuMGoDownHaltPoll")
BSWM_LIMITS = {"BswMModeRequestPort": 16, "BswMRule": 32, "BswMTimer": 8}   # bswm/BswM.c tables
# the init lists, by their container definitions (EcuMLabDriverInitListTwo: the lab's stand-in for BswM's start-up after StartOS)
ECUM_LISTS = (("Zero", "EcuMDriverInitListZero"), ("One", "EcuMDriverInitListOne"), ("Two", "EcuMLabDriverInitListTwo"))
# without an EcuM module: the order main_os.c had before I4, everything before StartOS
ECUM_DEFAULT = {"Zero": ["Det.Init"], "One": ["Mcu.Init", "Mcu.InitClock", "Mcu.WaitPllLocked", "Mcu.DistributePllClock", "Port.Init",
                                              "DoorLock.Init", "Gpt.Init", "Rte.Start", "Spi.Init", "Comms.Init"], "Two": []}
C_IDENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")   # the generator refuses a Spi module in an SPC58 configuration


def pin_name(flavor, pin):
    if flavor == "aurix":
        return "P%02d.%d" % (pin // 16, pin % 16)
    return "P%s%d" % (chr(ord("A") + pin // 16), pin % 16)


def pin_valid(flavor, pin):
    if flavor == "aurix":
        return 0 <= pin and pin // 16 in AURIX_PORTS
    return 0 <= pin < 128


def port_valid(flavor, port):
    return port in AURIX_PORTS if flavor == "aurix" else 0 <= port <= 7


# ----------------------------------------------------------------------------- PLL search
def pll_aurix(target):
    """fPLL = 20 MHz * (NDIV+1) / ((PDIV+1) * (K2DIV+1)), VCO = 20 MHz * (NDIV+1) / (PDIV+1) in 400..800 MHz."""
    best = None
    for pdiv in range(0, 8):
        for ndiv in range(0, 128):
            vco = 20e6 * (ndiv + 1) / (pdiv + 1)
            if not 400e6 <= vco <= 800e6:
                continue
            for k2 in range(0, 8):
                f = vco / (k2 + 1)
                err = abs(f - target) / target
                if best is None or err < best[0]:
                    best = (err, {"Ndiv": ndiv, "Pdiv": pdiv, "K2div": k2}, int(round(f)))
    return best


def pll_spc58(target):
    """fPHI = 40 MHz * MFD / (PREDIV * RFDPHI), VCO = 40 MHz * MFD / PREDIV in 600..1200 MHz."""
    best = None
    for prediv in range(1, 8):
        for mfd in range(8, 128):
            vco = 40e6 * mfd / prediv
            if not 600e6 <= vco <= 1200e6:
                continue
            for rfd in range(1, 64):
                f = vco / rfd
                err = abs(f - target) / target
                if best is None or err < best[0]:
                    best = (err, {"Prediv": prediv, "Mfd": mfd, "Rfdphi": rfd}, int(round(f)))
    return best


# ----------------------------------------------------------------------------- ARXML reading
class Container:
    def __init__(self, name, definition, path):
        self.name = name
        self.definition = definition   # last element of DEFINITION-REF
        self.path = path
        self.params = {}               # parameter name -> list of string values
        self.refs = {}                 # reference name -> list of target paths
        self.subs = []

    def has(self, param):
        return param in self.params

    def value(self, param):
        return self.params[param][0]

    def values(self, param):
        return self.params.get(param, [])

    def children(self, definition):
        return [c for c in self.subs if c.definition == definition]


def strip_ns(tag):
    return tag.split("}", 1)[-1]


def child(el, name):
    for c in el:
        if strip_ns(c.tag) == name:
            return c
    return None


def children(el, name):
    return [c for c in el if strip_ns(c.tag) == name]


def read_container(el, parent_path):
    name = child(el, "SHORT-NAME").text.strip()
    definition = child(el, "DEFINITION-REF").text.strip().split("/")[-1]
    c = Container(name, definition, parent_path + "/" + name)
    pv = child(el, "PARAMETER-VALUES")
    if pv is not None:
        for p in pv:
            pname = child(p, "DEFINITION-REF").text.strip().split("/")[-1]
            v = child(p, "VALUE")
            c.params.setdefault(pname, []).append("" if v is None or v.text is None else v.text.strip())
    rv = child(el, "REFERENCE-VALUES")
    if rv is not None:
        for r in rv:
            rname = child(r, "DEFINITION-REF").text.strip().split("/")[-1]
            v = child(r, "VALUE-REF")
            c.refs.setdefault(rname, []).append("" if v is None or v.text is None else v.text.strip())
    subs = child(el, "SUB-CONTAINERS")
    if subs is not None:
        for s in children(subs, "ECUC-CONTAINER-VALUE"):
            c.subs.append(read_container(s, c.path))
    return c


def read_arxml(path):
    root = ET.parse(path).getroot()
    modules = {}
    for pkg in root.iter():
        if strip_ns(pkg.tag) != "AR-PACKAGE":
            continue
        pkg_name = child(pkg, "SHORT-NAME").text.strip()
        elements = child(pkg, "ELEMENTS")
        if elements is None:
            continue
        for mod in children(elements, "ECUC-MODULE-CONFIGURATION-VALUES"):
            mname = child(mod, "SHORT-NAME").text.strip()
            top = Container(mname, mname, "/" + pkg_name + "/" + mname)
            conts = child(mod, "CONTAINERS")
            if conts is not None:
                for c in children(conts, "ECUC-CONTAINER-VALUE"):
                    top.subs.append(read_container(c, top.path))
            modules[mname] = top
    return modules


def walk(c, definition):
    """All containers below c (any depth) with the given definition."""
    found = []
    for s in c.subs:
        if s.definition == definition:
            found.append(s)
        found.extend(walk(s, definition))
    return found


# ----------------------------------------------------------------------------- SPI wiring (exercise step 8)
def spi_outputs(mcu):
    """The mcu.pins keys of the SPI outputs step 8 checks: SCLK, MOSI and the three chips' chip-select roles csTcan, csPair, csC."""
    return ("sclk", "mosi") + cs_keys(mcu)


def spi_wiring_problems(modules, vs):
    """The configuration against the board of a variant set: every SPI output pin in its alternate
    function, MISO an input, SpiLabModule, SpiLabMisoSelect and SpiLabModuleClockHz as the MCU variant needs,
    SpiLabIrqPriority set (1..255), SpiLabDmaEnable true or false, SpiLabDmaTxChannel and SpiLabDmaRxChannel 0..15 and different.
    Returns a list of problems (empty if the configuration fits)."""
    mcu = vs["mcu"]
    fl, pins = mcu["flavor"], mcu["pins"]
    problems = []
    port_pins = {}
    if "Port" in modules:
        for c in walk(modules["Port"], "PortPin"):
            if c.has("PortPinId"):
                try:
                    port_pins[int(c.value("PortPinId"), 0)] = c
                except ValueError:
                    problems.append("%s/PortPinId: '%s' is not a number" % (c.path, c.value("PortPinId")))

    def first(c, param):
        return c.values(param)[0] if c.values(param) else "(not set)"

    for sig in spi_outputs(mcu) + ("miso",):
        name = pins[sig]["pin"]
        pid = pin_by_name(fl, name)
        what = "%s pin %s (PortPinId %d)" % (sig.upper(), name, pid)
        c = port_pins.get(pid)
        if c is None:
            problems.append("%s: no PortPin configures it" % what)
            continue
        if sig == "miso":
            want_dir, want_mode = "PORT_PIN_IN", "PORT_PIN_MODE_DIO"
        else:
            want_dir, want_mode = "PORT_PIN_OUT", "PORT_PIN_MODE_ALT%d" % pins[sig]["alt"]
        if first(c, "PortPinDirection") != want_dir:
            problems.append("%s: PortPinDirection is %s, the board needs %s" % (c.path, first(c, "PortPinDirection"), want_dir))
        if first(c, "PortPinInitialMode") != want_mode:
            problems.append("%s: PortPinInitialMode is %s, %s needs %s" % (c.path, first(c, "PortPinInitialMode"), what, want_mode))
    drivers = walk(modules["Spi"], "SpiDriver") if "Spi" in modules else []
    if not drivers:
        problems.append("Spi/SpiDriver: missing")
        return problems
    drv = drivers[0]
    for param, want in (("SpiLabModule", spi_module(mcu)), ("SpiLabMisoSelect", pins["miso"]["select"]),
                        ("SpiLabModuleClockHz", mcu["spiClockHz"])):
        got = first(drv, param)
        if got != str(want):
            problems.append("%s/%s: %s, %s needs %d" % (drv.path, param, got, mcu["name"], want))
    prio = first(drv, "SpiLabIrqPriority")
    try:
        ok = 1 <= int(prio, 0) <= 255
    except ValueError:
        ok = False
    if not ok:
        problems.append("%s/SpiLabIrqPriority: %s, needs an interrupt priority 1..255 (the SRPN of the RX request)" % (drv.path, prio))
    dma_en = first(drv, "SpiLabDmaEnable")
    if dma_en.lower() not in ("true", "false", "1", "0"):
        problems.append("%s/SpiLabDmaEnable: %s, needs true or false" % (drv.path, dma_en))
    dma_ch = {}
    for param in ("SpiLabDmaTxChannel", "SpiLabDmaRxChannel"):
        v = first(drv, param)
        try:
            n = int(v, 0)
            ok = 0 <= n <= 15
        except ValueError:
            ok = False
        if ok:
            dma_ch[param] = n
        else:
            problems.append("%s/%s: %s, needs a DMA channel 0..15" % (drv.path, param, v))
    if len(dma_ch) == 2 and dma_ch["SpiLabDmaTxChannel"] == dma_ch["SpiLabDmaRxChannel"]:
        problems.append("%s/SpiLabDmaRxChannel: %d, the same channel as SpiLabDmaTxChannel (they must differ)" % (drv.path, dma_ch["SpiLabDmaRxChannel"]))
    return problems + side_pin_problems(modules, port_pins, mcu)


def side_pin_problems(modules, port_pins, mcu):
    """Step 8 on a real board, every side line of the L9966 chips and the TCAN2451's nINT (checked like an INT line;
    its nRST goes to ESR0 and needs no pin): each RST net (a shared pin is one net) and the SYNC
    net are Dio outputs that start low (the chips stay in reset until a driver releases them; SYNC idles low), each
    INT net a Dio input without a pull (the board has the pull-up). Each line also needs a DioChannel."""
    fl, problems = mcu["flavor"], []
    channels = set()
    if "Dio" in modules:
        for pc in walk(modules["Dio"], "DioPort"):
            for cc in pc.children("DioChannel"):
                try:
                    channels.add(int(pc.value("DioPortId"), 0) * 16 + int(cc.value("DioChannelId"), 0))
                except (ValueError, AttributeError, KeyError):
                    pass   # the generator reports these
    nets = chip_nets(mcu)
    for name, pin, kind, _ in nets:
        if pin == "ESR0":
            continue   # the TCAN2451's nRST goes to the MCU reset input, which is no pin of the Port driver
        pid = pin_by_name(fl, pin)
        what = "%s pin %s (PortPinId %d)" % (name, pin, pid)
        c = port_pins.get(pid)
        if c is None:
            problems.append("%s: no PortPin configures it (Board §4, Other chips)" % what)
            continue
        out = kind in ("RST", "SYNC")
        want = [("PortPinDirection", "PORT_PIN_OUT" if out else "PORT_PIN_IN", "PORT_PIN_IN"),
                ("PortPinInitialMode", "PORT_PIN_MODE_DIO", "(not set)")]
        want.append(("PortPinLevelValue", "PORT_PIN_LEVEL_LOW", "(not set)") if out else ("PortPinPull", "NONE", "NONE"))
        for param, need, default in want:
            got = (c.values(param) or [default])[0]
            if got != need:
                problems.append("%s: %s is %s, %s needs %s%s" % (c.path, param, got, what, need, {
                    "PortPinLevelValue": " (the chips stay in reset until a driver releases them)" if kind == "RST" else
                                         " (SYNC idles low: a rising edge can start the chips' sequencers)",
                    "PortPinPull": " (the board has a 10 kOhm pull-up)"}.get(param, "")))
        if pid not in channels:
            problems.append("%s: no DioChannel %s it (DioPortId %d, DioChannelId %d)" % (
                what, "drives" if out else "reads", pid // 16, pid % 16))
    return problems


# ----------------------------------------------------------------------------- generator
class Gen:
    def __init__(self, flavor, arxml, board, variant=None, vs=None):
        """variant: the variant set spec, which also writes Bench_Cfg.c; vs: an already loaded set to check the
        configuration against (the pin capabilities of its chip) without writing the bench (refcfg.solve)."""
        self.preset = vs
        self.flavor = flavor
        self.arxml = arxml
        self.board_path = board
        self.variant = variant
        self.errors = []
        self.files = {}
        self.wd_jumper = True   # board.json tcanWatchdogJumper

    def error(self, path, msg):
        self.errors.append("ERROR %s: %s" % (path, msg))

    def need(self, c, param):
        if not c.has(param) or c.value(param) == "":
            self.error(c.path + "/" + param, "missing parameter %s" % param)
            return None
        return c.value(param)

    def need_int(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        try:
            return int(v, 0)
        except ValueError:
            self.error(c.path + "/" + param, "%s must be an integer, got '%s'" % (param, v))
            return None

    def header(self, name):
        return "/* %s - generated by tools/gen_config.py from %s. Do not edit. */\n" % (
            name, os.path.basename(self.arxml))

    # ---------------------------------------------------------------- Mcu
    def gen_mcu(self, mod):
        settings = []
        for c in walk(mod, "McuClockSettingConfig"):
            sid = self.need_int(c, "McuClockSettingId")
            target = self.need_int(c, "McuTargetFrequency")
            div = self.need_int(c, "McuTimerClockDivider")
            if None in (sid, target, div):
                continue
            lo, hi = (1, 15) if self.flavor == "aurix" else (1, 16)
            if not lo <= div <= hi:
                self.error(c.path + "/McuTimerClockDivider", "divider %d is outside %d..%d" % (div, lo, hi))
                continue
            best = pll_aurix(target) if self.flavor == "aurix" else pll_spc58(target)
            if best is None or best[0] > TOLERANCE:
                near = "" if best is None else " (nearest: %d Hz)" % best[2]
                self.error(c.path + "/McuTargetFrequency",
                           "the PLL cannot reach %d Hz within 0.5 %% using legal divider values%s" % (target, near))
                continue
            settings.append({"name": c.name, "path": c.path, "id": sid, "sys": best[2],
                             "timer": best[2] // div, "div": div, "regs": best[1]})
        settings.sort(key=lambda s: s["id"])
        ids = [s["id"] for s in settings]
        for i, s in enumerate(settings):
            if ids.count(s["id"]) > 1:
                self.error(s["path"] + "/McuClockSettingId", "duplicate McuClockSettingId %d" % s["id"])
            elif s["id"] != i:
                self.error(s["path"] + "/McuClockSettingId",
                           "McuClockSettingId values must be 0..%d without gaps (they index the table)" % (len(settings) - 1))
        self.mcu = settings
        h = self.header("Mcu_Cfg.h") + "#ifndef MCU_CFG_H\n#define MCU_CFG_H\n\n"
        for s in settings:
            h += "#define McuConf_McuClockSettingConfig_%s ((Mcu_ClockType)%du)   /* %d Hz, timer %d Hz */\n" % (
                s["name"], s["id"], s["sys"], s["timer"])
        h += "\nextern const Mcu_ConfigType Mcu_Config;\n\n#endif\n"
        c = self.header("Mcu_PBcfg.c") + '#include "Mcu.h"\n\nstatic const Mcu_ClockSettingConfigType Mcu_ClockSettings[] = {\n'
        for s in settings:
            r = s["regs"]
            if self.flavor == "aurix":
                enc = "%du, %du, %du, %du" % (r["Ndiv"], r["Pdiv"], r["K2div"], s["div"])
                note = "Ndiv, Pdiv, K2div, StmDiv"
            else:
                enc = "%du, %du, %du, %du" % (r["Prediv"], r["Mfd"], r["Rfdphi"], s["div"])
                note = "Prediv, Mfd, Rfdphi, PerDiv"
            c += "    { %du, %du, %du, %s },   /* %s: id, SystemClockHz, TimerClockHz, %s */\n" % (
                s["id"], s["sys"], s["timer"], enc, s["name"], note)
        c += "};\n\nconst Mcu_ConfigType Mcu_Config = { Mcu_ClockSettings, %du };\n" % len(settings)
        self.files["Mcu_Cfg.h"] = h
        self.files["Mcu_PBcfg.c"] = c

    # ---------------------------------------------------------------- Port
    def mode_value(self, path, text):
        if text == "PORT_PIN_MODE_DIO":
            return 0
        if text.startswith("PORT_PIN_MODE_ALT"):
            try:
                n = int(text[len("PORT_PIN_MODE_ALT"):])
                if 1 <= n <= 15:
                    return n
            except ValueError:
                pass
        self.error(path, "unknown mode '%s' (PORT_PIN_MODE_DIO or PORT_PIN_MODE_ALT1..ALT15)" % text)
        return None

    def gen_port(self, mod):
        pins = []
        seen = {}
        for c in walk(mod, "PortPin"):
            pid = self.need_int(c, "PortPinId")
            direction = self.need(c, "PortPinDirection")
            init_mode = self.need(c, "PortPinInitialMode")
            if None in (pid, direction, init_mode):
                continue
            ok = True
            if pid in seen:
                self.error(c.path + "/PortPinId", "duplicate PortPinId %d (also used by %s)" % (pid, seen[pid]))
                ok = False
            seen.setdefault(pid, c.path)
            if not pin_valid(self.flavor, pid):
                self.error(c.path + "/PortPinId", "pin %d does not exist on this %s (lab pin ID = port * 16 + pin)" % (pid, self.flavor))
                continue
            if self.chip and pintable.row(self.chip, pin_name(self.flavor, pid)) is None:
                t = pintable.load(self.chip)
                self.error(c.path + "/PortPinId", "%s (PortPinId %d) does not exist on the %s %s (devices/mcu/pins/%s.json)" % (
                    pin_name(self.flavor, pid), pid, t["doc"].split()[0], t["package"], self.chip))
                continue
            if direction not in ("PORT_PIN_IN", "PORT_PIN_OUT"):
                self.error(c.path + "/PortPinDirection", "must be PORT_PIN_IN or PORT_PIN_OUT, got '%s'" % direction)
                continue
            if self.chip and direction == "PORT_PIN_OUT" and pintable.input_only(self.chip, pin_name(self.flavor, pid)):
                name = pin_name(self.flavor, pid)
                self.error(c.path + "/PortPinDirection", "%s is input-only (%s: no O0); it cannot be an output" % (
                    name, pintable.cite(self.chip, name)))
                continue
            modes = []
            for m in c.values("PortPinMode") or ["PORT_PIN_MODE_DIO"]:
                v = self.mode_value(c.path + "/PortPinMode", m)
                if v is None:
                    ok = False
                    continue
                if self.chip:
                    name = pin_name(self.flavor, pid)
                    funcs = pintable.alts(self.chip, name)
                    if v and v not in funcs:
                        self.error(c.path + "/PortPinMode", "%s has no ALT%d (%s: %s)" % (
                            name, v, pintable.cite(self.chip, name),
                            ", ".join("O%d %s" % (n, f) for n, f in sorted(funcs.items())) or "no output functions"))
                        ok = False
                elif v > max_alt(self.flavor, pid):
                    self.error(c.path + "/PortPinMode", "%s does not support %s (lab pin capabilities: up to ALT%d)" % (
                        pin_name(self.flavor, pid), m, max_alt(self.flavor, pid)))
                    ok = False
                modes.append(v)
            mode = self.mode_value(c.path + "/PortPinInitialMode", init_mode)
            if mode is None:
                continue
            if mode not in modes:
                self.error(c.path + "/PortPinInitialMode", "%s is not one of the PortPinMode values" % init_mode)
                ok = False
            level = 0
            if direction == "PORT_PIN_OUT":
                lv = c.values("PortPinLevelValue")
                if not lv or lv[0] == "":
                    self.error(c.path + "/PortPinLevelValue", "an output pin needs PortPinLevelValue (PORT_PIN_LEVEL_HIGH or PORT_PIN_LEVEL_LOW)")
                    ok = False
                elif lv[0] not in ("PORT_PIN_LEVEL_HIGH", "PORT_PIN_LEVEL_LOW"):
                    self.error(c.path + "/PortPinLevelValue", "must be PORT_PIN_LEVEL_HIGH or PORT_PIN_LEVEL_LOW")
                    ok = False
                else:
                    level = 1 if lv[0] == "PORT_PIN_LEVEL_HIGH" else 0
            pull = (c.values("PortPinPull") or ["NONE"])[0]
            if pull not in ("NONE", "UP", "DOWN"):
                self.error(c.path + "/PortPinPull", "must be NONE, UP or DOWN")
                ok = False
            otype = (c.values("PortPinOutputType") or ["PUSH_PULL"])[0]
            if otype not in ("PUSH_PULL", "OPEN_DRAIN"):
                self.error(c.path + "/PortPinOutputType", "must be PUSH_PULL or OPEN_DRAIN")
                ok = False
            if not ok:
                continue
            pins.append({
                "name": c.name, "id": pid, "out": direction == "PORT_PIN_OUT", "mode": mode, "level": level,
                "pull": pull, "od": otype == "OPEN_DRAIN",
                "dirch": (c.values("PortPinDirectionChangeable") or ["false"])[0].lower() in ("true", "1"),
                "modech": (c.values("PortPinModeChangeable") or ["false"])[0].lower() in ("true", "1"),
                "allowed": sum(1 << m for m in set(modes)),
            })
        self.port_pins = {p["id"]: p for p in pins}
        h = self.header("Port_Cfg.h") + "#ifndef PORT_CFG_H\n#define PORT_CFG_H\n\n"
        for p in pins:
            h += "#define PortConf_PortPin_%s ((Port_PinType)%du)   /* %s */\n" % (p["name"], p["id"], pin_name(self.flavor, p["id"]))
        h += "\nextern const Port_ConfigType Port_Config;\n\n#endif\n"
        c = self.header("Port_PBcfg.c") + '#include "Port.h"\n\n'
        c += "/* Pin, Direction, Mode, Level, Pull, OpenDrain, DirectionChangeable, ModeChangeable, AllowedModes, InitReg */\n"
        c += "static const Port_PinConfigType Port_Pins[] = {\n"
        for p in pins:
            c += "    { %du, %s, %du, %s, %s, %s, %s, %s, 0x%04Xu, 0x%08Xu },   /* %s %s: %s */\n" % (
                p["id"], "PORT_PIN_OUT" if p["out"] else "PORT_PIN_IN", p["mode"], "STD_HIGH" if p["level"] else "STD_LOW",
                "PORT_PULL_" + p["pull"], "TRUE" if p["od"] else "FALSE", "TRUE" if p["dirch"] else "FALSE",
                "TRUE" if p["modech"] else "FALSE", p["allowed"], self.init_reg(p), p["name"],
                pin_name(self.flavor, p["id"]), self.init_note(p))
        c += "};\n\nconst Port_ConfigType Port_Config = { Port_Pins, %du };\n" % len(pins)
        self.files["Port_Cfg.h"] = h
        self.files["Port_PBcfg.c"] = c

    def init_reg(self, p):
        if self.flavor == "aurix":
            if p["out"]:
                return 0x10 | (0x08 if p["od"] else 0) | (p["mode"] & 7)
            return {"NONE": 0x00, "DOWN": 0x01, "UP": 0x02}[p["pull"]]
        v = 1 << 19                                            # IBE: the pad can always be read back
        v |= {"NONE": 0, "DOWN": 1 << 16, "UP": (1 << 16) | (1 << 17)}[p["pull"]]
        if p["out"]:
            v |= (1 << 25) | (p["mode"] & 0xF) | ((1 << 24) if p["od"] else 0)
        return v

    def init_note(self, p):
        r = self.init_reg(p)
        if self.flavor == "aurix":
            return "PCx = 0x%02X" % r
        bits = [n for n, b in (("OBE", 25), ("ODE", 24), ("IBE", 19), ("PUS", 17), ("PUE", 16)) if r & (1 << b)]
        return "MSCR = %s, SSS = %d" % ("|".join(bits), r & 0xF)

    # ---------------------------------------------------------------- Dio
    def gen_dio(self, mod):
        channels, ports, groups = [], [], []
        port_ids = {}
        for pc in walk(mod, "DioPort"):
            pid = self.need_int(pc, "DioPortId")
            if pid is None:
                continue
            if not port_valid(self.flavor, pid):
                self.error(pc.path + "/DioPortId", "port %d does not exist on this %s" % (pid, self.flavor))
                continue
            if pid in port_ids:
                self.error(pc.path + "/DioPortId", "duplicate DioPortId %d (also used by %s)" % (pid, port_ids[pid]))
                continue
            port_ids[pid] = pc.path
            ports.append({"name": pc.name, "id": pid})
            chan_ids = {}
            for cc in pc.children("DioChannel"):
                cid = self.need_int(cc, "DioChannelId")
                if cid is None:
                    continue
                if cid in chan_ids:
                    self.error(cc.path + "/DioChannelId", "duplicate DioChannelId %d in this port (also used by %s)" % (cid, chan_ids[cid]))
                    continue
                chan_ids[cid] = cc.path
                pin = pid * 16 + cid
                if not 0 <= cid <= 15 or pin not in self.port_pins:
                    self.error(cc.path + "/DioChannelId", "no PortPin is configured for %s (PortPinId %d)" % (
                        pin_name(self.flavor, pin) if 0 <= cid <= 15 else "channel %d" % cid, pin))
                    continue
                channels.append({"name": cc.name, "pin": pin})
            for gc in pc.children("DioChannelGroup"):
                mask = self.need_int(gc, "DioPortMask")
                off = self.need_int(gc, "DioPortOffset")
                if None in (mask, off):
                    continue
                low = (mask & -mask).bit_length() - 1 if mask else -1
                contiguous = mask != 0 and ((mask >> low) & ((mask >> low) + 1)) == 0
                if not contiguous or low != off or mask > 0xFFFF:
                    self.error(gc.path + "/DioPortMask", "mask 0x%X with offset %d is not a contiguous run of bits starting at the offset" % (mask, off))
                    continue
                groups.append({"name": gc.name, "mask": mask, "off": off, "port": pid})
        h = self.header("Dio_Cfg.h") + "#ifndef DIO_CFG_H\n#define DIO_CFG_H\n\n"
        for ch in channels:
            h += "#define DioConf_DioChannel_%s ((Dio_ChannelType)%du)   /* %s */\n" % (ch["name"], ch["pin"], pin_name(self.flavor, ch["pin"]))
        for p in ports:
            h += "#define DioConf_DioPort_%s ((Dio_PortType)%du)\n" % (p["name"], p["id"])
        for i, g in enumerate(groups):
            h += "#define DioConf_DioChannelGroup_%s (&Dio_ChannelGroups[%d])   /* mask 0x%04X, offset %d */\n" % (g["name"], i, g["mask"], g["off"])
        h += "\n#endif\n"
        c = self.header("Dio_Lcfg.c") + '#include "Dio.h"\n\n'
        c += "const Dio_ChannelType Dio_ConfiguredChannels[] = { %s };\n" % (", ".join("%du" % ch["pin"] for ch in channels) or "0u")
        c += "const uint16 Dio_ConfiguredChannelCount = %du;\n\n" % len(channels)
        c += "const Dio_PortType Dio_ConfiguredPorts[] = { %s };\n" % (", ".join("%du" % p["id"] for p in ports) or "0u")
        c += "const uint8 Dio_ConfiguredPortCount = %du;\n\n" % len(ports)
        c += "const Dio_ChannelGroupType Dio_ChannelGroups[] = {\n"
        c += "".join("    { 0x%04Xu, %du, %du },   /* %s */\n" % (g["mask"], g["off"], g["port"], g["name"]) for g in groups) or "    { 0u, 0u, 0u }\n"
        c += "};\nconst uint8 Dio_ChannelGroupCount = %du;\n" % len(groups)
        self.files["Dio_Cfg.h"] = h
        self.files["Dio_Lcfg.c"] = c

    # ---------------------------------------------------------------- Gpt
    def gen_gpt(self, mod):
        chans = []
        ids, hws = {}, {}
        timer_hz = self.mcu[0]["timer"] if self.mcu else None
        for c in walk(mod, "GptChannelConfiguration"):
            cid = self.need_int(c, "GptChannelId")
            mode = self.need(c, "GptChannelMode")
            freq = self.need_int(c, "GptChannelTickFrequency")
            vmax = self.need_int(c, "GptChannelTickValueMax")
            hw = self.need(c, "GptHwChannel")
            if None in (cid, mode, freq, vmax, hw):
                continue
            ok = True
            if cid in ids:
                self.error(c.path + "/GptChannelId", "duplicate GptChannelId %d (also used by %s)" % (cid, ids[cid]))
                ok = False
            ids.setdefault(cid, c.path)
            if mode not in ("GPT_CH_MODE_CONTINUOUS", "GPT_CH_MODE_ONESHOT"):
                self.error(c.path + "/GptChannelMode", "mode '%s' is not supported (GPT_CH_MODE_CONTINUOUS or GPT_CH_MODE_ONESHOT)" % mode)
                ok = False
            if timer_hz is not None and freq != timer_hz:
                self.error(c.path + "/GptChannelTickFrequency",
                           "%d Hz differs from the timer clock %d Hz (Mcu clock setting %s); the timer has no per-channel prescaler" % (
                               freq, timer_hz, self.mcu[0]["name"]))
                ok = False
            if not 1 <= vmax <= 0xFFFFFFFF:
                self.error(c.path + "/GptChannelTickValueMax", "%d does not fit the 32-bit timer" % vmax)
                ok = False
            if hw not in GPT_HW[self.flavor]:
                self.error(c.path + "/GptHwChannel", "'%s' is not a timer channel of this %s (%s)" % (hw, self.flavor, ", ".join(GPT_HW[self.flavor])))
                ok = False
            elif hw in hws:
                self.error(c.path + "/GptHwChannel", "%s is already used by %s" % (hw, hws[hw]))
                ok = False
            else:
                hws[hw] = c.path
            notif = None
            if c.has("GptNotification"):
                notif = c.value("GptNotification")
                if notif == "":
                    self.error(c.path + "/GptNotification", "notification is configured but has no function name")
                    ok = False
            if ok:
                chans.append({"name": c.name, "path": c.path, "id": cid, "hw": GPT_HW[self.flavor].index(hw), "hwname": hw,
                              "mode": mode, "freq": freq, "max": vmax, "notif": notif})
        self.gpt_hws = {ch["hwname"]: ch["path"] for ch in chans}
        chans.sort(key=lambda ch: ch["id"])
        for i, ch in enumerate(chans):
            if ch["id"] != i:
                self.error(ch["path"] + "/GptChannelId", "GptChannelId values must be 0..%d without gaps (they index the table)" % (len(chans) - 1))
        h = self.header("Gpt_Cfg.h") + "#ifndef GPT_CFG_H\n#define GPT_CFG_H\n\n"
        for ch in chans:
            h += "#define GptConf_GptChannelConfiguration_%s ((Gpt_ChannelType)%du)   /* %s */\n" % (ch["name"], ch["id"], ch["hwname"])
            h += "#define GptConf_TickFrequency_%s %du   /* lab: ticks per second */\n" % (ch["name"], ch["freq"])
        h += "\n"
        for n in sorted({ch["notif"] for ch in chans if ch["notif"]}):
            h += "void %s(void);\n" % n
        h += "\nextern const Gpt_ConfigType Gpt_Config;\n\n#endif\n"
        c = self.header("Gpt_PBcfg.c") + '#include "Gpt.h"\n\n'
        c += "/* Channel, HwChannel, Mode, TickFrequency, TickValueMax, Notification */\n"
        c += "static const Gpt_ChannelConfigType Gpt_Channels[] = {\n"
        for ch in chans:
            c += "    { %du, %du, %s, %du, %du, %s },   /* %s on %s */\n" % (
                ch["id"], ch["hw"], ch["mode"], ch["freq"], ch["max"], ch["notif"] or "NULL_PTR", ch["name"], ch["hwname"])
        c += "};\n\nconst Gpt_ConfigType Gpt_Config = { Gpt_Channels, %du };\n" % len(chans)
        self.files["Gpt_Cfg.h"] = h
        self.files["Gpt_PBcfg.c"] = c

    # ---------------------------------------------------------------- Os (integration lab, I1: docs/2026-12-22-integration-lab-design.md §7)
    def int_range(self, c, param, lo, hi, what=""):
        v = self.need_int(c, param)
        if v is not None and not lo <= v <= hi:
            self.error(c.path + "/" + param, "%d is outside %d..%d%s" % (v, lo, hi, what))
            return None
        return v

    def opt_stack(self, c, param):
        """A stack size in bytes (I3): optional (0: the OS's default), 128..16384, a multiple of 8."""
        if not c.has(param):
            return 0
        v = self.int_range(c, param, 128, 16384)
        if v is not None and v % 8:
            self.error(c.path + "/" + param, "%d is not a multiple of 8 (the stack stays 8-byte aligned)" % v)
            return None
        return v

    def gen_os(self, mod):
        counters, tasks, alarms, isrs, ress = (walk(mod, d) for d in ("OsCounter", "OsTask", "OsAlarm", "OsIsr", "OsResource"))
        oss = walk(mod, "OsOS")
        if len(oss) > 1:
            self.error(mod.path, "%d OsOS containers, AUTOSAR has one" % len(oss))
        isr_stack = self.opt_stack(oss[0], "OsLabIsrStackSize") if oss else 0
        for d, items in (("OsTask", tasks), ("OsAlarm", alarms), ("OsIsr", isrs), ("OsResource", ress)):
            if len(items) > OS_MAX[d]:
                self.error(mod.path, "%d %s containers, the OS has room for %d" % (len(items), d, OS_MAX[d]))
            for c in items:
                if not C_IDENT.match(c.name):
                    self.error(c.path, "%s is not a C identifier: the generated ID is named after the SHORT-NAME" % c.name)
        if len(counters) != 1:
            self.error(mod.path, "%d OsCounter containers: the lab OS has exactly one, the hardware counter" % len(counters))
            return
        cnt = counters[0]
        ctype = self.need_choice(cnt, "OsCounterType", ("HARDWARE",))
        spt = self.need_float(cnt, "OsSecondsPerTick")
        vmax = self.int_range(cnt, "OsCounterMaxAllowedValue", 1, 0xFFFFFFFF)
        tpb = self.int_range(cnt, "OsCounterTicksPerBase", 1, 0xFFFFFFFF)
        mincyc = self.int_range(cnt, "OsCounterMinCycle", 1, vmax if vmax is not None else 0xFFFFFFFF, " (1..OsCounterMaxAllowedValue)")
        hw = self.need_choice(cnt, "OsCounterLabHwChannel", tuple(GPT_HW["aurix"]))
        cprio = self.int_range(cnt, "OsCounterLabIsrPriority", 1, 255)
        stm_per_tick = tick_ns = None
        timer_hz = self.mcu[0]["timer"] if self.mcu else None
        if spt is not None:
            if not 1e-4 <= spt <= 1e-2:
                self.error(cnt.path + "/OsSecondsPerTick", "%g s is outside 0.0001..0.01 (the lab OS ticks every 0.1 ms to 10 ms)" % spt)
            elif timer_hz is not None:
                exact = timer_hz * spt
                stm_per_tick = int(round(exact))
                tick_ns = int(round(spt * 1e9))
                if abs(exact - stm_per_tick) > 1e-6 * exact:
                    self.error(cnt.path + "/OsSecondsPerTick", "%g s is %.3f STM ticks at %d Hz (Mcu clock setting %s): it must be a whole number"
                               % (spt, exact, timer_hz, self.mcu[0]["name"]))
                    stm_per_tick = None
        if hw is not None and hw in getattr(self, "gpt_hws", {}):
            self.error(cnt.path + "/OsCounterLabHwChannel", "%s is also GptHwChannel of %s: the OS counter needs a compare channel of its own"
                       % (hw, self.gpt_hws[hw]))
            hw = None
        res_ids = {r.name: i for i, r in enumerate(ress)}
        self.os_resources = res_ids
        for r in ress:
            self.need_choice(r, "OsResourceProperty", ("STANDARD",))
        task_ids = {t.name: i for i, t in enumerate(tasks)}
        trows = []
        for t in tasks:
            prio = self.int_range(t, "OsTaskPriority", 0, 255)
            sched = self.need_choice(t, "OsTaskSchedule", ("FULL", "NON"))
            act = self.int_range(t, "OsTaskActivation", 1, 8, " (the lab OS queues up to 8 activations)")
            autos = t.children("OsTaskAutostart")   # I4: present = activated by StartOS (the lab has one application mode)
            if len(autos) > 1:
                self.error(t.path, "more than one OsTaskAutostart")
            trows.append((t.name, prio, sched, act, self.res_mask(t, "OsTaskResourceRef", res_ids), self.opt_stack(t, "OsTaskLabStackSize"),
                          bool(autos)))
        arows = []
        for a in alarms:
            cref = self.need_refs(a, "OsAlarmCounterRef", {cnt.name: 0}, "OsCounter")
            acts = a.children("OsAlarmAction")
            task = None
            if len(acts) != 1:
                self.error(a.path, "needs one OsAlarmAction container, found %d" % len(acts))
            else:
                kinds = [k.definition for k in acts[0].subs]
                if kinds != ["OsAlarmActivateTask"]:
                    self.error(acts[0].path, "the lab OS has one alarm action, OsAlarmActivateTask (found %s)" % (", ".join(kinds) or "none"))
                else:
                    r = self.need_refs(acts[0].subs[0], "OsAlarmActivateTaskRef", task_ids, "OsTask")
                    task = r[0] if r else None
            auto = a.children("OsAlarmAutostart")
            at = cyc = 0
            if len(auto) > 1:
                self.error(a.path, "more than one OsAlarmAutostart")
            elif auto:
                au = auto[0]
                self.need_choice(au, "OsAlarmAutostartType", ("RELATIVE",))
                at = self.int_range(au, "OsAlarmAlarmTime", 1, vmax if vmax is not None else 0xFFFFFFFF, " (a relative alarm expires at least 1 tick after StartOS)")
                cyc = self.need_int(au, "OsAlarmCycleTime")
                if cyc is not None and cyc != 0 and mincyc is not None and vmax is not None and not mincyc <= cyc <= vmax:
                    self.error(au.path + "/OsAlarmCycleTime", "%d is neither 0 (a single alarm) nor in OsCounterMinCycle..OsCounterMaxAllowedValue (%d..%d)"
                               % (cyc, mincyc, vmax))
            arows.append((a.name, cref, task, bool(auto), at, cyc))
        srcs = {}
        counter_src = None if hw is None else IRQ_NAMES[GPT_HW["aurix"].index(hw)]
        irows = []
        for i in isrs:
            cat = self.need_choice(i, "OsIsrCategory", ("CATEGORY_1", "CATEGORY_2"))
            src = self.need_choice(i, "OsIsrLabSource", tuple(IRQ_NAMES))
            prio = self.int_range(i, "OsIsrLabPriority", 0, 255)
            if src is not None:
                if src == counter_src:
                    self.error(i.path + "/OsIsrLabSource", "%s is the OS counter's own interrupt (OsCounterLabHwChannel %s)" % (src, hw))
                elif src in srcs:
                    self.error(i.path + "/OsIsrLabSource", "%s is also the source of %s" % (src, srcs[src]))
                srcs.setdefault(src, i.path)
            irows.append((i.name, src, prio, self.res_mask(i, "OsIsrResourceRef", res_ids), 1 if cat == "CATEGORY_1" else 2))
        # category 1 (I3): above every category 2 ISR and the counter's ISR (SuspendOSInterrupts masks those only), and no resource
        top2 = max([cprio or 0] + [r[2] for r in irows if r[4] == 2 and r[2] is not None])
        for i, row in zip(isrs, irows):
            if row[4] != 1:
                continue
            if row[2] is not None and row[2] <= top2:
                self.error(i.path + "/OsIsrLabPriority", "%s is category 1 at priority %d: it must be above every category 2 ISR and the OS "
                           "counter's interrupt (the highest is %d), else the OS's own masking blocks it" % (i.name, row[2], top2))
            if row[3]:
                self.error(i.path + "/OsIsrResourceRef", "%s is category 1: it cannot take a resource (GetResource is an OS service)" % i.name)
        if any(r[5] is None for r in trows) or isr_stack is None:
            return
        if self.errors:
            return
        # a resource's ceiling: the highest priority of the tasks that reference it; its interrupt mask: 1 + the highest ISR priority
        rrows = []
        for k, r in enumerate(ress):
            tp = [row[1] for row in trows if row[4] & (1 << k)]
            ip = [row[2] for row in irows if row[3] & (1 << k)]   # category 2 only: category 1 refs are errors above
            rrows.append((r.name, max(tp) if tp else 0, max(ip) + 1 if ip else 0,
                          [row[0] for row in trows if row[4] & (1 << k)] + [row[0] for row in irows if row[3] & (1 << k)]))
        cname = cnt.name
        h = self.header("Os_Cfg.h") + "#ifndef OS_CFG_H\n#define OS_CFG_H\n\n#include \"Os.h\"\n\n"
        h += "/* the counter */\n#define %s ((CounterType)0u)\n" % cname
        h += "#define OSMAXALLOWEDVALUE_%s %du\n#define OSTICKSPERBASE_%s %du\n#define OSMINCYCLE_%s %du\n" % (cname, vmax, cname, tpb, cname, mincyc)
        h += "#define OSTICKDURATION_%s %du   /* ns */\n#define OS_TICKS2NS_%s(ticks) ((uint64)(ticks) * %du)\n\n" % (cname, tick_ns, cname, tick_ns)
        h += "/* tasks: higher priority = more urgent */\n#define OS_TASK_COUNT %du\n" % len(trows)
        for k, (n, prio, sched, act, _rm, _st, auto) in enumerate(trows):
            h += "#define %s ((TaskType)%du)   /* priority %d, %s, %d activation%s%s */\n" % (n, k, prio, sched, act, "" if act == 1 else "s",
                                                                                     ", autostart" if auto else "")
        h += "".join("DeclareTask(%s);\n" % r[0] for r in trows)
        h += "\n#define OS_ALARM_COUNT %du\n" % len(arows)
        for k, r in enumerate(arows):
            h += "#define %s ((AlarmType)%du)\n" % (r[0], k)
        h += "\n#define OS_ISR_COUNT %du\n" % len(irows)
        for k, r in enumerate(irows):
            h += "#define %s ((ISRType)%du)   /* %s, priority %d, category %d */\n" % (r[0], k, r[1], r[2], r[4])
        h += "\n#define OS_RESOURCE_COUNT %du\n" % len(rrows)
        for k, (n, ceil, imask, users) in enumerate(rrows):
            h += "#define %s ((ResourceType)%du)   /* ceiling %d%s; %s */\n" % (n, k, ceil, ", interrupts below %d masked" % imask if imask else "",
                                                                             ", ".join(users) or "no user")
        h += "\nextern const Os_ConfigType Os_Config;\n\n#endif\n"
        c = self.header("Os_Cfg.c") + "#include \"Os_Cfg.h\"\n\n"
        if trows:
            c += ("/* Name, Entry, Priority, Preemptive, MaxActivations, Resources (OsTaskResourceRef bits), StackSize (bytes, 0: default),\n"
                  "   Autostart */\nstatic const Os_TaskConfigType Os_Tasks[] = {\n")
            c += "".join("    { \"%s\", OsTask_%s, %du, %s, %du, 0x%Xu, %du, %s },\n" % (n, n, prio, "TRUE" if sched == "FULL" else "FALSE", act, rm, st,
                                                                         "TRUE" if auto else "FALSE")
                         for n, prio, sched, act, rm, st, auto in trows)
            c += "};\n\n"
        c += ("/* Name, HwChannel, MaxAllowedValue, TicksPerBase, MinCycle, TickNs, TimerHz (Mcu clock setting %s), StmPerTick, IsrPriority */\n"
              % self.mcu[0]["name"])
        c += "static const Os_CounterConfigType Os_Counter = { \"%s\", %du, %du, %du, %du, %du, %du, %du, %du };   /* %s */\n\n" % (
            cname, GPT_HW["aurix"].index(hw), vmax, tpb, mincyc, tick_ns, timer_hz, stm_per_tick, cprio, hw)
        if arows:
            c += "/* Name, Counter, Task, Autostart, AlarmTime, CycleTime */\nstatic const Os_AlarmConfigType Os_Alarms[] = {\n"
            c += "".join("    { \"%s\", 0u, %du, %s, %du, %du },   /* activates %s */\n" % (n, task, "TRUE" if auto else "FALSE", at, cyc, trows[task][0])
                         for n, _c, task, auto, at, cyc in arows)
            c += "};\n\n"
        if irows:
            c += "/* Name, Source, Category, Priority, Resources (OsIsrResourceRef bits) */\nstatic const Os_IsrConfigType Os_Isrs[] = {\n"
            c += "".join("    { \"%s\", IRQ_%s, OS_ISR_CATEGORY_%d, %du, 0x%Xu },\n" % (n, src, cat, prio, rm) for n, src, prio, rm, cat in irows)
            c += "};\n\n"
        if rrows:
            c += "/* Name, Ceiling (the highest priority of its tasks), IsrMask (1 + the highest priority of its ISRs, 0: none) */\n"
            c += "static const Os_ResourceConfigType Os_Resources[] = {\n"
            c += "".join("    { \"%s\", %du, %du },\n" % (n, ceil, imask) for n, ceil, imask, _u in rrows)
            c += "};\n\n"
        c += "/* ..., IsrStackSize (OsOS/OsLabIsrStackSize in bytes, 0: default) */\n"
        c += "const Os_ConfigType Os_Config = { %s, %du, &Os_Counter, %s, %du, %s, %du, %s, %du, %du };\n" % (
            "Os_Tasks" if trows else "NULL_PTR", len(trows), "Os_Alarms" if arows else "NULL_PTR", len(arows),
            "Os_Isrs" if irows else "NULL_PTR", len(irows), "Os_Resources" if rrows else "NULL_PTR", len(rrows), isr_stack)
        self.files["os/Os_Cfg.h"] = h
        self.files["os/Os_Cfg.c"] = c

    def res_mask(self, c, param, res_ids):
        """The resources c references with param, as a bit mask (none: 0)."""
        if not c.refs.get(param):
            return 0
        idx = self.need_refs(c, param, res_ids, "OsResource")
        return sum(1 << i for i in set(idx or []))

    def gen_rte(self, mod, has_os):
        """The exclusive areas of the application (I2): module Rte, one RteExclusiveAreaImplementation per area, named after it.
        An area without one is COOPERATIVE_RUNNABLE_PLACEMENT (no lock). Writes os/Rte_Ea_Cfg.h."""
        res_ids = getattr(self, "os_resources", None)
        if not has_os:
            self.error(mod.path, "the Rte module needs an Os module (its OS_RESOURCE areas use OsResources)")
            return
        if res_ids is None:   # the Os module did not get that far: its errors say why
            return
        rows = {}
        for e in (walk(mod, "RteExclusiveAreaImplementation") if mod is not None else []):
            if e.name not in RTE_EXCLUSIVE_AREAS:
                self.error(e.path, "the application has no exclusive area %s (it has %s)" % (e.name, ", ".join(RTE_EXCLUSIVE_AREAS)))
                continue
            mech = self.need_choice(e, "RteExclusiveAreaImplMechanism", RTE_EA_MECHANISMS)
            res = None
            if mech == "OS_RESOURCE":
                r = self.need_refs(e, "RteExclusiveAreaOsResourceRef", res_ids, "OsResource")
                res = [n for n, i in res_ids.items() if r and i == r[0]][0] if r else None
            elif e.refs.get("RteExclusiveAreaOsResourceRef"):
                self.error(e.path + "/RteExclusiveAreaOsResourceRef", "only an OS_RESOURCE area refers to a resource (this one is %s)" % mech)
            rows[e.name] = (mech, res)
        if self.errors:
            return
        h = self.header("Rte_Ea_Cfg.h") + "#ifndef RTE_EA_CFG_H\n#define RTE_EA_CFG_H\n\n#include \"Os_Cfg.h\"\n\n"
        h += "/* the mechanism of each exclusive area (app/os/Rte_Ea.h implements them) and its resource (OS_RESOURCE only) */\n"
        for ea in RTE_EXCLUSIVE_AREAS:
            mech, res = rows.get(ea, ("COOPERATIVE_RUNNABLE_PLACEMENT", None))
            note = "" if ea in rows else "   /* no RteExclusiveAreaImplementation: no lock */"
            h += "#define RTE_EA_MECH_%s RTE_EA_%s%s\n#define RTE_EA_RES_%s %s\n" % (ea, mech, note, ea, res or "((ResourceType)0u)")
        h += "\n#endif\n"
        self.files["os/Rte_Ea_Cfg.h"] = h

    # ---------------------------------------------------------------- EcuM (I4)
    def gen_ecum(self, mod):
        """The init lists of the start-up (I4): module EcuM, EcuMDriverInitListZero, EcuMDriverInitListOne and the lab's
        EcuMLabDriverInitListTwo (after StartOS), each with EcuMDriverInitItems in the order they run: EcuMModuleID and
        EcuMModuleService name the init function, EcuMModuleParameter (optional) its argument. Only what the generator can see is
        an error here (an unknown function, one twice, a configuration pointer in ListZero); the order is step 23's check.
        Without the module: the lab's default order. Writes os/EcuM_Cfg.c."""
        lists, seen = {}, {}
        if mod is None:
            lists = {k: list(v) for k, v in ECUM_DEFAULT.items()}
        else:
            for key, definition in ECUM_LISTS:
                conts = walk(mod, definition)
                if len(conts) > 1:
                    self.error(mod.path, "more than one %s" % definition)
                lists[key] = []
                for it in (walk(conts[0], "EcuMDriverInitItem") if conts else []):
                    mid, svc = self.need(it, "EcuMModuleID"), self.need(it, "EcuMModuleService")
                    if mid is None or svc is None:
                        continue
                    name = "%s.%s" % (mid, svc)
                    if name not in ECUM_ITEMS:
                        self.error(it.path, "%s is not an init function the lab's EcuM knows (EcuMModuleID.EcuMModuleService: %s)" % (
                            name, ", ".join(ECUM_ITEMS)))
                        continue
                    if name in seen:
                        self.error(it.path, "%s is already in %s: an init function runs once" % (name, seen[name]))
                        continue
                    seen[name] = definition
                    param = it.value("EcuMModuleParameter") if it.has("EcuMModuleParameter") else ECUM_ITEMS[name]
                    if param not in ECUM_PARAMETERS:
                        self.error(it.path + "/EcuMModuleParameter", "EcuMModuleParameter must be %s, got '%s'" % (" or ".join(ECUM_PARAMETERS), param))
                    elif param != ECUM_ITEMS[name]:   # the lab's drivers have post-build configurations: no NULL_PTR
                        self.error(it.path + "/EcuMModuleParameter", "%s takes %s, not %s" % (
                            name, "a configuration pointer (POSTBUILD_PTR)" if ECUM_ITEMS[name] == "POSTBUILD_PTR" else "no argument (VOID)", param))
                    elif key == "Zero" and ECUM_ITEMS[name] == "POSTBUILD_PTR":
                        self.error(it.path, "%s takes its post-build configuration, and EcuMDriverInitListZero runs before EcuM selects it: "
                                   "move it to EcuMDriverInitListOne" % name)
                    lists[key].append(name)
        if self.errors:
            return
        c = self.header("EcuM_Cfg.c") + '#include "EcuM.h"\n\n'
        if mod is None:
            c += "/* no EcuM module: the lab's default order (step 23 adds the EcuM module) */\n"
        for key, definition in ECUM_LISTS:
            if lists[key]:
                c += "/* %s */\nstatic const EcuM_LabDriverInitItemType EcuM_List%s[] = {\n" % (definition, key)
                c += "".join('    { "%s", EcuM_Lab_%s },\n' % (n, n.replace(".", "_")) for n in lists[key])
                c += "};\n"
        c += "\n/* Configured, ListZero, ListOne, ListTwo */\nconst EcuM_ConfigType EcuM_Config = { %s, %s };\n" % (
            "FALSE" if mod is None else "TRUE",
            ", ".join("{ EcuM_List%s, %du }" % (k, len(lists[k])) if lists[k] else "{ NULL_PTR, 0u }" for k, _d in ECUM_LISTS))
        self.files["os/EcuM_Cfg.c"] = c

    # ---------------------------------------------------------------- BswM (I6)
    def gen_bswm(self, mod):
        """The reduced BswM (I6): module BswM. Mode request ports (a source: BswMEcuMIndication, BswMGenericRequest with
        BswMModeRequesterId and BswMRequestedModeMax, or the lab's BswMLabTimerSource with BswMTimerRef; BswMRequestProcessing),
        mode conditions (BswMConditionMode, BswMConditionType, BswMConditionValue/BswMBswMode/BswMBswRequestedMode), logical
        expressions (BswMLogicalOperator, BswMArgumentRef), rules (BswMRuleExpressionRef, BswMRuleInitState, BswMRuleTrueActionList,
        BswMRuleFalseActionList), action lists (BswMActionListExecution, BswMActionListItem with BswMActionListItemIndex,
        BswMActionListItemRef, BswMAbortOnFail), actions (BswMAvailableActions: BswMUserCallout, BswMTimerControl,
        BswMEcuMGoDownHaltPoll), timers (BswMTimer) and BswMGeneral/BswMMainFunctionPeriod. Writes os/BswM_Cfg.c; without the module
        an empty configuration (nothing is arbitrated)."""
        hdr = self.header("BswM_Cfg.c") + '#include "BswM.h"\n\n'
        if mod is None:
            self.files["os/BswM_Cfg.c"] = hdr + ("/* no BswM module: nothing is arbitrated (step 24 adds it) */\n"
                                                 "const BswM_ConfigType BswM_Config = { FALSE, 10u, NULL_PTR, 0u, NULL_PTR, 0u, NULL_PTR, 0u, "
                                                 "NULL_PTR, 0u, NULL_PTR, 0u, NULL_PTR, 0u, NULL_PTR, 0u };\n")
            return
        nerr = len(self.errors)
        kinds = ("BswMModeRequestPort", "BswMModeCondition", "BswMLogicalExpression", "BswMRule", "BswMActionList", "BswMAction", "BswMTimer")
        items = {k: walk(mod, k) for k in kinds}
        idx = {k: {} for k in kinds}
        names = {}
        for k in kinds:
            if len(items[k]) > BSWM_LIMITS.get(k, 255):
                self.error(mod.path, "at most %d %s containers (the lab's BswM tables), got %d" % (BSWM_LIMITS.get(k, 255), k, len(items[k])))
            for i, c in enumerate(items[k]):
                if c.name in names:
                    self.error(c.path, "the name %s is used twice in the BswM module (also %s)" % (c.name, names[c.name]))
                names[c.name] = c.path
                idx[k][c.name] = i
        general = walk(mod, "BswMGeneral")
        period_ms = None
        if len(general) != 1:
            self.error(mod.path, "BswM needs exactly one BswMGeneral container (BswMMainFunctionPeriod)")
        else:
            p = self.need_float(general[0], "BswMMainFunctionPeriod")
            if p is not None:
                period_ms = int(round(p * 1000))
                if not 1 <= period_ms <= 1000 or abs(p * 1000 - period_ms) > 1e-6:
                    self.error(general[0].path + "/BswMMainFunctionPeriod", "%g s: a whole number of ms from 0.001 to 1 s" % p)

        def ref_one(c, param, kinds_ok, optional=False):
            refs = c.refs.get(param, [])
            if not refs:
                if not optional:
                    self.error(c.path + "/" + param, "missing reference %s" % param)
                return None
            if len(refs) > 1:
                self.error(c.path + "/" + param, "%s refers to one container, got %d" % (param, len(refs)))
            name = refs[0].split("/")[-1]
            for k in kinds_ok:
                if name in idx[k]:
                    return (k, idx[k][name])
            self.error(c.path + "/" + param, "refers to %s, which is not a %s" % (refs[0], " or ".join(kinds_ok)))
            return None

        # ports
        ports = []
        req_ids = {}
        for c in items["BswMModeRequestPort"]:
            proc = self.need_choice(c, "BswMRequestProcessing", ("BSWM_IMMEDIATE", "BSWM_DEFERRED"))
            srcs = [s for k in BSWM_SOURCES for s in walk(c, k)]
            row = {"name": c.name, "src": None, "id": 0, "max": 0, "timer": 0, "proc": proc, "init": None}
            if len(srcs) != 1:
                self.error(c.path, "a BswMModeRequestPort has one source (BswMModeRequestSource: %s), got %d" % (", ".join(BSWM_SOURCES), len(srcs)))
            else:
                s = srcs[0]
                row["src"] = s.definition
                if s.definition == "BswMGenericRequest":
                    rid, mx = self.need_int(s, "BswMModeRequesterId"), self.need_int(s, "BswMRequestedModeMax")
                    if rid is not None:
                        if not 0 <= rid <= 65535:
                            self.error(s.path + "/BswMModeRequesterId", "%d is outside 0..65535" % rid)
                        elif rid in req_ids:
                            self.error(s.path + "/BswMModeRequesterId", "requester %d already has a port (%s)" % (rid, req_ids[rid]))
                        req_ids[rid] = c.name
                        row["id"] = rid
                    if mx is not None:
                        if not 0 <= mx <= 65535:
                            self.error(s.path + "/BswMRequestedModeMax", "%d is outside 0..65535" % mx)
                        row["max"] = mx
                elif s.definition == "BswMLabTimerSource":
                    t = ref_one(s, "BswMTimerRef", ("BswMTimer",))
                    if t:
                        row["timer"] = t[1]
                    if proc == "BSWM_IMMEDIATE":
                        self.error(c.path + "/BswMRequestProcessing", "a timer counts in BswM_MainFunction: its port is BSWM_DEFERRED")
            if c.has("BswMModeInitValue"):
                row["init_text"] = c.value("BswMModeInitValue")
            ports.append(row)

        def mode_value(port, text, where):
            if port["src"] == "BswMEcuMIndication":
                if text in BSWM_ECUM_STATES:
                    return BSWM_ECUM_STATES.index(text)
                self.error(where, "%s is an EcuM indication: the mode is %s, got '%s'" % (port["name"], " or ".join(BSWM_ECUM_STATES), text))
            elif port["src"] == "BswMLabTimerSource":
                if text in BSWM_TIMER_MODES:
                    return BSWM_TIMER_MODES.index(text)
                self.error(where, "%s is a timer: the mode is %s, got '%s'" % (port["name"], " or ".join(BSWM_TIMER_MODES), text))
            elif port["src"] == "BswMGenericRequest":
                try:
                    v = int(text, 0)
                except ValueError:
                    v = None
                if v is not None and 0 <= v <= port["max"]:
                    return v
                self.error(where, "%s is a generic request: the mode is a number from 0 to BswMRequestedModeMax %d, got '%s'" % (
                    port["name"], port["max"], text))
            return None

        for c, row in zip(items["BswMModeRequestPort"], ports):
            if "init_text" in row:
                row["init"] = mode_value(row, row["init_text"], c.path + "/BswMModeInitValue")
            elif row["src"] == "BswMLabTimerSource":
                row["init"] = 0   # STOPPED
        # conditions
        conds = []
        for c in items["BswMModeCondition"]:
            ctype = self.need_choice(c, "BswMConditionType", ("BSWM_EQUALS", "BSWM_EQUALS_NOT"))
            p = ref_one(c, "BswMConditionMode", ("BswMModeRequestPort",))
            vals = walk(c, "BswMBswMode")
            value = None
            if len(vals) != 1:
                self.error(c.path, "a BswMModeCondition has one BswMConditionValue/BswMBswMode (BswMBswRequestedMode)")
            elif p:
                text = self.need(vals[0], "BswMBswRequestedMode")
                if text is not None:
                    value = mode_value(ports[p[1]], text, vals[0].path + "/BswMBswRequestedMode")
            conds.append((c.name, p[1] if p else 0, ctype != "BSWM_EQUALS_NOT", value or 0))
        # expressions (and their cycles)
        exprs, expr_args = [], {}
        for i, c in enumerate(items["BswMLogicalExpression"]):
            op = self.need_choice(c, "BswMLogicalOperator", ("BSWM_AND", "BSWM_OR", "BSWM_NAND", "BSWM_XOR"))
            args = []
            refs = c.refs.get("BswMArgumentRef", [])
            if not refs:
                self.error(c.path + "/BswMArgumentRef", "missing reference BswMArgumentRef (a condition or an expression)")
            for r in refs:
                name = r.split("/")[-1]
                if name in idx["BswMModeCondition"]:
                    args.append(("BSWM_ARG_CONDITION", idx["BswMModeCondition"][name]))
                elif name in idx["BswMLogicalExpression"]:
                    args.append(("BSWM_ARG_EXPRESSION", idx["BswMLogicalExpression"][name]))
                else:
                    self.error(c.path + "/BswMArgumentRef", "refers to %s, which is not a BswMModeCondition or BswMLogicalExpression" % r)
            if op == "BSWM_XOR" and len(args) < 2:
                self.error(c.path + "/BswMArgumentRef", "BSWM_XOR needs at least two arguments")
            exprs.append((c.name, op or "BSWM_AND", args))
            expr_args[i] = [a[1] for a in args if a[0] == "BSWM_ARG_EXPRESSION"]

        def cyclic(graph, start):
            seen, stack = set(), [start]
            while stack:
                n = stack.pop()
                for m in graph.get(n, []):
                    if m == start:
                        return True
                    if m not in seen:
                        seen.add(m)
                        stack.append(m)
            return False
        for i, c in enumerate(items["BswMLogicalExpression"]):
            if cyclic(expr_args, i):
                self.error(c.path + "/BswMArgumentRef", "%s refers back to itself (an expression cannot contain itself)" % c.name)
        # rules
        rules = []
        for c in items["BswMRule"]:
            init = self.need_choice(c, "BswMRuleInitState", ("BSWM_TRUE", "BSWM_FALSE", "BSWM_UNDEFINED"))
            e = ref_one(c, "BswMRuleExpressionRef", ("BswMModeCondition", "BswMLogicalExpression"))
            t = ref_one(c, "BswMRuleTrueActionList", ("BswMActionList",), optional=True)
            f = ref_one(c, "BswMRuleFalseActionList", ("BswMActionList",), optional=True)
            if not t and not f and not self.errors[nerr:]:
                self.error(c.path, "%s has no action list (BswMRuleTrueActionList or BswMRuleFalseActionList): it does nothing" % c.name)
            rules.append((c.name, e, init or "BSWM_UNDEFINED", t, f))
        # actions
        actions = []
        for c in items["BswMAction"]:
            av = [a for k in BSWM_ACTIONS for a in walk(c, k)]
            row = ("USER_CALLOUT", "NULL_PTR", "", 0, 0)
            if len(av) != 1:
                self.error(c.path, "a BswMAction has one BswMAvailableActions choice (%s), got %d" % (", ".join(BSWM_ACTIONS), len(av)))
            else:
                a = av[0]
                if a.definition == "BswMUserCallout":
                    fn = self.need(a, "BswMUserCalloutFunction")
                    if fn is not None and fn not in BSWM_CALLOUTS:
                        self.error(a.path + "/BswMUserCalloutFunction", "%s is not a callout of the lab (%s)" % (fn, ", ".join(BSWM_CALLOUTS)))
                    elif fn is not None:
                        row = ("USER_CALLOUT", BSWM_CALLOUTS[fn], fn, 0, 0)
                elif a.definition == "BswMTimerControl":
                    act = self.need_choice(a, "BswMTimerAction", ("START", "STOP"))
                    t = ref_one(a, "BswMTimerRef", ("BswMTimer",))
                    ms = 0
                    if act == "START":
                        v = self.need_float(a, "BswMTimerValue")
                        if v is not None:
                            ms = int(round(v * 1000))
                            if ms <= 0:
                                self.error(a.path + "/BswMTimerValue", "a timer starts with a value above 0 s, got %g" % v)
                    row = ("TIMER_START" if act == "START" else "TIMER_STOP", "NULL_PTR", "", t[1] if t else 0, ms)
                else:
                    row = ("ECUM_GODOWN", "NULL_PTR", "", 0, 0)
            actions.append((c.name,) + row)
        # action lists (and their cycles)
        lists, list_calls = [], {}
        for i, c in enumerate(items["BswMActionList"]):
            exe = self.need_choice(c, "BswMActionListExecution", ("BSWM_TRIGGER", "BSWM_CONDITION"))
            its = []
            seen_idx = {}
            for it in walk(c, "BswMActionListItem"):
                n = self.need_int(it, "BswMActionListItemIndex")
                ab = self.need_bool(it, "BswMAbortOnFail") if it.has("BswMAbortOnFail") else False
                r = ref_one(it, "BswMActionListItemRef", ("BswMAction", "BswMActionList"))
                if n is not None and n in seen_idx:
                    self.error(it.path + "/BswMActionListItemIndex", "index %d is also %s's: the items run in index order" % (n, seen_idx[n]))
                if n is not None:
                    seen_idx[n] = it.name
                if r:
                    its.append((n if n is not None else 0, "BSWM_ITEM_ACTION" if r[0] == "BswMAction" else "BSWM_ITEM_LIST", r[1], bool(ab)))
            if not its and not walk(c, "BswMActionListItem"):
                self.error(c.path, "%s has no BswMActionListItem" % c.name)
            its.sort(key=lambda x: x[0])
            lists.append((c.name, exe != "BSWM_CONDITION", its))
            list_calls[i] = [x[2] for x in its if x[1] == "BSWM_ITEM_LIST"]
        for i, c in enumerate(items["BswMActionList"]):
            if cyclic(list_calls, i):
                self.error(c.path, "%s calls itself through its items" % c.name)
        if len(self.errors) > nerr:
            return
        src_c = {"BswMEcuMIndication": "BSWM_SRC_ECUM_INDICATION", "BswMGenericRequest": "BSWM_SRC_GENERIC_REQUEST",
                 "BswMLabTimerSource": "BSWM_SRC_TIMER"}
        c = hdr
        def table(ctype, name, rows, comment):
            return ("/* %s */\nstatic const %s %s[] = {\n%s};\n" % (comment, ctype, name, "".join("    %s,\n" % r for r in rows))) if rows else ""
        c += table("BswM_PortType", "BswM_Ports", ['{ "%s", %s, %du, %du, %du, %s, %s }' % (
            p["name"], src_c[p["src"]], p["id"], p["max"], p["timer"], "BSWM_DEFERRED" if p["proc"] == "BSWM_DEFERRED" else "BSWM_IMMEDIATE",
            "%du" % p["init"] if p["init"] is not None else "BSWM_MODE_UNDEFINED")
            for p in ports], "Name, Source, RequesterId, MaxMode, Timer, Processing, InitMode")
        c += table("BswM_ConditionType", "BswM_Conditions", ['{ "%s", %du, %s, %du }' % (n, p, "TRUE" if eq else "FALSE", v) for n, p, eq, v in conds],
                   "Name, Port, Equals, Value")
        for i, (n, op, args) in enumerate(exprs):
            c += "static const BswM_ArgType BswM_Args_%d[] = { %s };   /* %s */\n" % (i, ", ".join("{ %s, %du }" % a for a in args), n)
        c += table("BswM_ExpressionType", "BswM_Expressions", ['{ "%s", %s, BswM_Args_%d, %du }' % (n, op, i, len(args))
                                                               for i, (n, op, args) in enumerate(exprs)], "Name, Operator, Args, ArgCount")
        def arg(e):
            return "{ %s, %du }" % ("BSWM_ARG_CONDITION" if e[0] == "BswMModeCondition" else "BSWM_ARG_EXPRESSION", e[1])
        c += table("BswM_RuleType", "BswM_Rules", ['{ "%s", %s, %s, %s, %s }' % (
            n, arg(e), init, "%du" % t[1] if t else "BSWM_NO_LIST", "%du" % f[1] if f else "BSWM_NO_LIST") for n, e, init, t, f in rules],
            "Name, Expression, InitState, TrueList, FalseList")
        for i, (n, trig, its) in enumerate(lists):
            c += "static const BswM_ItemType BswM_Items_%d[] = { %s };   /* %s */\n" % (
                i, ", ".join("{ %s, %du, %s }" % (k, x, "TRUE" if ab else "FALSE") for _n, k, x, ab in its), n)
        c += table("BswM_ActionListType", "BswM_Lists", ['{ "%s", %s, BswM_Items_%d, %du }' % (n, "TRUE" if trig else "FALSE", i, len(its))
                                                         for i, (n, trig, its) in enumerate(lists)], "Name, Trigger, Items, ItemCount")
        c += table("BswM_ActionType", "BswM_Actions", ['{ "%s", BSWM_ACTION_%s, %s, "%s", %du, %du }' % a for a in actions],
                   "Name, Kind, Callout, CalloutName, Timer, TimerMs")
        c += table("BswM_TimerType", "BswM_Timers", ['{ "%s" }' % t.name for t in items["BswMTimer"]], "Name")
        def ref(name, rows):
            return ("%s, %du" % (name, len(rows))) if rows else "NULL_PTR, 0u"
        c += "\nconst BswM_ConfigType BswM_Config = { TRUE, %du, %s, %s, %s, %s, %s, %s, %s };\n" % (
            period_ms, ref("BswM_Ports", ports), ref("BswM_Conditions", conds), ref("BswM_Expressions", exprs), ref("BswM_Rules", rules),
            ref("BswM_Lists", lists), ref("BswM_Actions", actions), ref("BswM_Timers", items["BswMTimer"]))
        self.files["os/BswM_Cfg.c"] = c

    # ---------------------------------------------------------------- Spi
    def need_float(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        try:
            return float(v)
        except ValueError:
            self.error(c.path + "/" + param, "%s must be a number, got '%s'" % (param, v))
            return None

    def need_bool(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        if v.lower() not in ("true", "false", "1", "0"):
            self.error(c.path + "/" + param, "%s must be true or false, got '%s'" % (param, v))
            return None
        return v.lower() in ("true", "1")

    def need_choice(self, c, param, choices):
        v = self.need(c, param)
        if v is not None and v not in choices:
            self.error(c.path + "/" + param, "%s must be %s, got '%s'" % (param, " or ".join(choices), v))
            return None
        return v

    def need_refs(self, c, param, targets, what):
        """Indices (into targets, a name -> index dict) of the containers c refers to with param, in order."""
        refs = c.refs.get(param, [])
        if not refs:
            self.error(c.path + "/" + param, "missing reference %s" % param)
            return None
        out = []
        for r in refs:
            name = r.split("/")[-1]
            if name not in targets:
                self.error(c.path + "/" + param, "refers to %s, which is not a %s" % (r, what))
                return None
            out.append(targets[name])
        return out

    def spi_ids(self, items, param, what):
        """Containers sorted by their id parameter; ids must be 0..n-1 without gaps. Returns name -> id."""
        items.sort(key=lambda it: it["id"])
        names = {}
        for i, it in enumerate(items):
            if it["id"] != i:
                self.error(it["path"] + "/" + param, "%s values must be 0..%d without gaps (they index the table)" % (param, len(items) - 1))
            names[it["name"]] = it["id"]
        return names

    def gen_spi(self, mod):
        general = walk(mod, "SpiGeneral")
        driver = walk(mod, "SpiDriver")
        if len(general) != 1 or len(driver) != 1:
            self.error(mod.path, "Spi needs exactly one SpiGeneral and one SpiDriver container")
            return
        g, drv = general[0], driver[0]
        level = self.need_int(g, "SpiLevelDelivered")
        if level is not None and level != 2:
            self.error(g.path + "/SpiLevelDelivered", "the lab driver is level 2 (synchronous and asynchronous), got %d" % level)
        buffers = self.need_int(g, "SpiChannelBuffersAllowed")
        if buffers is not None and buffers not in (0, 1, 2):
            self.error(g.path + "/SpiChannelBuffersAllowed", "must be 0 (IB), 1 (EB) or 2 (both), got %d" % buffers)
        inter_ok = self.need_bool(g, "SpiInterruptibleSeqAllowed")
        hw_api = self.need_bool(g, "SpiHwStatusApi")
        cancel_api = self.need_bool(g, "SpiCancelApi")
        miso = self.need_int(drv, "SpiLabMisoSelect")
        module = self.need_int(drv, "SpiLabModule")
        if module is not None and not 0 <= module <= 3:
            self.error(drv.path + "/SpiLabModule", "%d is outside 0..3" % module)
            module = None
        irq_prio = self.need_int(drv, "SpiLabIrqPriority")
        if irq_prio is not None and not 1 <= irq_prio <= 255:
            self.error(drv.path + "/SpiLabIrqPriority", "%d is outside 1..255" % irq_prio)
            irq_prio = None
        dma_en = self.need_bool(drv, "SpiLabDmaEnable")
        dma_tx = self.need_int(drv, "SpiLabDmaTxChannel")
        dma_rx = self.need_int(drv, "SpiLabDmaRxChannel")
        if dma_tx is not None and not 0 <= dma_tx <= 15:
            self.error(drv.path + "/SpiLabDmaTxChannel", "%d is outside 0..15" % dma_tx)
            dma_tx = None
        if dma_rx is not None and not 0 <= dma_rx <= 15:
            self.error(drv.path + "/SpiLabDmaRxChannel", "%d is outside 0..15" % dma_rx)
            dma_rx = None
        if dma_tx is not None and dma_tx == dma_rx:
            self.error(drv.path + "/SpiLabDmaRxChannel", "%d is the same channel as SpiLabDmaTxChannel (the two must differ)" % dma_rx)
            dma_rx = None
        self.spi_clock_hz = self.need_int(drv, "SpiLabModuleClockHz")
        if self.spi_clock_hz is not None and not 1000000 <= self.spi_clock_hz <= 300000000:
            self.error(drv.path + "/SpiLabModuleClockHz", "%d Hz is outside 1 MHz..300 MHz" % self.spi_clock_hz)
            self.spi_clock_hz = None
        if self.spi_clock_hz is None or module is None or irq_prio is None or None in (dma_en, dma_tx, dma_rx):
            return
        if miso is not None and not 0 <= miso <= 7:
            self.error(drv.path + "/SpiLabMisoSelect", "%d is outside 0..7" % miso)
        unit_name = "QSPI%d" % module
        for kind in ("SpiChannel", "SpiJob", "SpiSequence"):
            if len(drv.children(kind)) > SPI_MAX_TABLE:
                self.error(drv.path, "at most %d SpiChannel / SpiJob / SpiSequence containers (the lab driver's tables), got %d %s" % (
                    SPI_MAX_TABLE, len(drv.children(kind)), kind))

        devices = []
        for c in drv.children("SpiExternalDevice"):
            d = {"name": c.name, "path": c.path}
            baud = self.need_float(c, "SpiBaudrate")
            cs = self.spi_cs(c)
            pol = self.need_choice(c, "SpiCsPolarity", ["LOW", "HIGH"])
            edge = self.need_choice(c, "SpiDataShiftEdge", ["LEADING", "TRAILING"])
            idle = self.need_choice(c, "SpiShiftClockIdleLevel", ["LOW", "HIGH"])
            en = self.need_bool(c, "SpiEnableCs")
            unit = self.need(c, "SpiHwUnit")
            trail = self.need_float(c, "SpiTimeClk2Cs")
            lead = self.need_int(c, "SpiLabTimeCs2ClkNs")
            gap = self.need_int(c, "SpiLabTimeCsIdleNs")
            if None in (baud, cs, pol, edge, idle, en, unit, trail, lead, gap):
                continue
            if unit != unit_name:
                self.error(c.path + "/SpiHwUnit", "'%s' is not the SPI unit of this %s (%s)" % (unit, self.flavor, unit_name))
                continue
            d.update(cs=int(cs[2:]), en=en, high=pol == "HIGH", cpol=1 if idle == "HIGH" else 0, cpha=1 if edge == "LEADING" else 0,
                     baud=baud, lead=lead, trail=int(round(trail * 1e9)), idle=gap)
            if self.spi_timing(d):
                devices.append(d)
        econ = {}   # the QSPI keeps one configuration per ECON[n & 7]: CS lines 8 apart would share it
        for d in devices:
            other = econ.setdefault(d["cs"] % 8, d)
            if other["cs"] != d["cs"]:
                self.error(d["path"] + "/SpiCsIdentifier", "CS%d shares the QSPI configuration ECON%d (ECON[n & 7]) with CS%d of %s: "
                           "the chip-select lines of the devices must differ modulo 8" % (d["cs"], d["cs"] % 8, other["cs"], other["name"]))
        dev_index = {d["name"]: i for i, d in enumerate(devices)}

        channels = []
        for c in drv.children("SpiChannel"):
            cid = self.need_int(c, "SpiChannelId")
            kind = self.need_choice(c, "SpiChannelType", ["IB", "EB"])
            width = self.need_int(c, "SpiDataWidth")
            dflt = self.need_int(c, "SpiDefaultData")
            start = self.need_choice(c, "SpiTransferStart", ["MSB", "LSB"])
            if None in (cid, kind, width, dflt, start):
                continue
            length = self.need_int(c, "SpiIbNBuffers" if kind == "IB" else "SpiEbMaxLength")
            if length is None:
                continue
            ok = True
            if not 2 <= width <= 32:
                self.error(c.path + "/SpiDataWidth", "QSPI frames are 2..32 bits, got %d" % width)
                ok = False
            if not 0 <= dflt < (1 << max(width, 1)):
                self.error(c.path + "/SpiDefaultData", "0x%X does not fit %d bits" % (dflt, width))
                ok = False
            if not 1 <= length <= SPI_IB_POOL:
                self.error(c.path + ("/SpiIbNBuffers" if kind == "IB" else "/SpiEbMaxLength"), "%d is outside 1..%d" % (length, SPI_IB_POOL))
                ok = False
            if (kind == "IB" and buffers == 1) or (kind == "EB" and buffers == 0):
                self.error(c.path + "/SpiChannelType", "%s channels are not allowed by SpiChannelBuffersAllowed = %d" % (kind, buffers))
                ok = False
            if ok:
                channels.append({"name": c.name, "path": c.path, "id": cid, "eb": kind == "EB", "width": width, "dflt": dflt,
                                 "lsb": start == "LSB", "len": length})
        ch_names = self.spi_ids(channels, "SpiChannelId", "channel")
        off = 0
        for ch in channels:
            ch["off"] = off if not ch["eb"] else 0
            if not ch["eb"]:
                off += ch["len"]
        if off > SPI_IB_POOL:
            self.error(drv.path, "the IB channels need %d buffer elements together; the driver has %d" % (off, SPI_IB_POOL))

        jobs = []
        for c in drv.children("SpiJob"):
            jid = self.need_int(c, "SpiJobId")
            prio = self.need_int(c, "SpiJobPriority")
            dev = self.need_refs(c, "SpiDeviceAssignment", dev_index, "SpiExternalDevice")
            chans = self.need_refs(c, "SpiChannelAssignment", ch_names, "SpiChannel")
            if None in (jid, prio, dev, chans):
                continue
            if not 0 <= prio <= 3:
                self.error(c.path + "/SpiJobPriority", "%d is outside 0..3" % prio)
                continue
            notif = c.value("SpiJobEndNotification") if c.has("SpiJobEndNotification") else None
            if notif == "":
                self.error(c.path + "/SpiJobEndNotification", "notification is configured but has no function name")
                continue
            if dma_en:
                lens = {ch["id"]: ch["len"] for ch in channels}
                frames = sum(lens.get(x, 0) for x in chans)
                if frames > SPI_LAB_DMA_MAX_FRAMES:
                    self.error(c.path, "the job has %d frames (the sum of its channels' SpiIbNBuffers / SpiEbMaxLength); DMA mode stages at most %d "
                               "(SpiLabDmaEnable)" % (frames, SPI_LAB_DMA_MAX_FRAMES))
            jobs.append({"name": c.name, "path": c.path, "id": jid, "prio": prio, "dev": dev[0], "chans": chans, "notif": notif})
        job_names = self.spi_ids(jobs, "SpiJobId", "job")

        seqs = []
        for c in drv.children("SpiSequence"):
            sid = self.need_int(c, "SpiSequenceId")
            inter = self.need_bool(c, "SpiInterruptibleSequence")
            js = self.need_refs(c, "SpiJobAssignment", job_names, "SpiJob")
            if None in (sid, inter, js):
                continue
            if inter and inter_ok is False:
                self.error(c.path + "/SpiInterruptibleSequence", "interruptible sequences are not allowed by SpiInterruptibleSeqAllowed")
                continue
            if len(set(js)) != len(js):
                self.error(c.path + "/SpiJobAssignment", "a job may appear only once in a sequence")
                continue
            notif = c.value("SpiSeqEndNotification") if c.has("SpiSeqEndNotification") else None
            if notif == "":
                self.error(c.path + "/SpiSeqEndNotification", "notification is configured but has no function name")
                continue
            seqs.append({"name": c.name, "path": c.path, "id": sid, "inter": inter, "jobs": js, "notif": notif})
        self.spi_ids(seqs, "SpiSequenceId", "sequence")
        if not (devices and channels and jobs and seqs):
            if not self.errors:
                self.error(drv.path, "Spi needs at least one SpiExternalDevice, SpiChannel, SpiJob and SpiSequence")
            return
        if self.errors:
            return
        self.write_spi(devices, channels, jobs, seqs, miso, module, irq_prio, (dma_en, dma_tx, dma_rx), level, buffers, inter_ok, hw_api, cancel_api)

    def spi_cs(self, c):
        """The device's SpiCsIdentifier: CS0..CS15 (BACON.CS is 4 bits)."""
        last = 15
        v = self.need(c, "SpiCsIdentifier")
        m = re.fullmatch(r"CS(0|[1-9][0-9]?)", v) if v is not None else None
        if v is not None and (m is None or int(m.group(1)) > last):
            self.error(c.path + "/SpiCsIdentifier", "SpiCsIdentifier must be CS0..CS%d on %s, got '%s'" % (last, self.flavor.upper(), v))
            return None
        return v

    def spi_timing(self, d):
        """Prescaler fields for the device's baud rate and CS times, as a configuration tool computes them:
        the highest SCLK not above SpiBaudrate, then the shortest CS times not below the requested ones."""
        f = self.spi_clock_hz
        best = None
        for q in range(64):
            for s in range(1, 11):
                hz = f / ((q + 1) * s)
                if hz > d["baud"] * (1 + 1e-9):
                    continue
                unit_ns = (q + 1) * 1e9 / f
                # module clocks each time needs (rounded up), then whole units of (Q + 1) clocks, at least 1
                units = [max(1, -(-(-(-d[k] * f // 1000000000)) // (q + 1))) for k in ("lead", "trail", "idle")]
                if max(units) > 8:
                    continue
                key = (hz, -sum(units) * unit_ns)
                if best is None or key > best[0]:
                    best = (key, q, s, units)
        if best is None or best[0][0] < d["baud"] * 0.5:
            self.error(d["path"] + "/SpiBaudrate", "%.0f Hz with these CS times cannot be reached from fQSPI %d Hz "
                       "(the CS times share the time unit (Q+1) with the baud rate and may be at most 8 units)" % (d["baud"], f))
            return False
        (hz, _), q, s, units = best
        a = min(s - 1, 3)
        b = min(s - 1 - a, 3)
        c = s - 1 - a - b
        d["timing"] = (q << 0) | (a << 6) | (b << 8) | (c << 10)
        d["delays"] = ((units[0] - 1) << 10) | ((units[1] - 1) << 16) | ((units[2] - 1) << 4)
        notes = ["%s %d ns" % (k, round(u * (q + 1) * 1e9 / f)) for k, u in zip(("lead", "trail", "idle"), units)]
        d["hz"] = int(round(hz))
        d["note"] = "%d Hz (asked %.0f), %s" % (d["hz"], d["baud"], ", ".join(notes))
        return True

    def write_spi(self, devices, channels, jobs, seqs, miso, module, irq_prio, dma, level, buffers, inter_ok, hw_api, cancel_api):
        onoff = lambda b: "STD_ON" if b else "STD_OFF"
        h = self.header("Spi_Cfg.h") + "#ifndef SPI_CFG_H\n#define SPI_CFG_H\n\n"
        h += "#define SPI_LEVEL_DELIVERED           %du\n" % level
        h += "#define SPI_CHANNEL_BUFFERS_ALLOWED   %du\n" % buffers
        h += "#define SPI_INTERRUPTIBLE_SEQ_ALLOWED %s\n" % onoff(inter_ok)
        h += "#define SPI_HW_STATUS_API             %s\n" % onoff(hw_api)
        h += "#define SPI_CANCEL_API                %s\n\n" % onoff(cancel_api)
        for i, d in enumerate(devices):
            h += "#define SpiConf_SpiExternalDevice_%s %du   /* CS%d */\n" % (d["name"], i, d["cs"])
        for ch in channels:
            h += "#define SpiConf_SpiChannel_%s ((Spi_ChannelType)%du)\n" % (ch["name"], ch["id"])
        for j in jobs:
            h += "#define SpiConf_SpiJob_%s ((Spi_JobType)%du)\n" % (j["name"], j["id"])
        for s in seqs:
            h += "#define SpiConf_SpiSequence_%s ((Spi_SequenceType)%du)\n" % (s["name"], s["id"])
        h += "\n"
        for n in sorted({x["notif"] for x in jobs + seqs if x["notif"]}):
            h += "void %s(void);\n" % n
        h += "\nextern const Spi_ConfigType Spi_Config;\n\n#endif\n"
        c = self.header("Spi_PBcfg.c") + '#include "Spi.h"\n\n'
        c += "/* CsId, CsEnabled, CsActiveHigh, Cpol, Cpha, BaudrateHz, HwTiming (ECON fields), HwDelays (BACON fields) */\n"
        c += "static const Spi_ExternalDeviceConfigType Spi_Devices[] = {\n"
        for d in devices:
            c += "    { %du, %s, %s, %du, %du, %du, 0x%08Xu, 0x%08Xu },   /* %s: %s */\n" % (
                d["cs"], "TRUE" if d["en"] else "FALSE", "TRUE" if d["high"] else "FALSE", d["cpol"], d["cpha"], d["hz"],
                d["timing"], d["delays"], d["name"], d["note"])
        c += "};\n\n/* BufferType, DataWidth, LsbFirst, DefaultData, Length, IbOffset */\n"
        c += "static const Spi_ChannelConfigType Spi_Channels[] = {\n"
        for ch in channels:
            c += "    { %s, %du, %s, 0x%Xu, %du, %du },   /* %s */\n" % (
                "SPI_EB" if ch["eb"] else "SPI_IB", ch["width"], "TRUE" if ch["lsb"] else "FALSE", ch["dflt"], ch["len"],
                ch["off"], ch["name"])
        c += "};\n\n"
        for j in jobs:
            c += "static const Spi_ChannelType Spi_JobChannels_%s[] = { %s };\n" % (j["name"], ", ".join("%du" % x for x in j["chans"]))
        c += "\n/* Priority, Device, Channels, ChannelCount, EndNotification */\nstatic const Spi_JobConfigType Spi_Jobs[] = {\n"
        for j in jobs:
            c += "    { %du, %du, Spi_JobChannels_%s, %du, %s },   /* %s */\n" % (
                j["prio"], j["dev"], j["name"], len(j["chans"]), j["notif"] or "NULL_PTR", j["name"])
        c += "};\n\n"
        for s in seqs:
            c += "static const Spi_JobType Spi_SeqJobs_%s[] = { %s };\n" % (s["name"], ", ".join("%du" % x for x in s["jobs"]))
        c += "\n/* Interruptible, Jobs, JobCount, EndNotification */\nstatic const Spi_SequenceConfigType Spi_Sequences[] = {\n"
        for s in seqs:
            c += "    { %s, Spi_SeqJobs_%s, %du, %s },   /* %s */\n" % (
                "TRUE" if s["inter"] else "FALSE", s["name"], len(s["jobs"]), s["notif"] or "NULL_PTR", s["name"])
        c += "};\n\nconst Spi_ConfigType Spi_Config = {\n"
        c += "    Spi_Channels, %du, Spi_Jobs, %du, Spi_Sequences, %du, Spi_Devices, %du,\n" % (
            len(channels), len(jobs), len(seqs), len(devices))
        c += ("    %du,   /* SpiLabMisoSelect */\n    0u,    /* GLOBALCON.TQ */\n    %du,   /* SpiLabModule: QSPI%d */\n"
              "    %du,   /* SpiLabIrqPriority: SRPN of the RX request */\n"
              "    %s /* SpiLabDmaEnable: interrupt mode runs jobs by DMA */\n"
              "    %du,   /* SpiLabDmaTxChannel */\n    %du,   /* SpiLabDmaRxChannel */\n};\n") % (
                  miso, module, module, irq_prio, "TRUE, " if dma[0] else "FALSE,", dma[1], dma[2])
        self.files["Spi_Cfg.h"] = h
        self.files["Spi_PBcfg.c"] = c

    # ---------------------------------------------------------------- board
    def gen_board(self):
        with open(self.board_path, encoding="utf-8") as f:
            board = json.load(f)
        jumper = board.get("tcanWatchdogJumper", True)   # a lab development-board aid, default on: see the README
        if isinstance(jumper, bool):
            self.wd_jumper = jumper
        else:
            self.error(self.board_path + "/tcanWatchdogJumper", "must be true or false, got %r" % (jumper,))
        items = []
        for led in board.get("leds", []):
            pin = pin_by_name(self.flavor, led["pin"])
            if pin is None:
                self.error(self.board_path + "/leds/" + led["name"], "unknown pin '%s'" % led["pin"])
                continue
            items.append((pin, "VMCU_BOARD_LED", 1 if led.get("activeHigh", True) else 0, 0, led["name"]))
        for sw in board.get("switches", []):
            pin = pin_by_name(self.flavor, sw["pin"])
            if pin is None:
                self.error(self.board_path + "/switches/" + sw["name"], "unknown pin '%s'" % sw["pin"])
                continue
            items.append((pin, "VMCU_BOARD_SWITCH", 1 if sw.get("pullsTo", "GND") == "VDD" else 0,
                          1 if sw.get("closed", False) else 0, sw["name"]))
        h = "/* Board_Cfg.h - generated by tools/gen_config.py from %s. Do not edit. */\n" % os.path.basename(self.board_path)
        h += '#ifndef BOARD_CFG_H\n#define BOARD_CFG_H\n\n#include "vmcu.h"\n\n'
        h += "extern const Vmcu_BoardItem Board_Items[];\nextern const uint16_t       Board_Count;\n\n#endif\n"
        c = "/* Board_Cfg.c - generated by tools/gen_config.py from %s. Do not edit. */\n" % os.path.basename(self.board_path)
        c += '#include "Board_Cfg.h"\n\nconst Vmcu_BoardItem Board_Items[] = {\n'
        c += "".join('    { %du, %s, %du, %du, "%s" },   /* %s */\n' % (p, k, a, cl, n, pin_name(self.flavor, p)) for p, k, a, cl, n in items)
        c += "};\nconst uint16_t Board_Count = %du;\n" % len(items)
        self.files["Board_Cfg.h"] = h
        self.files["Board_Cfg.c"] = c

    def run(self):
        try:
            modules = read_arxml(self.arxml)
        except (ET.ParseError, OSError, AttributeError) as e:
            self.error(self.arxml, "cannot read the ARXML: %s" % e)
            return
        self.mcu, self.port_pins = [], {}
        self.chip, self.vs = None, self.preset
        if self.preset is not None:
            self.chip = self.preset["mcu"]["chip"] if self.preset["flavor"] == self.flavor else None
        if self.variant is not None:
            try:
                self.vs = load_set(self.variant)
                self.chip = self.vs["mcu"]["chip"] if self.vs["flavor"] == self.flavor else None
            except VariantError:
                pass   # gen_bench reports it
        spi = self.flavor == "aurix"   # SPC58 has no Spi module (R3b-2)
        for name in ("Mcu", "Port", "Dio", "Gpt") + (("Spi",) if spi else ()):
            if name not in modules:
                self.error(self.arxml, "no ECUC-MODULE-CONFIGURATION-VALUES with SHORT-NAME %s" % name)
        if not spi and "Spi" in modules:
            self.error(modules["Spi"].path, SPC58_NO_SPI)
        if self.errors:
            return
        self.gen_mcu(modules["Mcu"])
        self.gen_port(modules["Port"])
        self.gen_dio(modules["Dio"])
        self.gen_gpt(modules["Gpt"])
        if "Os" in modules:
            if spi:
                self.gen_os(modules["Os"])
            else:
                self.error(modules["Os"].path, SPC58_NO_OS)
        if spi and "Os" in modules:
            self.gen_ecum(modules.get("EcuM"))
            self.gen_bswm(modules.get("BswM"))
        elif "BswM" in modules:
            self.error(modules["BswM"].path, "the BswM module runs on the OS: it needs an Os module" if spi else SPC58_NO_OS)
        elif "EcuM" in modules:
            self.error(modules["EcuM"].path, "the EcuM module starts the OS: it needs an Os module" if spi else SPC58_NO_OS)
        if spi and ("Os" in modules or "Rte" in modules):
            self.gen_rte(modules.get("Rte"), "Os" in modules)
        elif "Rte" in modules:
            self.error(modules["Rte"].path, SPC58_NO_OS)
        if spi:
            self.gen_spi(modules["Spi"])
        self.gen_board()
        if self.variant is not None:
            self.gen_bench()
        elif not spi:
            self.files["Bench_Cfg.h"] = bench_h(None)   # the application's NULL bench pointer

    # ---------------------------------------------------------------- SPI bench (variant set)
    def gen_bench(self):
        try:
            vs = self.vs or load_set(self.variant)
        except VariantError as e:
            for line in str(e).splitlines():
                self.error("variant " + self.variant, line)
            return
        if vs["flavor"] != self.flavor:
            self.error("variant " + self.variant, "%s is a %s board; this configuration is for %s" % (vs["mcu"]["name"], vs["flavor"], self.flavor))
            return
        self.files["Bench_Cfg.h"] = bench_h(vs)
        self.files["Bench_Cfg.c"] = bench_c(vs, self.wd_jumper)
        self.files["Chip_Cfg.c"] = chip_c(vs["mcu"])


def chip_c(mcu):
    """Chip_Cfg.c: the Vmcu_AurixChip of an AURIX MCU variant (format 2, a real chip): its chip's pins, ALT functions
    and input-only pins from the pin table."""
    chip = mcu["chip"]
    rows = []
    for port in AURIX_PORTS:
        idx = pintable.load(chip)["ports"].get("P%02d" % port, [])
        alts = [sum(1 << n for n in pintable.alts(chip, "P%02d.%d" % (port, i))) if i in idx else 0 for i in range(16)]
        only = [i for i in idx if pintable.input_only(chip, "P%02d.%d" % (port, i))]
        rows.append((port, sum(1 << i for i in idx), alts, sum(1 << i for i in only)))
    c = "/* Chip_Cfg.c - generated by tools/gen_config.py from devices/mcu/pins/%s.json. Do not edit. */\n" % chip
    c += '#include "vmcu.h"\n\nconst Vmcu_AurixChip Vmcu_AurixChipPins = {\n    "%s",\n' % chip
    c += "    { %s },   /* pins of %s */\n" % (", ".join("0x%04Xu" % m for _, m, _, _ in rows), ", ".join("P%02d" % p for p, _, _, _ in rows))
    c += "    {   /* ALTn bits of each pin */\n"
    c += "".join("        { %s },   /* P%02d */\n" % (", ".join("0x%02Xu" % a for a in alts), p) for p, _, alts, _ in rows)
    c += "    },\n"
    c += "    { %s },   /* input-only pins */\n};\n" % ", ".join("0x%04Xu" % o for _, _, _, o in rows)
    return c


# ----------------------------------------------------------------------------- layout of the Spi configuration structs
# Target ABI for config_layout.json: 32-bit little-endian, natural alignment, 4-byte pointers, int-sized enums. ARM
# (arm-none-eabi, -fno-short-enums) stands in for TriCore; config_layout_check.c asserts every figure against the real structs.
LAYOUT_TYPES = {   # C type: (size, alignment); the typedefs of Std_Types.h and Spi.h resolved to their base
    "uint8": (1, 1), "boolean": (1, 1), "uint16": (2, 2), "uint32": (4, 4), "pointer": (4, 4), "enum": (4, 4),
    "Spi_ChannelType": (1, 1), "Spi_SequenceType": (1, 1), "Spi_JobType": (2, 2), "Spi_NumberOfDataType": (2, 2),
    "Spi_DataBufferType": (4, 4), "Spi_BufferType": (4, 4), "Spi_NotificationType": (4, 4),
}
LAYOUT_STRUCTS = [   # in the order of Spi.h
    ("Spi_ExternalDeviceConfigType", [
        ("CsId", "uint8"), ("CsEnabled", "boolean"), ("CsActiveHigh", "boolean"), ("Cpol", "uint8"), ("Cpha", "uint8"),
        ("BaudrateHz", "uint32"), ("HwTiming", "uint32"), ("HwDelays", "uint32")]),
    ("Spi_ChannelConfigType", [
        ("BufferType", "Spi_BufferType"), ("DataWidth", "uint8"), ("LsbFirst", "boolean"), ("DefaultData", "Spi_DataBufferType"),
        ("Length", "Spi_NumberOfDataType"), ("IbOffset", "uint16")]),
    ("Spi_JobConfigType", [
        ("Priority", "uint8"), ("Device", "uint8"), ("Channels", "pointer"), ("ChannelCount", "uint8"),
        ("EndNotification", "Spi_NotificationType")]),
    ("Spi_SequenceConfigType", [
        ("Interruptible", "boolean"), ("Jobs", "pointer"), ("JobCount", "uint8"), ("EndNotification", "Spi_NotificationType")]),
    ("Spi_ConfigType", [
        ("Channels", "pointer"), ("ChannelCount", "Spi_ChannelType"), ("Jobs", "pointer"), ("JobCount", "Spi_JobType"),
        ("Sequences", "pointer"), ("SequenceCount", "Spi_SequenceType"), ("Devices", "pointer"), ("DeviceCount", "uint8"),
        ("MisoSelect", "uint8"), ("TimeQuantum", "uint8"), ("Module", "uint8"), ("IrqPriority", "uint8"),
        ("DmaEnable", "boolean"), ("DmaTxChannel", "uint8"), ("DmaRxChannel", "uint8")]),
]
LAYOUT_ELEMENTS = {   # arrays the configuration points to: element type and size
    "Channels": "Spi_ChannelConfigType", "Jobs": "Spi_JobConfigType", "Sequences": "Spi_SequenceConfigType",
    "Devices": "Spi_ExternalDeviceConfigType", "JobChannels": "Spi_ChannelType", "SeqJobs": "Spi_JobType"}


def config_layout():
    """The layout of the Spi configuration structs on the target (dict, written as config_layout.json)."""
    structs = {}
    for name, fields in LAYOUT_STRUCTS:
        off, align, out = 0, 1, {}
        for f, t in fields:
            size, a = LAYOUT_TYPES[t]
            off = (off + a - 1) // a * a
            out[f] = {"offset": off, "size": size, "type": t}
            off += size
            align = max(align, a)
        structs[name] = {"size": (off + align - 1) // align * align, "align": align, "fields": out}
    elements = {}
    for k, t in LAYOUT_ELEMENTS.items():
        elements[k] = {"type": t, "size": structs[t]["size"] if t in structs else LAYOUT_TYPES[t][0]}
    return {"target": "32-bit little-endian, natural alignment, 4-byte pointers (arm-none-eabi stands in for TriCore)",
            "structs": structs, "elements": elements}


def config_layout_check_c(layout):
    """config_layout_check.c: a _Static_assert per field offset and size, per struct size and alignment, so the layout file cannot drift from Spi.h."""
    c = ("/* config_layout_check.c - generated by tools/gen_config.py from config_layout.json. Do not edit. Compiled in the target\n"
         " * build (build.py image): a failed assert means config_layout.json no longer describes the structs of Spi.h. */\n"
         '#include <stddef.h>\n#include "Spi.h"\n\n')
    for name, st in layout["structs"].items():
        c += '_Static_assert(sizeof(%s) == %d, "sizeof(%s)");\n' % (name, st["size"], name)
        c += '_Static_assert(_Alignof(%s) == %d, "_Alignof(%s)");\n' % (name, st["align"], name)
        for f, d in st["fields"].items():
            c += '_Static_assert(offsetof(%s, %s) == %d, "offsetof(%s, %s)");\n' % (name, f, d["offset"], name, f)
            c += '_Static_assert(sizeof(((%s *)0)->%s) == %d, "sizeof(%s.%s)");\n' % (name, f, d["size"], name, f)
    for k, e in layout["elements"].items():
        c += '_Static_assert(sizeof(%s) == %d, "element size %s");\n' % (e["type"], e["size"], k)
    return c


def main(argv=None):
    ap = argparse.ArgumentParser(description="EcuC ARXML -> MCAL configuration C files")
    ap.add_argument("--flavor", required=True, choices=["aurix", "spc58"])
    ap.add_argument("--arxml", required=True)
    ap.add_argument("--board", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--variant", help="variant set (one MCU variant name): also write Bench_Cfg.c|h")
    args = ap.parse_args(argv)
    g = Gen(args.flavor, args.arxml, args.board, args.variant)
    g.run()
    if g.errors:
        for e in g.errors:
            print(e)
        return 1
    os.makedirs(args.out, exist_ok=True)
    for name, text in g.files.items():
        os.makedirs(os.path.dirname(os.path.join(args.out, name)), exist_ok=True)   # os/Os_Cfg.c: the OS build's own folder
        with open(os.path.join(args.out, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("generated %d files in %s" % (len(g.files), args.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
