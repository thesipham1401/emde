#!/usr/bin/env python3
"""variants.py - the variant set: one SBC, one EEPROM and one MCU variant from devices/*/<name>.json.

    python tools/variants.py SBC-A,EE-A,aurix-1     validate a set and print its bench as C

A variant file is the single source of truth for a chip or a board: the vmcu models (through the
generated Bench_Cfg.c), and later the datasheets and the checker, all read it. Standard library only.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVICES = os.path.join(ROOT, "devices")
KINDS = ("sbc", "eeprom", "mcu")

AURIX_PORTS = [0, 2, 10, 11, 13, 14, 15, 20, 21, 22, 23, 33]
SPI_UNIT = {"aurix": "QSPI0", "spc58": "DSPI_0"}
FIFO_MAX = {"aurix": 7, "spc58": 16}
MISO_SELECT_MAX = {"aurix": 7, "spc58": 15}


class VariantError(Exception):
    """A variant file is missing, unreadable or invalid. str() is one line per problem."""


def default_set(flavor):
    return "SBC-A,EE-A,%s-1" % flavor


def pin_by_name(flavor, name):
    """Lab pin ID (port * 16 + pin) of 'P15.3' (AURIX) or 'PB2' (SPC58); None if the pin does not exist."""
    try:
        if flavor == "aurix":
            port, idx = name[1:].split(".")
            port, idx = int(port), int(idx)
            if name[0] == "P" and port in AURIX_PORTS and 0 <= idx <= 15:
                return port * 16 + idx
        else:
            port, idx = ord(name[1]) - ord("A"), int(name[2:])
            if name[0] == "P" and 0 <= port <= 7 and 0 <= idx <= 15:
                return port * 16 + idx
    except (ValueError, IndexError, TypeError):
        pass
    return None


def max_alt(flavor, pin):
    """Lab pin-capability table: highest alternate function the pin supports."""
    if flavor == "aurix":
        return 3 if pin // 16 in (0, 33) else 7
    return 4 if pin // 16 <= 3 else 2


def number(text):
    """'0xA1' or 161 -> 161."""
    return int(text, 0) if isinstance(text, str) else text


class Checker:
    def __init__(self, where):
        self.where = where
        self.problems = []

    def bad(self, key, msg):
        self.problems.append("%s: %s: %s" % (self.where, key, msg))

    def need(self, d, key, kind=int, lo=None, hi=None, choices=None, prefix=""):
        """d[key] checked for kind, range and choices; None (and a problem) if it fails. prefix names d."""
        if key not in d:
            self.bad(prefix + key, "missing")
            return None
        v = d[key]
        if kind is int:
            try:
                v = number(v)
            except ValueError:
                v = None
            if not isinstance(v, int) or isinstance(v, bool):
                self.bad(prefix + key, "must be an integer, got %r" % d[key])
                return None
            if (lo is not None and v < lo) or (hi is not None and v > hi):
                self.bad(prefix + key, "%d is outside %s..%s" % (v, lo, hi))
                return None
        elif not isinstance(v, kind):
            self.bad(prefix + key, "must be a %s, got %r" % (kind.__name__, v))
            return None
        if choices is not None and v not in choices:
            self.bad(prefix + key, "%r is not one of %s" % (v, ", ".join(str(c) for c in choices)))
            return None
        return v


def timing(c, d):
    c.need(d, "sclkMaxHz", lo=100000, hi=50000000)
    for k in ("csLeadMinNs", "csTrailMinNs", "csIdleMinNs"):
        c.need(d, k, lo=0, hi=100000)


def check_sbc(d, c):
    c.need(d, "part", str, choices=["LSBC"])
    c.need(d, "mode", lo=0, hi=3)
    bits = c.need(d, "frameBits", choices=[16, 24])
    crc = d.get("crc", "missing")
    if crc == "missing":
        c.bad("crc", "missing (null for no CRC)")
    elif bits == 24 and not isinstance(crc, dict):
        c.bad("crc", "a 24-bit frame needs {poly, init}")
    elif bits == 16 and crc is not None:
        c.bad("crc", "a 16-bit frame has no CRC: use null")
    elif isinstance(crc, dict):
        c.need(crc, "poly", lo=1, hi=255, prefix="crc.")
        c.need(crc, "init", lo=0, hi=255, prefix="crc.")
    timing(c, d)
    lo = c.need(d, "wdOpenUs", lo=0, hi=1000000)
    hi = c.need(d, "wdCloseUs", lo=1, hi=1000000)
    if lo is not None and hi is not None and lo >= hi:
        c.bad("wdCloseUs", "the window closes (%d us) before it opens (%d us)" % (hi, lo))
    c.need(d, "wdFailLimit", lo=1, hi=15)
    c.need(d, "devId", lo=0, hi=255)


def check_eeprom(d, c):
    c.need(d, "part", str, choices=["LEE25"])
    c.need(d, "addressBytes", choices=[2, 3])
    page = c.need(d, "pageSize", choices=[16, 32, 64, 128, 256])
    size = c.need(d, "sizeBytes", lo=1024, hi=131072)
    if page and size and size % page:
        c.bad("sizeBytes", "%d is not a whole number of %d-byte pages" % (size, page))
    c.need(d, "twcUs", lo=1, hi=20000)
    timing(c, d)


def check_mcu(d, c):
    flavor = c.need(d, "flavor", str, choices=["aurix", "spc58"])
    if flavor is None:
        return
    c.need(d, "spiUnit", str, choices=[SPI_UNIT[flavor]])
    c.need(d, "spiClockHz", lo=1000000, hi=300000000)
    c.need(d, "fifoDepth", lo=1, hi=FIFO_MAX[flavor])
    pins = d.get("pins")
    if not isinstance(pins, dict):
        c.bad("pins", "missing")
        return
    used = {}
    for sig in ("sclk", "mosi", "miso", "cs0", "cs1"):
        p = pins.get(sig)
        if not isinstance(p, dict):
            c.bad("pins." + sig, "missing")
            continue
        pin = pin_by_name(flavor, p.get("pin"))
        if pin is None:
            c.bad("pins.%s.pin" % sig, "%r is not a pin of this %s" % (p.get("pin"), flavor))
            continue
        if pin in used:
            c.bad("pins.%s.pin" % sig, "%s is already used by %s" % (p["pin"], used[pin]))
        used[pin] = sig
        if sig == "miso":
            c.need(p, "select", lo=0, hi=MISO_SELECT_MAX[flavor], prefix="pins.miso.")
        else:
            c.need(p, "alt", lo=1, hi=max_alt(flavor, pin), prefix="pins.%s." % sig)
    board = d.get("board")
    if not isinstance(board, dict):
        c.bad("board", "missing")
        return
    a = c.need(board, "sbcCs", choices=[0, 1], prefix="board.")
    b = c.need(board, "eepromCs", choices=[0, 1], prefix="board.")
    if a is not None and a == b:
        c.bad("board.eepromCs", "the SBC and the EEPROM cannot share CS%d" % a)
    c.need(board, "misoPull", str, choices=["NONE", "UP", "DOWN"], prefix="board.")


CHECK = {"sbc": check_sbc, "eeprom": check_eeprom, "mcu": check_mcu}


def load(kind, name):
    path = os.path.join(DEVICES, kind, name + ".json")
    rel = "devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path):
        have = sorted(f[:-5] for f in os.listdir(os.path.join(DEVICES, kind)) if f.endswith(".json"))
        raise VariantError("%s: no such %s variant (have %s)" % (rel, kind, ", ".join(have)))
    try:
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
    except ValueError as e:
        raise VariantError("%s: not valid JSON: %s" % (rel, e))
    c = Checker(rel)
    if d.get("name") != name:
        c.bad("name", "must be %r (the file name)" % name)
    CHECK[kind](d, c)
    if c.problems:
        raise VariantError("\n".join(c.problems))
    return d


def load_set(spec):
    """'SBC-A,EE-A,aurix-1' -> {'name', 'sbc', 'eeprom', 'mcu', 'flavor'}; raises VariantError."""
    names = [n.strip() for n in spec.split(",")]
    if len(names) != 3:
        raise VariantError("a variant set is SBC,EEPROM,MCU (for example %s), got %r" % (default_set("aurix"), spec))
    problems, parts = [], {}
    for kind, name in zip(KINDS, names):
        try:
            parts[kind] = load(kind, name)
        except VariantError as e:
            problems.append(str(e))
    if problems:
        raise VariantError("\n".join(problems))
    parts["name"] = ",".join(names)
    parts["flavor"] = parts["mcu"]["flavor"]
    return parts


def bench_c(vs):
    """Bench_Cfg.c: the Vmcu_SpiBench the vmcu models use for this variant set."""
    sbc, ee, mcu = vs["sbc"], vs["eeprom"], vs["mcu"]
    fl, pins, board = mcu["flavor"], mcu["pins"], mcu["board"]
    pid = {s: pin_by_name(fl, pins[s]["pin"]) for s in ("sclk", "mosi", "miso", "cs0", "cs1")}
    crc = sbc["crc"] or {"poly": 0, "init": 0}
    lines = [
        "/* Bench_Cfg.c - generated by tools/gen_config.py from the variant set %s. Do not edit. */" % vs["name"],
        '#include "Bench_Cfg.h"',
        "",
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
        "    /* %s: sclk, mosi, miso, cs0/cs1, alts, MISO select, board pull on MISO, f%s, FIFO depth */" % (
            mcu["name"], "QSPI" if fl == "aurix" else "PER"),
        "    { %du, %du, %du, { %du, %du }, %du, %du, { %du, %du }, %du, VMCU_PULL_%s, %du, %du }," % (
            pid["sclk"], pid["mosi"], pid["miso"], pid["cs0"], pid["cs1"], pins["sclk"]["alt"], pins["mosi"]["alt"],
            pins["cs0"]["alt"], pins["cs1"]["alt"], pins["miso"]["select"], board["misoPull"], mcu["spiClockHz"],
            mcu["fifoDepth"]),
        "    /* %s: cpol, cpha, frame bits, crc, poly, init, DEV_ID, fail limit, fSCLK max, lead, trail, idle (ns), window (us) */" % sbc["name"],
        "    { %du, %du, %du, %du, 0x%02Xu, 0x%02Xu, 0x%02Xu, %du, %du, %du, %du, %du, %du, %du }," % (
            sbc["mode"] >> 1, sbc["mode"] & 1, sbc["frameBits"], 1 if sbc["crc"] else 0, number(crc["poly"]),
            number(crc["init"]), number(sbc["devId"]), sbc["wdFailLimit"], sbc["sclkMaxHz"], sbc["csLeadMinNs"],
            sbc["csTrailMinNs"], sbc["csIdleMinNs"], sbc["wdOpenUs"], sbc["wdCloseUs"]),
        "    %du,   /* the board connects the SBC to CS%d */" % (board["sbcCs"], board["sbcCs"]),
        "    /* %s: address bytes, page, size, tWC (ns), fSCLK max, lead, trail, idle (ns) */" % ee["name"],
        "    { %du, %du, %du, %du, %du, %du, %du, %du }," % (
            ee["addressBytes"], ee["pageSize"], ee["sizeBytes"], ee["twcUs"] * 1000, ee["sclkMaxHz"], ee["csLeadMinNs"],
            ee["csTrailMinNs"], ee["csIdleMinNs"]),
        "    %du,   /* the board connects the EEPROM to CS%d */" % (board["eepromCs"], board["eepromCs"]),
        "};",
        "",
    ]
    return "\n".join(lines)


def bench_h(vs):
    return ("/* Bench_Cfg.h - generated by tools/gen_config.py. Do not edit. */\n"
            "#ifndef BENCH_CFG_H\n#define BENCH_CFG_H\n\n#include \"vmcu.h\"\n\n"
            "#define BENCH_VARIANT \"%s\"\n\n"
            "extern const Vmcu_SpiBench Bench_Config;   /* register it with Vmcu_SetSpiBench before Vmcu_Reset/Vmcu_Start */\n\n"
            "#endif\n" % vs["name"])


def main(argv):
    if len(argv) != 1:
        print(__doc__.strip())
        return 2
    try:
        vs = load_set(argv[0])
    except VariantError as e:
        print("ERROR " + str(e).replace("\n", "\nERROR "))
        return 1
    print(bench_c(vs))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
