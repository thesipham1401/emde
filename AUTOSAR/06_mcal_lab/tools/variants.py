#!/usr/bin/env python3
"""variants.py - the variant set: one MCU variant from devices/mcu/<name>.json.

    python tools/variants.py aurix-1        validate a set and print its bench as C
    python tools/variants.py seed:7:aurix   the same for a random set

A variant file is the single source of truth for a board: the vmcu models (through the generated Bench_Cfg.c),
the datasheets and the checker all read it. The chips on the board, the TCAN2451 and the L9966, are real parts
whose facts are fixed constants (refcfg.CHIP_FACTS, tools/datasheet.py), not variant files.
An MCU variant with a "chip" field (format 2) describes a board of real parts: its pins come from the chip's pin
table (devices/mcu/pins/<chip>.json), and load() adds the keys (spiUnit, pins, board.csLines) the rest of the
tools read, with the ALT numbers and the MISO select looked up there. AURIX MCU variants must be format 2
(the format 1 variant, one without a chip, is retired; SPC58 has no SPI board and so no MCU variant).
A variant set is one MCU variant name: aurix-1, aurix-2 or seed:N:aurix. A random set draws every
parameter from the ranges of the shipped files with a generator seeded by N (an AURIX board from the pin tables:
chip, QSPI module, pin options, side pins, straps and sensors, see random_board), then proves the set solvable
(refcfg.solve); a set that is not is drawn again. Test-only boards (fixtures, such as aurix-fx-q2 on QSPI2)
live in tests/devices/mcu/: load() finds them by name, the listings leave them out.
Standard library only.
"""
import json
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pintable  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVICES = os.path.join(ROOT, "devices")
FIXTURE_DEVICES = os.path.join(ROOT, "tests", "devices")   # test-only variants, found by name only
KINDS = ("mcu",)

AURIX_PORTS = [0, 2, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23, 32, 33, 34]   # the order of Vmcu_AurixPortNumbers (aurix.c)
FIFO_MAX = 7

SEED_SET = re.compile(r"^seed:(\d{1,9}):(aurix)$")
SEED_DRAWS = 20                                           # draws per seed before giving up
RANDOM_CLOCKS = [80000000, 100000000]


class VariantError(Exception):
    """A variant file is missing, unreadable or invalid. str() is one line per problem."""


def default_set(flavor):
    """The default variant set of a flavour: aurix-1; None for SPC58, which has no SPI board and no variant set."""
    return "aurix-1" if flavor == "aurix" else None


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


NEEDS_CHIP = ('an MCU variant needs "chip" (see devices/mcu/aurix-1.json): variants without a chip, '
              'the format 1 lab boards, are retired')


def check_mcu(d, c):
    if "chip" not in d:
        c.problems.append("%s: %s" % (c.where, NEEDS_CHIP))
        return
    check_board_mcu(d, c)


# ----------------------------------------------------------------------------- format 2: a board of real parts
QSPI_MODULES = ["QSPI0", "QSPI1", "QSPI2", "QSPI3"]
CTRL_CFG = ["LOW", "HIGH", "OPEN"]                 # L9966 CTRL_CFG strap: LOW = chip address 10b, else 11b
SENSOR_KINDS = ["switch", "ntc", "pot"]
SENSOR_FIELDS = {"switch": ("to", "closed"), "ntc": ("r25", "beta", "celsius"), "pot": ("mv",)}
SENSOR_RANGE = {"switch": (0, 1), "ntc": (-40, 150), "pot": (0, 5000)}   # Board_SetSensor's ranges (vmcu/board.c)
SENSOR_CODE = {"switch": "VMCU_SENSOR_SWITCH", "ntc": "VMCU_SENSOR_NTC", "pot": "VMCU_SENSOR_POT"}
L9966_IO_MAX = 12                                  # sensors on IO1..IO12
L9966_NAMES = "ABC"                                # the board's names of L9966 0, 1, 2


CS_ROLES = (("tcan", "csTcan"), ("l9966Pair", "csPair"), ("l9966C", "csC"))   # (board.cs key, mcu.pins key) of a format-2 board


def cs_keys(mcu):
    """The mcu.pins keys of the chip-select outputs: csTcan, csPair, csC."""
    return tuple(k for _, k in CS_ROLES)


def slso_of(chip, pin, module):
    """n of the QSPIx_SLSOn output the pin has for module, None if it has none."""
    for sig in pintable.alts(chip, pin).values():
        m = re.fullmatch(r"%s_SLSO(\d+)" % module, sig)
        if m:
            return int(m.group(1))
    return None


PARTNER_PARTS = ["TJA1463"]
PARTNER_WUP_MAX_MS = 3600000                       # one hour of simulated time is plenty for a lab run


def check_partner(d, c):
    """The optional "partner": the CAN node on the bus that wakes the TCAN2451, { "part": "TJA1463", "wupAtMs": N }:
    it sends one wake-up pattern at N ms of simulated time (N = 0 is the start)."""
    if "partner" not in d:
        return
    p = d["partner"]
    if not isinstance(p, dict):
        c.bad("partner", "must be an object { \"part\": \"TJA1463\", \"wupAtMs\": N }, got %r" % (p,))
        return
    c.need(p, "part", str, choices=PARTNER_PARTS, prefix="partner.")
    c.need(p, "wupAtMs", lo=0, hi=PARTNER_WUP_MAX_MS, prefix="partner.")
    for k in sorted(p):
        if k not in ("part", "wupAtMs"):
            c.bad("partner." + k, "is not a field of a partner (part, wupAtMs)")


def check_board_mcu(d, c):
    """Format 2: the board's QSPI module, its pins, the chips' side pins and the sensors, against the pin table."""
    c.need(d, "flavor", str, choices=["aurix"])
    chip = c.need(d, "chip", str, choices=pintable.chips())
    c.need(d, "spiClockHz", lo=1000000, hi=300000000)
    c.need(d, "fifoDepth", lo=1, hi=FIFO_MAX)
    check_partner(d, c)
    b = d.get("board")
    if chip is None or not isinstance(b, dict):
        if not isinstance(b, dict):
            c.bad("board", "missing")
        return
    q = c.need(b, "qspi", str, choices=QSPI_MODULES, prefix="board.")
    used = {}

    def pin(key, value, share=False, out=False):
        """value checked as a pin of the chip (an output pin must not be input-only); returns it or None."""
        if not isinstance(value, str) or pintable.row(chip, value) is None:
            c.bad(key, "%r is not a pin of the %s %s" % (value, pintable.load(chip)["doc"].split()[0], pintable.load(chip)["package"]))
            return None
        if out and pintable.input_only(chip, value):
            c.bad(key, "%s is input-only (%s: no O0); it cannot be an output" % (value, pintable.cite(chip, value)))
            return None
        if value in used and not (share and used[value].startswith("board.pins.l9966Rst")):
            c.bad(key, "%s is already used by %s" % (value, used[value]))
        used.setdefault(value, key)
        return value

    if q is not None:
        for key, fn in (("sclk", "SCLK"), ("mtsr", "MTSR")):
            p = pin("board." + key, b.get(key), out=True)
            if p and pintable.alt_of(chip, p, "%s_%s" % (q, fn)) is None:
                c.bad("board." + key, "%s has no %s_%s output (%s)" % (p, q, fn, pintable.cite(chip, p)))
        p = pin("board.mrst", b.get("mrst"))
        if p and pintable.input_letter(chip, p, q + "_MRST") is None:
            c.bad("board.mrst", "%s has no %s_MRST input (%s)" % (p, q, pintable.cite(chip, p)))
        cs = b.get("cs")
        if not isinstance(cs, dict):
            c.bad("board.cs", "missing")
        else:
            seen, econ = {}, {}
            for key in ("tcan", "l9966Pair", "l9966C"):
                p = pin("board.cs." + key, cs.get(key), out=True)
                n = slso_of(chip, p, q) if p else None
                if p and n is None:
                    c.bad("board.cs." + key, "%s has no %s_SLSOn output (%s)" % (p, q, pintable.cite(chip, p)))
                elif n is not None and n in seen:
                    c.bad("board.cs." + key, "%s is %s_SLSO%d, like cs.%s" % (p, q, n, seen[n]))
                elif n is not None and n % 8 in econ:   # the QSPI keeps one configuration per ECON[cs & 7]
                    c.bad("board.cs." + key, "%s is %s_SLSO%d, which shares ECON%d with cs.%s (SLSO%d): the three CS lines "
                                             "must differ modulo 8" % (p, q, n, n % 8, econ[n % 8][0], econ[n % 8][1]))
                elif n is not None:
                    seen[n] = key
                    econ[n % 8] = (key, n)
    side = b.get("pins")
    if not isinstance(side, dict):
        c.bad("board.pins", "missing")
    else:
        for key, share in (("l9966Rst", True), ("l9966Int", False)):   # RST lines are outputs (and may be shared), INT inputs
            v = side.get(key)
            if not isinstance(v, list) or len(v) != 3:
                c.bad("board.pins." + key, "must list one pin for each of the 3 L9966")
                continue
            for i, p in enumerate(v):
                pin("board.pins.%s[%d]" % (key, i), p, share, out=share)
        pin("board.pins.l9966Sync", side.get("l9966Sync"), out=True)
        if "tcanNint" not in side:
            c.bad("board.pins.tcanNint", "missing")
        else:
            pin("board.pins.tcanNint", side["tcanNint"])   # an open-drain input of the MCU: any pin of the table
        if side.get("tcanNrst") != "ESR0":
            c.bad("board.pins.tcanNrst", 'tcanNrst: only "ESR0" (the MCU reset input) is possible')
    chips = b.get("l9966")
    if not isinstance(chips, list) or len(chips) != 3:
        c.bad("board.l9966", "must list the 3 L9966")
    else:
        for i, x in enumerate(chips):
            if not isinstance(x, dict):
                c.bad("board.l9966[%d]" % i, "must be an object")
                continue
            c.need(x, "ctrlCfg", str, choices=CTRL_CFG, prefix="board.l9966[%d]." % i)
        if all(isinstance(x, dict) for x in chips[:2]) and (chips[0].get("ctrlCfg") == "LOW") == (chips[1].get("ctrlCfg") == "LOW"):
            c.bad("board.l9966", "L9966 0 and 1 share a chip select: one needs CTRL_CFG LOW (address 10b), the other HIGH or OPEN (address 11b)")
    sensors = b.get("sensors")
    if not isinstance(sensors, list):
        c.bad("board.sensors", "missing")
    else:
        names = set()
        for i, s in enumerate(sensors):
            pre = "board.sensors[%d]." % i
            if not isinstance(s, dict):
                c.bad(pre[:-1], "must be an object")
                continue
            c.need(s, "chip", lo=0, hi=2, prefix=pre)
            c.need(s, "io", lo=1, hi=L9966_IO_MAX, prefix=pre)
            kind = c.need(s, "kind", str, choices=SENSOR_KINDS, prefix=pre)
            if kind == "switch":
                c.need(s, "to", str, choices=["BAT", "GND"], prefix=pre)
                c.need(s, "closed", bool, prefix=pre)
            elif kind == "ntc":
                c.need(s, "r25", lo=1, hi=10000000, prefix=pre)
                c.need(s, "beta", lo=1, hi=65535, prefix=pre)
                c.need(s, "celsius", lo=SENSOR_RANGE["ntc"][0], hi=SENSOR_RANGE["ntc"][1], prefix=pre)
            elif kind == "pot":
                c.need(s, "mv", lo=SENSOR_RANGE["pot"][0], hi=SENSOR_RANGE["pot"][1], prefix=pre)
            if kind is not None:
                for k in sorted(f for fs in SENSOR_FIELDS.values() for f in fs):
                    if k in s and k not in SENSOR_FIELDS[kind]:
                        c.bad(pre + k, "is not a field of a sensor of kind %s" % kind)
            name = c.need(s, "name", str, prefix=pre)
            if name is not None and not re.fullmatch(r"[A-Za-z0-9_]{1,31}", name):
                c.bad(pre + "name", "%r must be 1-31 letters, digits or _" % name)
            if name in names:
                c.bad(pre + "name", "%r is used twice" % name)
            names.add(name)
        where = [(s.get("chip"), s.get("io")) for s in sensors if isinstance(s, dict)]
        if len(set(where)) != len(where):
            c.bad("board.sensors", "two sensors on the same L9966 IO pin")
    c.need(b, "misoPull", str, choices=["NONE", "UP", "DOWN"], prefix="board.")


def expand(d):
    """Adds to a valid format-2 MCU variant the keys the rest of the tools read: spiUnit, pins (sclk, mosi, miso and
    the chip-select pins csTcan, csPair, csC, with ALT numbers and the MISO select from the pin table) and
    board.csLines (the SLSOn number, the CS line of the SPI wire, of each chip-select role)."""
    chip, b = d["chip"], d["board"]
    q = b["qspi"]
    d["spiUnit"] = q
    d["pins"] = {
        "sclk": {"pin": b["sclk"], "alt": pintable.alt_of(chip, b["sclk"], q + "_SCLK")},
        "mosi": {"pin": b["mtsr"], "alt": pintable.alt_of(chip, b["mtsr"], q + "_MTSR")},
        "miso": {"pin": b["mrst"], "select": ord(pintable.input_letter(chip, b["mrst"], q + "_MRST")) - ord("A")},
    }
    b["csLines"] = {}
    for role, key in CS_ROLES:
        p = b["cs"][role]
        n = slso_of(chip, p, q)
        d["pins"][key] = {"pin": p, "alt": pintable.alt_of(chip, p, "%s_SLSO%d" % (q, n))}
        b["csLines"][role] = n
    return d


CHECK = {"mcu": check_mcu}


def validate(kind, d, where):
    """Problems of one variant (dict) against the schema of its kind; where names it in the messages."""
    c = Checker(where)
    CHECK[kind](d, c)
    return c.problems


def load(kind, name):
    path = os.path.join(DEVICES, kind, name + ".json")
    rel = "devices/%s/%s.json" % (kind, name)
    if not os.path.isfile(path) and os.path.isfile(os.path.join(FIXTURE_DEVICES, kind, name + ".json")):
        path = os.path.join(FIXTURE_DEVICES, kind, name + ".json")
        rel = "tests/devices/%s/%s.json" % (kind, name)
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
    problems = c.problems + validate(kind, d, rel)
    if problems:
        raise VariantError("\n".join(problems))
    return expand(d)


def pin_text(flavor, pin):
    """Lab pin ID -> 'P15.3' (AURIX) or 'PB2' (SPC58)."""
    return "P%02d.%d" % (pin // 16, pin % 16) if flavor == "aurix" else "P%s%d" % (chr(ord("A") + pin // 16), pin % 16)


# ----------------------------------------------------------------------------- seeded real boards (format 2)
SEED_CHIPS = ["tc36x", "tc33x"]
# pins a seed never uses: the step 7 LED and switch of config/aurix/board.json (P00.5, P00.7), the test fixture's own
# pins (its second LED and switch P00.6 and P00.8, the Flex pin P10.5), its Dio bus P13.0-P13.3, P00.9 (the pin id 9
# that tests/test_port.c and test_dio.c use as "not configured"), and the debug pins:
# JTAG TDI/TDO (P21.6, P21.7) and TESTMODE (P20.2), which a board keeps for the debugger
SEED_RESERVED = ["P00.5", "P00.6", "P00.7", "P00.8", "P10.5", "P13.0", "P13.1", "P13.2", "P13.3", "P00.9", "P21.6", "P21.7", "P20.2"]
SEED_SENSOR_NAMES = {
    "switch": ["BrakeSw", "ClutchSw", "DoorSw", "HoodSw", "OilPressSw", "ParkBrakeSw", "SeatBeltSw", "TrunkSw"],
    "ntc": ["CabinTemp", "CoolantTemp", "FuelTemp", "IntakeAirTemp", "OilTemp", "OutsideTemp"],
    "pot": ["FuelLevel", "MirrorPos", "PedalPos", "SeatPos", "SteerAngle", "ThrottlePos"],
}
SEED_NTC = {"r25": [2200, 4700, 10000], "beta": [3380, 3435, 3950]}


def seed_options(chip, q):
    """([(slot, [pins])], {pin: n mod 8}) of module q on chip, the reserved pins left out: MRST, SCLK, MTSR and
    three chip-select slots that each take any SLSOn pin (the QSPI selects ECON[n & 7]: the three differ modulo 8, see
    _assign). Outputs never use an input-only pin."""
    pins = [p for p in pintable.load(chip)["pins"] if p not in SEED_RESERVED]
    out = [p for p in pins if not pintable.input_only(chip, p)]
    slso = {p: slso_of(chip, p, q) for p in out}
    return [("mrst", [p for p in pins if pintable.input_letter(chip, p, q + "_MRST")]),
            ("sclk", [p for p in out if pintable.alt_of(chip, p, q + "_SCLK")]),
            ("mtsr", [p for p in out if pintable.alt_of(chip, p, q + "_MTSR")]),
            ("csTcan", [p for p in out if slso[p] is not None]),
            ("csPair", [p for p in out if slso[p] is not None]),
            ("csC", [p for p in out if slso[p] is not None])], {p: n % 8 for p, n in slso.items() if n is not None}


def _assign(rng, slots, mods, used=frozenset(), econ=frozenset()):
    """One pin per slot, no pin twice, the chip-select slots (cs...) on pins whose SLSO numbers differ modulo 8 (mods),
    each slot's pin picked at random among those that leave the later slots a pin; None if there is no such
    assignment. rng is None: only whether one exists (no randomness used)."""
    if not slots:
        return []
    name, options = slots[0]
    cs = name.startswith("cs")
    options = [p for p in options if p not in used and not (cs and mods[p] in econ)]
    if rng is not None:
        rng.shuffle(options)
    for p in options:
        rest = _assign(rng, slots[1:], mods, used | {p}, econ | {mods[p]} if cs else econ)
        if rest is not None:
            return [(name, p)] + rest
    return None


def seed_modules(chip):
    """The QSPI modules of chip a seed may draw: those with an SCLK, an MTSR, an MRST and three SLSO outputs that differ
    modulo 8, all on distinct pins."""
    return [q for q in QSPI_MODULES if _assign(None, *seed_options(chip, q)) is not None]


def random_board(rng, seed):
    """One draw of a format 2 AURIX MCU variant (a board of real parts) from the pin tables."""
    chip = rng.choice(SEED_CHIPS)
    q = rng.choice(seed_modules(chip))
    spi = dict(_assign(rng, *seed_options(chip, q)))
    used = set(spi.values())
    free = [p for p in pintable.load(chip)["pins"] if p not in SEED_RESERVED and p not in used]
    outs = [p for p in free if not pintable.input_only(chip, p)]
    shared = rng.random() < 0.5                       # L9966 A and B share one RST line, or each chip has its own
    drive = rng.sample(outs, 3 if shared else 4)      # RST lines, then SYNC
    rst = [drive[0], drive[0], drive[1]] if shared else drive[:3]
    sync = drive[-1]
    ints = rng.sample([p for p in free if p not in drive], 3)   # INT lines are inputs: any pin of the table
    pair_cfg = ["LOW", rng.choice(["HIGH", "OPEN"])]
    rng.shuffle(pair_cfg)
    l9966 = [{"ctrlCfg": x} for x in pair_cfg + [rng.choice(CTRL_CFG)]]
    slots = rng.sample([(c, io) for c in range(3) for io in range(1, L9966_IO_MAX + 1)], rng.randint(3, 5))
    names = {k: rng.sample(v, len(v)) for k, v in sorted(SEED_SENSOR_NAMES.items())}
    sensors = []
    for c, io in slots:
        kind = rng.choice(SENSOR_KINDS)
        s = {"chip": c, "io": io, "kind": kind, "name": names[kind].pop()}
        if kind == "switch":
            s.update(to=rng.choice(["BAT", "GND"]), closed=rng.random() < 0.5)
        elif kind == "ntc":
            s.update(r25=rng.choice(SEED_NTC["r25"]), beta=rng.choice(SEED_NTC["beta"]),
                     celsius=rng.randint(*SENSOR_RANGE["ntc"]))
        else:
            s.update(mv=rng.randint(*SENSOR_RANGE["pot"]))
        sensors.append(s)
    # the TCAN2451's nINT, drawn last so that the rest of every seed's board is as before: an input, any free pin
    nint = rng.choice([p for p in free if p not in drive and p not in ints])
    return {
        "name": "aurix-s%d" % seed, "flavor": "aurix", "chip": chip,
        "spiClockHz": rng.choice(RANDOM_CLOCKS), "fifoDepth": rng.randint(4, 6),
        "board": {
            "qspi": q, "sclk": spi["sclk"], "mtsr": spi["mtsr"], "mrst": spi["mrst"],
            "cs": {"tcan": spi["csTcan"], "l9966Pair": spi["csPair"], "l9966C": spi["csC"]},
            "pins": {"l9966Rst": rst, "l9966Sync": sync, "l9966Int": ints,
                     "tcanNint": nint, "tcanNrst": "ESR0"},
            "l9966": l9966, "sensors": sensors, "misoPull": rng.choice(["NONE", "UP", "DOWN"]),
        },
    }


def random_set(seed, flavor):
    """The random set seed:<seed>:<flavor>: the first draw that is valid and solvable."""
    from refcfg import solve   # refcfg needs gen_config, which needs this module
    for draw in range(SEED_DRAWS):
        rng = random.Random("%d/%s/%d" % (seed, flavor, draw))
        mcu = random_board(rng, seed)
        problems = validate("mcu", mcu, "seed %d" % seed)
        if problems:
            raise VariantError("\n".join(problems))   # a draw outside the schema is a bug in random_board
        vs = {"mcu": expand(mcu), "name": "seed:%d:%s" % (seed, flavor), "flavor": flavor, "draw": draw}
        if not solve(vs):
            return vs
    raise VariantError("seed:%d:%s: no solvable set in %d draws" % (seed, flavor, SEED_DRAWS))


SET_FORM_RETIRED = ("a variant set is now one MCU variant name (for example aurix-1 or seed:7:aurix); "
                    "the SBC and EEPROM are retired")
NO_SPC58_SETS = "SPC58 has no SPI steps and no board variants: only AURIX has variant sets (aurix-1, aurix-2, seed:N:aurix)"


def load_set(spec):
    """'aurix-1', 'aurix-2' or 'seed:7:aurix' -> {'name', 'mcu', 'flavor'}; raises VariantError. A set of
    several names (the old SBC,EEPROM,MCU form) is refused."""
    name = spec.strip()
    if name.startswith("spc58") or name.endswith(":spc58"):
        raise VariantError(NO_SPC58_SETS)
    m = SEED_SET.match(name)
    if m:
        return random_set(int(m.group(1)), m.group(2))
    if "," in name:
        raise VariantError(SET_FORM_RETIRED)
    if name.startswith("seed:"):
        raise VariantError("a random set is seed:N:<flavor> (for example seed:7:aurix), got %r" % spec)
    mcu = load("mcu", name)
    return {"mcu": mcu, "name": name, "flavor": mcu["flavor"]}


def spi_module(mcu):
    """The number of the SPI module the MCU variant's board uses: n of QSPIn."""
    return int(mcu["spiUnit"][-1])


def cs_wiring(mcu):
    """[(wire line, pin, alt)] of the chip-select outputs of mcu, one per line: the SLSOn numbers of the three chips."""
    fl, pins = mcu["flavor"], mcu["pins"]
    lines = [mcu["board"]["csLines"][role] for role, _ in CS_ROLES]
    return [(n, pin_by_name(fl, pins[k]["pin"]), pins[k]["alt"]) for n, k in zip(lines, cs_keys(mcu))]


def bench_c(vs, wd_jumper=True):
    """Bench_Cfg.c: the Vmcu_SpiBench the vmcu models use for this variant set. The chips beside the bench sit on the
    wire (Vmcu_ChipBoard.cs); wd_jumper is the lab board's TCAN2451 watchdog jumper (board.json tcanWatchdogJumper)."""
    mcu = vs["mcu"]
    fl, pins, board = mcu["flavor"], mcu["pins"], mcu["board"]
    pid = {s: pin_by_name(fl, pins[s]["pin"]) for s in ("sclk", "mosi", "miso")}
    cs_pin, cs_alt = ["VMCU_PIN_NONE"] * 16, [0] * 16
    for n, p, a in cs_wiring(mcu):
        cs_pin[n], cs_alt[n] = "%du" % p, a
    lines = [
        "/* Bench_Cfg.c - generated by tools/gen_config.py from the variant set %s. Do not edit. */" % vs["name"],
        '#include "Bench_Cfg.h"',
        "",
    ] + chip_board_c(mcu, wd_jumper) + [
        "const Vmcu_SpiBench Bench_Config = {",
        '    "%s",' % vs["name"],
        "    /* %s: sclk, mosi, miso, the 16 CS line pins (%s, the rest VMCU_PIN_NONE), alts, MISO select, board pull on MISO, f%s, FIFO depth, module (%s) */" % (
            mcu["name"], ", ".join("line %d %s" % (n, pin_text(fl, p)) for n, p, _ in cs_wiring(mcu)),
            "QSPI", mcu["spiUnit"]),
        "    { %du, %du, %du, { %s }, %du, %du, { %s }, %du, VMCU_PULL_%s, %du, %du, %du }," % (
            pid["sclk"], pid["mosi"], pid["miso"], ", ".join(cs_pin), pins["sclk"]["alt"], pins["mosi"]["alt"],
            ", ".join("%du" % a for a in cs_alt[:max(n for n, _, _ in cs_wiring(mcu)) + 1]), pins["miso"]["select"], board["misoPull"], mcu["spiClockHz"],
            mcu["fifoDepth"], spi_module(mcu)),
        "    &s_chips,",
        "};",
        "",
    ]
    return "\n".join(lines)


def chip_nets(mcu):
    """[(net, MCU pin, kind, [L9966 indexes])] of the side pins on a format-2 board; kind RST, SYNC or INT.
    Chips that share a RST pin share one net. The TCAN2451's nets have the chip list ["TCAN"]: TCAN_nINT (INT, an MCU
    pin) and TCAN_nRST (RST, to the MCU reset input "ESR0", which is no pin of the table)."""
    side = mcu["board"]["pins"]
    rst = {}
    for i, p in enumerate(side["l9966Rst"]):
        rst.setdefault(p, []).append(i)
    nets = [("L9966_RST_" + "".join(L9966_NAMES[i] for i in chips), p, "RST", chips) for p, chips in rst.items()]
    nets.append(("L9966_SYNC", side["l9966Sync"], "SYNC", list(range(len(side["l9966Rst"])))))
    nets += [("L9966_INT_" + L9966_NAMES[i], p, "INT", [i]) for i, p in enumerate(side["l9966Int"])]
    nets += [("TCAN_nINT", side["tcanNint"], "INT", ["TCAN"]), ("TCAN_nRST", side["tcanNrst"], "RST", ["TCAN"])]
    return nets


def sensor_value(s):
    """The sensor's value at reset as Board_SetSensor takes it: 0/1 for a switch, deg C for an NTC, mV for a pot."""
    return {"switch": lambda: 1 if s["closed"] else 0, "ntc": lambda: s["celsius"], "pot": lambda: s["mv"]}[s["kind"]]()


def sensor_row(s):
    """One Vmcu_BoardSensor initializer: name, chip, io, kind, arg, value, r25Ohm, betaK, and a comment."""
    where = "L9966 %s IO%d" % (L9966_NAMES[s["chip"]], s["io"])
    if s["kind"] == "switch":
        arg, r25, beta = 1 if s["to"] == "BAT" else 0, 0, 0
        what = "switch to %s, %s at reset" % (s["to"], "closed" if s["closed"] else "open")
    elif s["kind"] == "ntc":
        arg, r25, beta = 0, s["r25"], s["beta"]
        what = "NTC to GND, R25 %d ohm, beta %d K, %d deg C at reset" % (s["r25"], s["beta"], s["celsius"])
    else:
        arg, r25, beta = 0, 0, 0
        what = "pot, %d mV at reset" % s["mv"]
    return '    { "%s", %du, %du, %s, %du, %d, %du, %du },   /* %s, %s */' % (
        s["name"], s["chip"], s["io"], SENSOR_CODE[s["kind"]], arg, sensor_value(s), r25, beta, where, what)


def chip_board_c(mcu, wd_jumper=True):
    """The C lines of the Vmcu_ChipBoard of a format-2 board (s_chips), before Bench_Config: the chips are on the wire
    lines of their CS outputs; the TCAN2451 watchdog jumper is as board.json says."""
    fl, b = mcu["flavor"], mcu["board"]
    nets = chip_nets(mcu)
    lines = ["/* the chips beside the bench: side-pin nets of the L9966 and the TCAN2451 (MCU pin, kind, chips) and the sensors on their IO pins */",
             "static const Vmcu_BoardNet s_nets[] = {"]
    for name, p, kind, chips in nets:
        if chips == ["TCAN"]:
            vk, mask = {"INT": "TCAN_NINT", "RST": "TCAN_ESR0"}[kind], 0
            pid = "VMCU_PIN_NONE" if p == "ESR0" else "%du" % pin_by_name(fl, p)
        else:
            vk, mask, pid = "L9966_" + kind, sum(1 << i for i in chips), "%du" % pin_by_name(fl, p)
        lines.append('    { %s, VMCU_NET_%s, 0x%Xu, "%s" },   /* %s */' % (pid, vk, mask, name, p))
    lines.append("};")
    sensors = b["sensors"]
    if sensors:
        lines.append("static const Vmcu_BoardSensor s_sensors[] = {")
        lines += [sensor_row(s) for s in sensors]
        lines.append("};")
    partner = mcu.get("partner")
    lines.append("static const Vmcu_ChipBoard s_chips = { %du, { %s }, s_nets, %du, %s, %du, { %s }, %du%s };"
                 "   /* CTRL_CFG %s; wire lines of the TCAN2451, the L9966 pair and L9966 C; TCAN2451 watchdog jumper %s%s */" % (
        len(b["l9966"]), ", ".join("%du" % (0 if x["ctrlCfg"] == "LOW" else 1) for x in b["l9966"]), len(nets),
        "s_sensors" if sensors else "NULL", len(sensors), ", ".join("%du" % b["csLines"][role] for role, _ in CS_ROLES),
        1 if wd_jumper else 0, ", %du, %du" % ((1, partner["wupAtMs"]) if partner else (0, 0)),
        ", ".join(x["ctrlCfg"] for x in b["l9966"]), "on" if wd_jumper else "off",
        "; partner %s sends a wake-up pattern at %d ms" % (partner["part"], partner["wupAtMs"]) if partner else ""))
    lines.append("")
    return lines


def bench_h(vs):
    """Bench_Cfg.h: BENCH_CONFIG is what the application hands to Vmcu_SetSpiBench before Vmcu_Start. vs None (SPC58, which
    has no SPI board): no bench, a NULL pointer."""
    head = "/* Bench_Cfg.h - generated by tools/gen_config.py. Do not edit. */\n#ifndef BENCH_CFG_H\n#define BENCH_CFG_H\n\n#include \"vmcu.h\"\n\n"
    if vs is None:
        return head + "#define BENCH_VARIANT \"spc58\"\n#define BENCH_CONFIG NULL   /* SPC58 has no SPI board */\n#define BENCH_HAS_SPI 0   /* and no SPI driver */\n\n#endif\n"
    return (head + "#define BENCH_VARIANT \"%s\"\n\n"
            "extern const Vmcu_SpiBench Bench_Config;\n"
            "#define BENCH_CONFIG (&Bench_Config)   /* register it with Vmcu_SetSpiBench before Vmcu_Reset/Vmcu_Start */\n"
            "#define BENCH_HAS_SPI 1   /* the variant has an SPI driver */\n\n"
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
