#!/usr/bin/env python3
"""detlog.py - reads the DET log (det/DetLog.h) from a memory dump.

    python tools/detlog.py dump.bin [--names my_names.csv] [--elf-build 0x00010203]

dump.bin: a binary dump of DetLog_Ram, or of any larger RAM area that contains it. Little and big endian are recognised.
Names come from detlog_names.csv next to this file; --names adds or replaces some (columns module,kind,id,name; kind is
module, api or error; for kind reset-bit, id is the bit number and module is empty). Standard library only.
Exit code: 0 log found, 1 no log in the file, 2 file not readable.
"""
import argparse
import csv
import os
import struct
import sys

MAGIC = 0x444C4F47
VERSION = 1
UNKNOWN_REASON = 0xFFFFFFFF
KINDS = {1: "dev", 2: "runtime"}
HEADER, BOOT, SLOT = 5, 4, 8   # 32-bit words


def mix(h, value):
    h = ((h ^ value) * 16777619) & 0xFFFFFFFF
    return h ^ (h >> 15)


def check(layout, values):
    h = mix(MAGIC, layout)
    for v in values:
        h = mix(h, v)
    return h


def find(data):
    """Every log in data, as (offset, words, layout). Usually one; a dump of several cores can hold more."""
    for order in "<>":
        pattern = struct.pack(order + "I", MAGIC)
        at = data.find(pattern)
        while at >= 0:
            if at + 8 <= len(data):
                layout = struct.unpack_from(order + "I", data, at + 4)[0]
                slots, keep, boots = (layout >> 16) & 0xFF, (layout >> 8) & 0xFF, layout & 0xFF
                n = HEADER + boots * BOOT + slots * SLOT
                if layout >> 24 == VERSION and keep < slots and boots and at + 4 * n <= len(data):
                    yield at, struct.unpack_from("%s%dI" % (order, n), data, at), layout
            at = data.find(pattern, at + 1)


def decode(words, layout):
    """The content of one log as a dict; what fails its check word is left out."""
    slots, boots = (layout >> 16) & 0xFF, layout & 0xFF
    log = {"tick_ns": words[2], "boot": words[3] if words[3] ^ words[4] == 0xFFFFFFFF else None, "boots": [], "errors": []}
    at = HEADER
    for _ in range(boots):
        boot, reason, build, chk = words[at:at + BOOT]
        if chk == check(layout, (boot, reason, build)):
            log["boots"].append({"boot": boot, "reason": reason, "build": build})
        at += BOOT
    for _ in range(slots):
        seq, boot, who, what, first, chk, last, count = words[at:at + SLOT]
        if chk == check(layout, (seq, boot, who, what, first)):
            log["errors"].append({"seq": seq, "boot": boot, "module": who >> 16, "instance": (who >> 8) & 0xFF,
                                  "kind": KINDS.get(who & 0xFF, "?"), "api": (what >> 8) & 0xFF, "error": what & 0xFF,
                                  "first": first, "last": last, "count": count})
        at += SLOT
    log["boots"].sort(key=lambda b: b["boot"])
    log["errors"].sort(key=lambda e: e["seq"])
    seqs = [e["seq"] for e in log["errors"]]
    log["overwritten"] = seqs[-1] - seqs[0] + 1 - len(seqs) if seqs else 0
    return log


def load_names(paths):
    names = {}
    for path in paths:
        with open(path, encoding="utf-8-sig", newline="") as f:
            for row in csv.DictReader(line for line in f if not line.startswith("#")):
                module = int(row["module"], 0) if row["module"] else None
                names[(row["kind"], module, int(row["id"], 0))] = row["name"]
    return names


def reason_text(reason, names):
    if reason == UNKNOWN_REASON:
        return "not recorded"
    bits = [names.get(("reset-bit", None, i), "bit %d" % i) for i in range(32) if reason >> i & 1]
    return "0x%08X  %s" % (reason, "+".join(bits) or "no bit set")


def time_text(ticks, tick_ns):
    return "%.3f s" % (ticks * tick_ns / 1e9)


def report(log, names, build=None):
    out = ["DET log: boot %s, %d different errors" % (log["boot"] if log["boot"] is not None else "?", len(log["errors"]))]
    if log["overwritten"]:
        out[0] += ", %d more were overwritten" % log["overwritten"]
    out += ["", "Boots"]
    for b in log["boots"]:
        out.append("  %4d  build 0x%08X  reset: %s" % (b["boot"], b["build"], reason_text(b["reason"], names)))
        if build is not None and b["build"] != build:
            out[-1] += "   <- not your build 0x%08X" % build
    out += ["", "Errors, oldest first (time since the start of that boot)"]
    if not log["errors"]:
        out.append("  none")
    rows = [("#", "boot", "first", "last", "count", "kind", "module", "function", "error")]
    for e in log["errors"]:
        m = e["module"]
        module = names.get(("module", m, 0), "module %d" % m) + ("/%d" % e["instance"] if e["instance"] else "")
        rows.append((str(e["seq"]), str(e["boot"]), time_text(e["first"], log["tick_ns"]), time_text(e["last"], log["tick_ns"]),
                     str(e["count"]), e["kind"], module, names.get(("api", m, e["api"]), "0x%02X" % e["api"]),
                     names.get(("error", m, e["error"]), "0x%02X" % e["error"])))
    if log["errors"]:
        width = [max(len(r[i]) for r in rows) for i in range(9)]
        out += ["  " + "  ".join(c.rjust(w) if i < 5 else c.ljust(w) for i, (c, w) in enumerate(zip(r, width))).rstrip() for r in rows]
    return out


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description="reads the DET log from a memory dump")
    ap.add_argument("dump")
    ap.add_argument("--names", action="append", default=[], help="CSV with more names")
    ap.add_argument("--elf-build", type=lambda s: int(s, 0), help="DETLOG_BUILD_ID of your ELF: marks boots of another build")
    args = ap.parse_args(argv)
    try:
        with open(args.dump, "rb") as f:
            data = f.read()
        names = load_names([os.path.join(os.path.dirname(os.path.abspath(__file__)), "detlog_names.csv")] + args.names)
    except (OSError, ValueError, KeyError) as e:
        print("cannot read: %s" % e, file=sys.stderr)
        return 2
    logs = list(find(data))
    if not logs:
        print("no DET log in %s (%d bytes). Possible reasons: the dump does not cover DetLog_Ram, DetLog_Init never ran, or the "
              "RAM was cleared after the software stopped." % (args.dump, len(data)))
        return 1
    for i, (at, words, layout) in enumerate(logs):
        if len(logs) > 1:
            print("%s=== log %d, at offset 0x%X" % ("\n" if i else "", i + 1, at))
        print("\n".join(report(decode(words, layout), names, args.elf_build)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
