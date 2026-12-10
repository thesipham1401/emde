#!/usr/bin/env python3
"""pintable.py - the pin tables of the real MCUs (devices/mcu/pins/<chip>.json) and their check.

    python tools/pintable.py make tc36x      rebuild devices/mcu/pins/tc36x.json from the data sheet PDF
    python tools/pintable.py check tc36x     compare the file with the data sheet PDF
    (the same for tc33x)

A pin table holds what the data sheet's pin definition tables say about each port pin of one package:
the input functions and the output function behind each ALT number (On = ALTn); a pin with no O0 row
(no general-purpose output, such as P20.2 TESTMODE) is marked "inputOnly". The PDF lives outside
the lab (../../datasheet/Microcontroller from the lab folder, or the folder in the environment variable
MCAL_LAB_DATASHEETS; see "pdf" in the file); reading it needs pdftotext (poppler or xpdf). The lab only reads the JSON file; the PDF is needed to make or check it.

The text pdftotext -layout makes of these tables has its columns interleaved, and the On column is not
always on the same line as its function. A pin's block is read by position instead: the symbols after
the pin's second mention (its O0 row), IOM_* lines skipped, are its O1..O7 functions in order ("--" for
none; a dash in UTF-8 text). Standard library only.
"""
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PINS_DIR = os.path.join(ROOT, "devices", "mcu", "pins")
PDF_DIR = os.environ.get("MCAL_LAB_DATASHEETS") or os.path.normpath(os.path.join(ROOT, "..", "..", "datasheet", "Microcontroller"))

# what each chip's file is made from: the PDF, its title, the package and its port tables
SOURCES = {
    "tc36x": {"pdf": "infineon-sak-tc36xdp-datasheet-en.pdf", "doc": "TC36x AA-Step Data Sheet V1.1, 2021-03",
              "package": "LFBGA-292", "tables": ["2-%d" % n for n in range(1, 15)]},
    "tc33x": {"pdf": "infineon-tc33x-tc32x-aa-step-datasheet-datasheet-en.pdf",
              "doc": "TC33x/TC32x AA-Step Data Sheet V1.1, 2021-03",
              "package": "TQFP-144", "tables": ["2-%d" % n for n in range(34, 47)]},
}

_SYM = re.compile(r"^(--|\u2014|\u2013|P\d\d\.\d{1,2}(?:/[A-Z0-9]+)?|[A-Z][A-Z0-9]*_[A-Z0-9_]+)$")
_NONE = ("--", "\u2014", "\u2013")   # an On row with no function: "--" or a dash, by the text encoding
_PIN = re.compile(r"^(P\d\d\.\d{1,2})(?:/[A-Z0-9]+)?$")   # the first mention may carry a /NAME: P21.6/TDI
_BALL = re.compile(r"^([A-Z]{1,2}\d{1,2}|\d{1,3})$")   # a BGA ball (K1) or a QFP pin number (11)
_TABLE = re.compile(r"^\s*Table (\d+-\d+)\s+Port (\d+) Functions")
_PAGE = re.compile(r"^Data Sheet\s+(\d+)\s")
# the column header of a table page; anything starting at or right of its Ctrl. column is not a symbol, which
# matters where pdftotext puts a Function text such as CDTM0_DTM4 on a line of its own
_HEADER = re.compile(r"^\s*(?:Ball|Pin)\s+Symbol\s+(Ctrl\.)")   # "Ball" in BGA tables, "Pin" in QFP tables
# pdftotext -layout breaks the one symbol SCU_EMGSTOP_PORT_<x> (P21.2, P33.8) after "_POR" and prints "T_<x>" on
# the next line (_POR + T_B = _PORT_B). No real symbol starts with "T_" plus one letter, so only that pair is joined back.
_WRAP_HEAD = "_POR"
_WRAP_TAIL = re.compile(r"^T_[A-Z]$")

_cache = {}


class PinTableError(Exception):
    """A pin table file is missing or unreadable."""


# ----------------------------------------------------------------------------- the lab's view
def load(chip):
    """The pin table of chip ('tc36x') as a dict; raises PinTableError."""
    if chip not in _cache:
        path = os.path.join(PINS_DIR, chip + ".json")
        try:
            with open(path, encoding="utf-8") as f:
                _cache[chip] = json.load(f)
        except (OSError, ValueError) as e:
            raise PinTableError("devices/mcu/pins/%s.json: %s" % (chip, e))
    return _cache[chip]


def chips():
    return sorted(f[:-5] for f in os.listdir(PINS_DIR) if f.endswith(".json"))


def row(chip, pin):
    """The table row of pin 'P20.8' (a dict with table, page, in, out), None if the package has no such pin."""
    return load(chip)["pins"].get(pin)


def alts(chip, pin):
    """{n: output function} of the pin's ALT numbers 1..7 that have one."""
    r = row(chip, pin)
    return {int(k[1:]): v for k, v in r["out"].items()} if r else {}


def alt_of(chip, pin, signal):
    """The ALT number that connects the pin to output function signal ('QSPI0_SCLK'), None if none does."""
    for n, s in alts(chip, pin).items():
        if s == signal:
            return n
    return None


def input_letter(chip, pin, signal):
    """The letter of input signal ('QSPI0_MRST') on pin: 'A' for QSPI0_MRSTA; None if the pin has no such input."""
    r = row(chip, pin)
    for s in (r["in"] if r else []):
        if s.startswith(signal) and re.fullmatch(r"[A-Z]", s[len(signal):]):
            return s[len(signal):]
    return None


def input_only(chip, pin):
    """True if the pin has no output at all (no O0 row in the data sheet, such as P20.2 TESTMODE)."""
    r = row(chip, pin)
    return bool(r and r.get("inputOnly"))


def cite(chip, pin):
    """'TC36x Table 2-9, page 61' for the pin's row."""
    t, r = load(chip), row(chip, pin)
    return "%s Table %s, page %d" % (t["doc"].split()[0], r["table"], r["page"])


# ----------------------------------------------------------------------------- the data sheet text
def blocks(text):
    """{table: {pin: ([(symbol, line), ...], page)}} from pdftotext -layout output, in text order."""
    out, table, cur, pending, ctrl = {}, None, None, [], None
    for line in text.splitlines():
        m = _PAGE.match(line)
        if m:
            for entry in pending:          # the footer closes the page the block started on
                entry[1] = int(m.group(1))
            pending = []
            continue
        m = _TABLE.match(line)
        if m:
            if m.group(1) != table:
                table, cur = m.group(1), None
                out.setdefault(table, {})
            continue
        if table is None:
            continue
        m = _HEADER.match(line)
        if m:
            ctrl = m.start(1)              # where this page's Ctrl. column starts
            continue
        toks = line.split()
        if not toks:
            continue
        i = 1 if _BALL.match(toks[0]) and len(toks) > 1 else 0
        if not _SYM.match(toks[i]):
            continue
        if ctrl is not None and line.index(toks[i], line.index(toks[0]) + len(toks[0]) if i else 0) >= ctrl:
            continue                       # a name in the Function column (e.g. CDTM0_DTM4), not a symbol
        if i == 1 and _PIN.match(toks[i]):
            cur = [[], None]
            out[table][_PIN.match(toks[i]).group(1)] = cur
            pending.append(cur)
            continue
        if cur is not None:
            if cur[0] and cur[0][-1].endswith(_WRAP_HEAD) and _WRAP_TAIL.match(toks[i]):
                cur[0][-1] += toks[i]    # SCU_EMGSTOP_POR + T_B -> SCU_EMGSTOP_PORT_B
            else:
                cur[0].append(toks[i])
    return out


def decode(symbols, pin):
    """(inputs, {'On': function}, has O0) of one block: inputs before the pin's O0 row, then O1..O7 by position.
    A block without the O0 row (the pin named once) belongs to an input-only pin."""
    ins, outs, k = [], {}, None
    for s in symbols:
        if s.startswith("IOM_"):
            continue
        if k is None:
            if s == pin:
                k = 0
            else:
                ins.append(s)
            continue
        k += 1
        if k > 7:
            break
        if s not in _NONE:
            outs["O%d" % k] = s
    return ins, outs, k is not None


def from_text(chip, text):
    """The pin table dict of chip from the data sheet text."""
    src = SOURCES[chip]
    b = blocks(text)
    pins, ports = {}, {}
    for t in src["tables"]:
        for pin, (symbols, page) in b.get(t, {}).items():
            ins, outs, o0 = decode(symbols, pin)
            pins[pin] = {"table": t, "page": page, "in": ins, "out": outs}
            if not o0:
                pins[pin]["inputOnly"] = True
            port, idx = pin[:3], int(pin.split(".")[1])
            ports.setdefault(port, []).append(idx)
    order = lambda p: (int(p[1:3]), int(p.split(".")[1]))
    return {"chip": chip, "doc": src["doc"], "pdf": src["pdf"], "package": src["package"],
            "ports": {p: sorted(v) for p, v in sorted(ports.items())},
            "pins": {p: pins[p] for p in sorted(pins, key=order)}}


def datasheet_text(chip):
    """pdftotext -layout of the chip's PDF; None when the PDF or pdftotext is not there."""
    pdf = os.path.join(PDF_DIR, SOURCES[chip]["pdf"])
    exe = shutil.which("pdftotext")
    if exe is None or not os.path.isfile(pdf):
        return None
    r = subprocess.run([exe, "-layout", "-enc", "UTF-8", pdf, "-"], capture_output=True)
    return r.stdout.decode("utf-8", "replace") if r.returncode == 0 else None


def differences(chip, text):
    """Where devices/mcu/pins/<chip>.json and the data sheet text disagree: a list of lines, empty if none."""
    want, have = from_text(chip, text), load(chip)
    out = []
    for key in ("doc", "pdf", "package", "ports"):
        if want[key] != have.get(key):
            out.append("%s: the file has %r, the data sheet %r" % (key, have.get(key), want[key]))
    for pin in sorted(set(want["pins"]) | set(have["pins"])):
        w, h = want["pins"].get(pin), have["pins"].get(pin)
        if w != h:
            out.append("%s: the file has %s, the data sheet %s" % (pin, json.dumps(h), json.dumps(w)))
    return out


def dump(table):
    """The JSON text of a pin table: one pin per line."""
    head = {k: table[k] for k in ("chip", "doc", "pdf", "package")}
    lines = ["{"] + ["  %s: %s," % (json.dumps(k), json.dumps(v)) for k, v in head.items()]
    lines.append('  "ports": {')
    lines += ["    %s: %s%s" % (json.dumps(p), json.dumps(v), "," if i < len(table["ports"]) - 1 else "")
              for i, (p, v) in enumerate(table["ports"].items())]
    lines.append("  },")
    lines.append('  "pins": {')
    lines += ["    %s: %s%s" % (json.dumps(p), json.dumps(v), "," if i < len(table["pins"]) - 1 else "")
              for i, (p, v) in enumerate(table["pins"].items())]
    lines.append("  }")
    return "\n".join(lines + ["}"]) + "\n"


def main(argv):
    if len(argv) != 2 or argv[0] not in ("make", "check") or argv[1] not in SOURCES:
        print(__doc__.strip())
        return 2
    cmd, chip = argv
    text = datasheet_text(chip)
    if text is None:
        print("ERROR needs pdftotext and %s" % os.path.join(PDF_DIR, SOURCES[chip]["pdf"]))
        return 1
    if cmd == "make":
        path = os.path.join(PINS_DIR, chip + ".json")
        os.makedirs(PINS_DIR, exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(dump(from_text(chip, text)))
        print("wrote devices/mcu/pins/%s.json" % chip)
        return 0
    diff = differences(chip, text)
    for d in diff:
        print("DIFF " + d)
    print("%s: %s" % (chip, "differs from the data sheet" if diff else "matches the data sheet"))
    return 1 if diff else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
